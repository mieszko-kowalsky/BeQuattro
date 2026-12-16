/*
	SheetView.cpp

	Vedi SheetView.h.

	Copyright (c) 2026 Andrea Bernardi. Licenza MIT (vedi LICENSE alla
	radice del repository).
*/

#include "SheetView.h"
#include "IconCatalog.h"
#include "MainWindow.h"
#include "AutoFill.h"
#include "AutoFilterWindow.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <Alert.h>
#include <Bitmap.h>
#include <BitmapStream.h>
#include <Catalog.h>
#include <Clipboard.h>
#include <Cursor.h>
#include <DataIO.h>
#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <ListView.h>
#include <Menu.h>
#include <MenuItem.h>
#include <NodeInfo.h>
#include <MessageFilter.h>
#include <MessageRunner.h>
#include <Messenger.h>
#include <PopUpMenu.h>
#include <Region.h>
#include <ScrollBar.h>
#include <String.h>
#include <StringItem.h>
#include <StringView.h>
#include <TextControl.h>
#include <TextView.h>
#include <TranslatorRoster.h>

#include "Value.h"
#include "Container.h"
#include "CellIterator.h"
#include "CellParser.h"
#include "CellStyle.h"
#include "Constants.h"
#include "Formatter.h"
#include "FontMetrics.h"
#include "FunctionUtils.h"
#include "Preferences.h"

#include "AscdIO.h"
#include "PrintLayout.h"
#include "RangeRef.h"

static int LocaleCompareUtf8(const char* a, const char* b) {
	// Waga polskiego alfabetu (A, Aogonek, B, C, Cacute, ..., L, Lslash, ..., Z, Zacute, Zdotaccent)
	auto weight = [](const char*& p) -> uint32 {
		uint8 c0 = (uint8)*p;
		if (!c0) return 0;
		p++;
		if (c0 < 0x80) {
			uint8 u = (uint8)toupper(c0);
			if (u >= 'A' && u <= 'Z') return (uint32)(u - 'A' + 1) * 10;
			return 1000 + u;
		}
		uint8 c1 = (uint8)*p;
		if (c1) p++;
		uint16 seq = ((uint16)c0 << 8) | c1;
		switch (seq) {
			case 0xC484: case 0xC485: return 15;  // Ą ą
			case 0xC486: case 0xC487: return 35;  // Ć ć
			case 0xC498: case 0xC499: return 55;  // Ę ę
			case 0xC581: case 0xC582: return 125; // Ł ł
			case 0xC583: case 0xC584: return 145; // Ń ń
			case 0xC393: case 0xC3B3: return 155; // Ó ó
			case 0xC59A: case 0xC59B: return 195; // Ś ś
			case 0xC5B9: case 0xC5BA: return 263; // Ź ź
			case 0xC5BB: case 0xC5BC: return 267; // Ż ż
			default: return 2000 + seq;
		}
	};
	while (*a || *b) {
		uint32 wa = weight(a), wb = weight(b);
		if (wa != wb) return (wa < wb) ? -1 : 1;
	}
	return 0;
}

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SheetView"

static const uint32 kMsgCellEditCommit = 'cedt';
static const uint32 kMsgCellEditCancel = 'cedc';
// Tab/Maiusc+Tab durante l'editing in-cella (vedi CellEditKeyFilter):
// come Invio, confermano il valore, ma spostano la selezione a
// destra/sinistra invece che in basso -- stesso comportamento di
// Excel/LibreOffice Calc, e stessa direzione gia' usata da HandleKey
// per Tab/Maiusc+Tab quando non si sta editando.
static const uint32 kMsgCellEditCommitTabRight = 'cetr';
static const uint32 kMsgCellEditCommitTabLeft = 'cetl';
// Autocompletamento delle funzioni (vedi UpdateAutocomplete): inviato
// da fEditor stesso (BTextControl::SetModificationMessage) dopo OGNI
// modifica del testo -- inserimento o cancellazione, mai il puro
// spostamento del cursore -- cosi' l'elenco resta sincronizzato anche
// con Backspace o con un inserimento fatto da HandlePointModeArrow,
// non solo con la digitazione diretta.
static const uint32 kMsgCellEditTextChanged = 'cetc';
// Inviato da AutocompleteAcceptListView sotto quando l'utente clicca
// (non solo seleziona) una voce dell'elenco -- un click, non un
// doppio click, accetta subito il suggerimento come in Excel.
static const uint32 kMsgAutocompleteAccept = 'cead';

// Definita piu' sotto (vicino a IsDefaultBg), usata sia da
// RecalculateWrappedRowHeights che da Draw() -- dichiarata qui perche'
// la prima viene prima nel file.
static std::vector<BString> WrapTextLines(BView* view, const char* text, float maxWidth);

// Tooltip commento: BTextToolTip interno non va a capo da solo, una riga
// lunga resterebbe lunghissima. Spezza a ~60 caratteri sui confini di
// parola (rispettando gli '\n' gia' presenti), UTF-8 safe: mai tagliare
// in mezzo a un byte di continuazione 10xxxxxx.
static std::string WrapCommentTip(const std::string& in, size_t width = 60)
{
	std::string out;
	size_t pos = 0;
	while (pos < in.size()) {
		size_t nl = in.find('\n', pos);
		std::string para = in.substr(pos,
			nl == std::string::npos ? std::string::npos : nl - pos);
		size_t p = 0;
		// Salta spazi iniziali del paragrafo (evita righe che iniziano
		// con spazi dopo un wrap precedente).
		while (p < para.size() && (para[p] == ' ' || para[p] == '\t'))
			p++;
		while (p < para.size()) {
			size_t rest = para.size() - p;
			size_t take = rest <= width ? rest : width;
			if (rest > width) {
				// Ultimo spazio entro il limite -> punto di taglio ideale.
				size_t brk = para.rfind(' ', p + take);
				if (brk != std::string::npos && brk > p)
					take = brk - p;
				else {
					// Parola lunghissima senza spazi: taglio duro, ma non
					// in mezzo a una sequenza UTF-8.
					while (take > 1
						&& (para[p + take] & 0xC0) == 0x80)
						take--;
				}
			}
			out.append(para.substr(p, take));
			p += take;
			while (p < para.size()
				&& (para[p] == ' ' || para[p] == '\t'))
				p++;
			if (p < para.size())
				out += '\n';
		}
		if (nl == std::string::npos)
			break;
		out += '\n';
		pos = nl + 1;
	}
	return out;
}

// BListView dell'elenco di autocompletamento (vedi UpdateAutocomplete):
// una BListView "nuda" cambia solo la selezione al clic, non la
// accetta -- qui invece un click DEVE accettare subito il suggerimento
// sotto al puntatore, come in Excel (non serve un doppio click). Invoke()
// dopo la selezione normale della classe base manda il messaggio di
// invocazione (impostato da ShowAutocomplete) al bersaglio.
class AutocompleteAcceptListView : public BListView {
public:
	AutocompleteAcceptListView(BRect frame, const char* name)
		: BListView(frame, name, B_SINGLE_SELECTION_LIST, B_FOLLOW_NONE)
	{
	}

	virtual void MouseDown(BPoint where)
	{
		BListView::MouseDown(where);
		Invoke();
	}
};

// Filtro applicato alla BTextView interna del BTextControl usato per
// l'editing in-cella: la BTextView interna e' quella che riceve
// davvero il fuoco tastiera (BTextControl::MakeFocus lo inoltra a
// lei), quindi e' li' che serve intercettare Escape/Invio -- una
// BTextControl non riceve KeyDown direttamente per questo motivo.
//
// Invio e' gestito qui esplicitamente (invece di affidarsi
// all'Invoke() automatico su Invio che BTextControl dovrebbe fare da
// sola) perche' quel meccanismo non scattava in modo affidabile in
// questo contesto -- segnalato dall'utente: "se scrivo un numero e
// premo invio non succede nulla, devo cliccare con il mouse per
// confermare" (il click funziona perche' SheetView::MouseDown chiama
// CommitEditing() direttamente come chiamata C++, non tramite
// Invoke()/messaggio). Stessa soluzione, applicata allo stesso modo
// di Escape: invece di dipendere dal comportamento predefinito del
// Interface Kit, si intercetta la pressione e si manda il messaggio
// di commit esplicitamente.
static void HighlightMatchingParens(BTextView* tv) {
	if (!tv) return;
	const char* t = tv->Text();
	int32 len = tv->TextLength();
	rgb_color black = (tv->ViewColor().red < 128) ? ui_color(B_DOCUMENT_TEXT_COLOR) : rgb_color{0, 0, 0, 255};
	tv->SetStylable(true);
	tv->SetFontAndColor(0, len, be_plain_font, B_FONT_ALL, &black);
	if (!t || len == 0 || t[0] != '=') return;
	int32 s = 0, e = 0; tv->GetSelection(&s, &e);
	if (s != e) return;
	int32 p = -1;
	if (s > 0 && (t[s - 1] == '(' || t[s - 1] == ')')) p = s - 1;
	else if (s < len && (t[s] == '(' || t[s] == ')')) p = s;
	if (p < 0) return;
	int32 match = -1;
	if (t[p] == '(') {
		int d = 0;
		for (int32 i = p; i < len; i++) {
			if (t[i] == '(') d++;
			else if (t[i] == ')') { d--; if (d == 0) { match = i; break; } }
		}
	} else {
		int d = 0;
		for (int32 i = p; i >= 0; i--) {
			if (t[i] == ')') d++;
			else if (t[i] == '(') { d--; if (d == 0) { match = i; break; } }
		}
	}
	bool dark = (tv->ViewColor().red < 128);
	rgb_color okCol = dark ? rgb_color{95, 175, 255, 255} : rgb_color{20, 95, 215, 255};
	rgb_color errCol = dark ? rgb_color{255, 95, 95, 255} : rgb_color{215, 35, 35, 255};
	if (match >= 0) {
		tv->SetFontAndColor(p, p + 1, be_bold_font, B_FONT_ALL, &okCol);
		tv->SetFontAndColor(match, match + 1, be_bold_font, B_FONT_ALL, &okCol);
	} else {
		tv->SetFontAndColor(p, p + 1, be_bold_font, B_FONT_ALL, &errCol);
	}
}

static BString CycleAbsoluteRefToken(const BString& tok) {
	int colon = tok.FindFirst(':');
	if (colon >= 0) {
		BString a, b; tok.CopyInto(a, 0, colon); tok.CopyInto(b, colon + 1, tok.Length() - colon - 1);
		BString res = CycleAbsoluteRefToken(a); res << ":" << CycleAbsoluteRefToken(b);
		return res;
	}
	int i = 0; bool colAbs = false, rowAbs = false;
	if (i < tok.Length() && tok[i] == '$') { colAbs = true; i++; }
	BString colPart;
	while (i < tok.Length() && isalpha((unsigned char)tok[i])) { colPart << tok[i]; i++; }
	if (colPart.Length() == 0 || colPart.Length() > 3) return tok;
	if (i < tok.Length() && tok[i] == '$') { rowAbs = true; i++; }
	BString rowPart;
	while (i < tok.Length() && isdigit((unsigned char)tok[i])) { rowPart << tok[i]; i++; }
	if (rowPart.Length() == 0 || i != tok.Length()) return tok;
	// Cykl: A1 -> $A$1 -> A$1 -> $A1 -> A1
	bool nextColAbs = (!colAbs && !rowAbs) ? true : ((colAbs && rowAbs) ? false : (!colAbs && rowAbs ? true : false));
	bool nextRowAbs = (!colAbs && !rowAbs) ? true : ((colAbs && rowAbs) ? true : false);
	BString out;
	if (nextColAbs)
		out << "$";
	out << colPart;
	if (nextRowAbs)
		out << "$";
	out << rowPart;
	return out;
}

class CellEditKeyFilter : public BMessageFilter {
public:
	CellEditKeyFilter(SheetView* target)
		: BMessageFilter(B_ANY_DELIVERY, B_ANY_SOURCE), fTarget(target) {}

	virtual filter_result Filter(BMessage* message, BHandler** target)
	{
		if (message->what == B_MOUSE_DOWN) {
			int32 btns = 0;
			if (message->FindInt32("buttons", &btns) == B_OK && (btns & B_SECONDARY_MOUSE_BUTTON)) {
				BPoint pt;
				if (message->FindPoint("be:view_where", &pt) == B_OK) {
					BPoint screenPt = fTarget->ConvertFromScreen((*target) ? ((BView*)(*target))->ConvertToScreen(pt) : pt);
					fTarget->CommitEditing(false);
					fTarget->ShowCellContextMenu(fTarget->CellAt(screenPt), screenPt);
				}
				return B_SKIP_MESSAGE;
			}
			return B_DISPATCH_MESSAGE;
		}
		if (message->what != B_KEY_DOWN) return B_DISPATCH_MESSAGE;
		int32 rawChar;
		if (message->FindInt32("raw_char", &rawChar) != B_OK)
			return B_DISPATCH_MESSAGE;

		// Autocompletamento delle funzioni (Excel/LibreOffice Calc): se
		// l'elenco e' visibile, questi tasti lo riguardano PRIMA di
		// qualunque altro significato (commit/annulla/modalita' punta).
		// Su/Giu'/Invio/Tab/Escape vengono CONSUMATI qui (tornano true);
		// Sinistra/Destra tornano sempre false (l'elenco diventerebbe
		// comunque non piu' valido appena il cursore si sposta altrove
		// nel testo, quindi si chiude come effetto collaterale) ma
		// lasciano proseguire il tasto verso la modalita' punta/lo
		// spostamento del cursore sotto, comportamento invariato.
		if (rawChar == B_ESCAPE || rawChar == B_RETURN || rawChar == B_TAB
			|| rawChar == B_UP_ARROW || rawChar == B_DOWN_ARROW
			|| rawChar == B_LEFT_ARROW || rawChar == B_RIGHT_ARROW)
		{
			if (fTarget->HandleAutocompleteKey((char)rawChar))
				return B_SKIP_MESSAGE;
		}

		if (rawChar == B_FUNCTION_KEY) {
			int32 key = 0;
			if (message->FindInt32("key", &key) == B_OK && key == B_F4_KEY) {
				if (BTextView* tv = dynamic_cast<BTextView*>(*target)) {
					const char* t = tv->Text(); int32 s = 0, e = 0; tv->GetSelection(&s, &e);
					if (t && t[0] == '=') {
						int32 a = s, b = s;
						while (a > 1 && (isalnum((unsigned char)t[a-1]) || t[a-1] == '$' || t[a-1] == ':')) a--;
						while (t[b] && (isalnum((unsigned char)t[b]) || t[b] == '$' || t[b] == ':')) b++;
						if (b > a) {
							BString tok; tok.SetTo(t + a, b - a);
							BString rep = CycleAbsoluteRefToken(tok);
							if (rep != tok) {
								tv->Delete(a, b); tv->Insert(a, rep.String(), rep.Length());
								tv->Select(a + rep.Length(), a + rep.Length());
								return B_SKIP_MESSAGE;
							}
						}
					}
				}
			}
		}
		if (rawChar == B_ESCAPE)
		{
			BMessenger(fTarget).SendMessage(kMsgCellEditCancel);
			return B_SKIP_MESSAGE;
		}
		if (rawChar == B_RETURN)
		{
			BMessenger(fTarget).SendMessage(kMsgCellEditCommit);
			return B_SKIP_MESSAGE;
		}
		if (rawChar == B_TAB)
		{
			// Segnalato dall'utente: Tab durante l'editing in-cella non
			// confermava affatto il valore (la BTextView interna lo
			// trattava come normale spostamento del fuoco tastiera, non
			// come conferma) -- stessa intercettazione esplicita gia'
			// usata sopra per Invio/Escape, per lo stesso motivo (vedi
			// il commento in cima al file).
			int32 modifiers = 0;
			message->FindInt32("modifiers", &modifiers);
			BMessenger(fTarget).SendMessage((modifiers & B_SHIFT_KEY)
				? kMsgCellEditCommitTabLeft : kMsgCellEditCommitTabRight);
			return B_SKIP_MESSAGE;
		}
		if (rawChar == B_UP_ARROW || rawChar == B_DOWN_ARROW
			|| rawChar == B_LEFT_ARROW || rawChar == B_RIGHT_ARROW)
		{
			// Modalita' punta (Excel/LibreOffice Calc): vedi il commento
			// su HandlePointModeArrow in SheetView.h/.cpp. Chiamata come
			// funzione C++ diretta (fTarget e' gia' un SheetView*, non
			// serve passare da un messaggio/Invoke) -- stesso principio
			// gia' usato altrove in questo file (es. MouseDown chiama
			// CommitEditing direttamente).
			int32 modifiers = 0;
			message->FindInt32("modifiers", &modifiers);
			if (fTarget->HandlePointModeArrow((char)rawChar,
				(modifiers & B_SHIFT_KEY) != 0))
				return B_SKIP_MESSAGE;
			if (fTarget->IsDirectTypingEdit() && (modifiers & B_SHIFT_KEY) == 0) {
				int dh = (rawChar == B_RIGHT_ARROW) ? 1 : (rawChar == B_LEFT_ARROW ? -1 : 0);
				int dv = (rawChar == B_DOWN_ARROW) ? 1 : (rawChar == B_UP_ARROW ? -1 : 0);
				fTarget->CommitEditing(false, dh, dv);
				return B_SKIP_MESSAGE;
			}
			// Non era un punto valido per puntare (es. cursore a meta'
			// testo, o l'ultimo carattere non era uno che si aspetta un
			// operando dopo di se'): lascia che la BTextView muova il
			// cursore di testo come sempre, nessun cambiamento di
			// comportamento rispetto a prima di questa funzione.
			return B_DISPATCH_MESSAGE;
		}
		// Qualunque altro tasto (una cifra, una lettera, un operatore
		// digitato normalmente...) chiude la sessione di modalita' punta
		// corrente: la freccia successiva ne apre una nuova, ancorata
		// alla cella in editing, invece di continuare a spostare un
		// riferimento che l'utente ha gia' smesso di puntare. I tasti
		// modificatori da soli (Maiusc/Ctrl/Alt, che generano anch'essi
		// un B_KEY_DOWN con raw_char uguale al proprio codice) sono
		// esclusi apposta: altrimenti tenere premuto Maiusc PRIMA di una
		// freccia (per Maiusc+Freccia, l'estensione a intervallo)
		// chiuderebbe la sessione appena aperta un istante prima che la
		// freccia stessa arrivi.
		if (rawChar != B_SHIFT_KEY && rawChar != B_CONTROL_KEY
			&& rawChar != B_OPTION_KEY && rawChar != B_COMMAND_KEY)
			fTarget->ExitPointMode();
		return B_DISPATCH_MESSAGE;
	}

private:
	SheetView* fTarget;
};

SheetView::SheetView(CContainer* doc)
	:
	BView(FullCanvasFrame(), "SheetView", B_FOLLOW_NONE,
		B_WILL_DRAW | B_FRAME_EVENTS),
	fResizingColumn(0),
	fResizingRow(0),
	fResizeDragStart(0),
	fResizeStartSize(0),
	fHoverCursor(0),
	fHoverTipCell(0, 0),
	fShowGrid(gPrefs ? gPrefs->GetPrefInt("showGrid", 1) != 0 : true),
	fSuppressPrintHeaders(false),
	fPrintGridOverride(false),
	fPrintGridValue(true),
	fPrintTopInset(0),
	fPrintFooterH(0),
	fPrintPageNum(1),
	fPrintPageCount(1),
	fTitleRowFirst(0),
	fTitleRowLast(0),
	fTitleColFirst(0),
	fTitleColLast(0),
	fSheetProtected(false),
	fFrozenRows(0),
	fFrozenCols(0),
	fShowFormulas(false),
	fShowPrecedents(false),
	fShowDependents(false),
	fDoc(doc),
	fSelection(1, 1),
	fAnchor(1, 1),
	fDragging(false),
	fDraggingColHeader(false),
	fDraggingRowHeader(false),
	fLastDragPoint(0, 0),
	fAutoScrollRunner(NULL),
	fColHeaderView(NULL),
	fRowHeaderView(NULL),
	fZoom(1.0f),
	fAutoFilling(false),
	fDraggingRange(false),
	fReorderingCol(0),
	fReorderColEnd(0),
	fReorderTargetCol(0),
	fReorderingRow(0),
	fReorderRowEnd(0),
	fReorderTargetRow(0),
	fDragGrabOffset(0, 0),
	fCharts(NULL),
	fDraggingChartIndex(-1),
	fResizingChartIndex(-1),
	fSelectedChartIndex(-1),
	fRangePickerActive(false),
	fFormatPainterActive(false),
	fRangePickerMessage(0),
	fSlicers(NULL),
	fDraggingSlicerIndex(-1),
	fResizingSlicerIndex(-1),
	fSelectedSlicerIndex(-1),
	fImages(NULL),
	fDraggingImageIndex(-1),
	fResizingImageIndex(-1),
	fSelectedImageIndex(-1),
	fPendingExportImageIndex(-1),
	fExportingImageIndex(-1),
	fHasAutoFilter(false),
	fEditor(NULL),
	fEditingCell(1, 1),
	fPointMode(false),
	fPointAnchor(1, 1),
	fPointRefStart(0),
	fPointRefEnd(0),
	fPointIsRange(false),
	fMousePointDragging(false),
	fPointRangeAnchor(1, 1),
	fAutocompleteList(NULL),
	fArgHintView(NULL),
	fDirectTypingEdit(false),
	fAutocompleteStart(0),
	fAutocompleteEnd(0)
{
	SetViewColor(B_TRANSPARENT_COLOR);

	// Tutte le colonne/righe partono alla larghezza/altezza
	// predefinita; fColOffsets/fRowOffsets (la somma cumulativa) si
	// costruiscono una volta sola qui e poi solo quando l'utente
	// ridimensiona davvero qualcosa (vedi RebuildColumnOffsets/
	// RebuildRowOffsets).
	fColWidths.assign(kColCount, kColWidth);
	fRowHeights.assign(kRowCount, kRowHeight);
	fRowHidden.assign(kRowCount, false);
	fColHidden.assign(kColCount, false);
	RebuildColumnOffsets();
	RebuildRowOffsets();

	// Senza questi limiti espliciti, BView deriva i propri suggerimenti
	// di dimensione (Min/Max/PreferredSize) dal Frame() della view --
	// qui il canvas virtuale intero (FullCanvasFrame(), ~56000x328000
	// pixel). BScrollView li interroga per capire quanto spazio offrire
	// nel layout, quindi senza porre un limite esplicito richiede
	// quella stessa dimensione enorme -- non solo alla prima passata di
	// layout (un ResizeTo() una tantum sulla BScrollView "risolveva"
	// quel caso, vedi MainWindow::MainWindow), ma a OGNI ricalcolo
	// successivo del layout, riportando la BScrollView alla dimensione
	// ereditata. Effetto pratico: Parent()->Bounds(), usato da
	// ScrollToShowSelection per sapere quanto e' davvero visibile,
	// tornava a riflettere quella dimensione enorme dopo il primo
	// ricalcolo, facendo credere che qualunque cella fosse sempre
	// gia' visibile -- lo scroll automatico verso la selezione
	// smetteva di scattare (bug segnalato dall'utente, non riprodotto
	// dal test in una finestra sintetica con una sola passata di
	// layout).
	SetExplicitMinSize(BSize(100, 100));
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	SetExplicitPreferredSize(BSize(400, 300));
}

SheetView::~SheetView()
{
}

static void ColumnName(int col, char* out);

void SheetView::AttachedToWindow()
{
	BView::AttachedToWindow();
	MakeFocus(true);
	FixupScrollBars();
}

void SheetView::FrameResized(float width, float height)
{
	BView::FrameResized(width, height);
	FixupScrollBars();
}

void SheetView::ScrollTo(BPoint where)
{
	// Le intestazioni di colonna (in cima) e di riga (a sinistra)
	// restano "incollate" al bordo della viewport (vedi Draw(),
	// headerTop = Bounds().top, rowHeaderLeft = Bounds().left): lo
	// scroll blitta pero' i pixel gia' disegnati verso la loro nuova
	// posizione a schermo (ottimizzazione standard di ScrollBy()/
	// ScrollTo(), che invaliderebbe da sola solo la striscia appena
	// esposta), quindi le bande delle intestazioni, gia' disegnate
	// alla vecchia posizione, verrebbero spostate insieme al resto
	// invece di restare ferme -- finendo "in mezzo" alle celle come
	// bande grigie fantasma, invece di sparire. Un Invalidate() di
	// tutta la vista risolverebbe il sintomo ma perderebbe il blit
	// efficiente per OGNI pixel (non solo le intestazioni), causando
	// lo sfarfallio notato dall'utente ("le celle sembrano scivolare
	// sotto la riga delle colonne"): si invalidano invece solo le
	// quattro bande (vecchia/nuova per ciascun asse) alte/larghe
	// quanto le intestazioni che servono davvero -- quelle vecchie
	// (dove il blit ha lasciato il fantasma, da ridisegnare come
	// celle normali) e quelle nuove (dove ora devono comparire le
	// intestazioni vere, altrimenti si vedrebbe il contenuto delle
	// celle scorso li' sotto).
	float oldTop = Bounds().top;
	float oldLeft = Bounds().left;
	BView::ScrollTo(where);

	if (fColHeaderView) fColHeaderView->Invalidate();
	if (fRowHeaderView) fRowHeaderView->Invalidate();
	BRect oldColHeaderBand(Bounds().left, oldTop, Bounds().right, oldTop + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) - 1);
	BRect newColHeaderBand(Bounds().left, where.y, Bounds().right, where.y + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) - 1);
	Invalidate(oldColHeaderBand);
	Invalidate(newColHeaderBand);

	
	BRect oldRowHeaderBand(oldLeft, Bounds().top, oldLeft + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) - 1, Bounds().bottom);
	BRect newRowHeaderBand(where.x, Bounds().top, where.x + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) - 1, Bounds().bottom);
	Invalidate(oldRowHeaderBand);
	Invalidate(newRowHeaderBand);

	// Blocca riquadri: le bande di celle congelate (non solo le
	// intestazioni sopra) sono anch'esse "incollate" allo schermo
	// durante lo scroll (vedi Draw()) -- stesso identico problema e
	// stessa soluzione: senza queste invalidazioni esplicite il blit
	// automatico di ScrollTo() le sposterebbe via come fantasmi
	// invece di lasciarle ferme.
	auto drawFrozenOffscreen = [&](BRect band, int c1, int c2, int r1, int r2, float xo, float yo) {
		BRect inter = band & updateRect;
		if (!inter.IsValid() || inter.Width() < 0 || inter.Height() < 0) return;
		BBitmap bmp(BRect(0, 0, inter.Width(), inter.Height()), B_RGB32, true);
		BView* ov = new BView(bmp.Bounds(), "frzBuf", B_FOLLOW_NONE, 0);
		if (bmp.Lock()) {
			bmp.AddChild(ov);
			ov->SetOrigin(-inter.left, -inter.top);
			ov->SetHighColor(255, 255, 255); ov->FillRect(inter);
			// Rysujemy komorki zamrozonego pasma bezposrednio na offscreen view
			for (int r = r1; r <= r2; r++) {
				if (fRowHidden[r - 1]) continue;
				for (int c = c1; c <= c2; c++) {
					if (fColHidden[c - 1]) continue;
					cell cc(c, r); CellStyle cs; if (fDoc) fDoc->GetCellStyle(cc, cs);
					BRect cr = CellRect(cc).OffsetByCopy(xo, yo);
					if (!cr.Intersects(inter)) continue;
					ov->SetHighColor(cs.fLowColor); ov->FillRect(cr);
					if (PrintGridEffective()) { ov->SetHighColor(220, 220, 220); ov->StrokeRect(cr); }
					BString txt = FormattedCellText(cc);
					if (txt.Length() > 0) {
						ov->SetHighColor(cs.fHighColor); ov->SetLowColor(cs.fLowColor);
						gFontSizeTable.SetFontID(ov, cs.fFont);
						font_height fh; ov->GetFontHeight(&fh);
						float lh = std::max((float)kRowHeight, fh.ascent + fh.descent + fh.leading);
						float tx = cr.left + 3;
						if (cs.fAlignment == eAlignCenter) tx = cr.left + (cr.Width() - ov->StringWidth(txt.String())) * 0.5f;
						else if (cs.fAlignment == eAlignRight) tx = cr.right - ov->StringWidth(txt.String()) - 3;
						BRegion rc(cr); ov->ConstrainClippingRegion(&rc);
						ov->DrawString(txt.String(), BPoint(tx, cr.top + lh - 5));
						ov->ConstrainClippingRegion(NULL);
					}
				}
			}
			ov->Sync(); bmp.RemoveChild(ov); bmp.Unlock();
			DrawBitmap(&bmp, BPoint(inter.left, inter.top));
		}
		delete ov;
	};
	if (fFrozenRows > 0) {
		BRect band(bounds.left, bounds.top + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight),
			bounds.right, bounds.top + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) + frozenH - 1);
		drawFrozenOffscreen(band, firstCol, lastCol, 1, fFrozenRows, 0, bounds.top);
	}
	if (fFrozenCols > 0) {
		BRect band(bounds.left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth), bounds.top,
			bounds.left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) + frozenW - 1, bounds.bottom);
		drawFrozenOffscreen(band, 1, fFrozenCols, firstRow, lastRow, bounds.left, 0);
	}
	if (fFrozenRows > 0) {
		float fy = bounds.top + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) + frozenH - 1;
		SetHighColor(45, 95, 180); SetPenSize(2.0f);
		StrokeLine(BPoint(bounds.left, fy), BPoint(bounds.right, fy));
		SetPenSize(1.0f);
	}
	if (fFrozenCols > 0) {
		float fx = bounds.left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) + frozenW - 1;
		SetHighColor(45, 95, 180); SetPenSize(2.0f);
		StrokeLine(BPoint(fx, bounds.top), BPoint(fx, bounds.bottom));
		SetPenSize(1.0f);
	}
	if (fFrozenRows > 0 && fFrozenCols > 0)
	{
		// Angolo (righe E colonne congelate): ferma su entrambi gli
		// assi, non scorre mai.
		BRect band(bounds.left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth), bounds.top + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight),
			bounds.left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) + frozenW - 1, bounds.top + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) + frozenH - 1);
		DrawCellBand(band, 1, fFrozenCols, 1, fFrozenRows, bounds.left, bounds.top);
	}

	// Titoli di stampa (righe/colonne da ripetere su OGNI pagina, vedi
	// SetPrintTitles): tre bande congelate come quelle di Blocca riquadri
	// sopra, ma con righe/colonne SCELTE (non 1..fFrozen) e solo durante
	// la stampa (fTitle* a zero = spente, mai a video). Stesso DrawCellBand
	// delle bande congelate: sfondo, griglia, bordi, unite e testo
	// riescono identici senza duplicare una riga di disegno. Disegnate
	// DOPO le bande congelate (stessa posizione in caso di sovrapposizione:
	// i titoli vincono). y0/x0 tengono conto di intestazione-testo e
	// intestazioni di riga/colonna quando stampate, come l'impaginazione
	// (vedi MainWindow::PrintBandHeights/PrintTitleSizes).
	if (fDoc)
	{
		float titleY0 = bounds.top + fPrintTopInset
			+ (fSuppressPrintHeaders ? 0 : (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight));
		float titleX0 = bounds.left + (fSuppressPrintHeaders ? 0 : (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth));
		bool validRows = fTitleRowFirst >= 1 && fTitleRowLast >= fTitleRowFirst
			&& fTitleRowFirst <= kRowCount;
		bool validCols = fTitleColFirst >= 1 && fTitleColLast >= fTitleColFirst
			&& fTitleColFirst <= kColCount;
		float titleRH = validRows ? TitleRowsHeight(fTitleRowFirst, fTitleRowLast) : 0;
		float titleCW = validCols ? TitleColsWidth(fTitleColFirst, fTitleColLast) : 0;
		if (validRows && titleRH > 0)
		{
			// Righe titolo sulle colonne dati (+ angolo sotto se ci sono
			// anche colonne titolo): yOrigin sposta la riga R1 a titleY0.
			BRect band(titleX0 + titleCW, titleY0, bounds.right, titleY0 + titleRH - 1);
			DrawCellBand(band, firstCol, lastCol, fTitleRowFirst, fTitleRowLast,
				0, titleY0 - (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) - fRowOffsets[fTitleRowFirst - 1]);
		}
		if (validCols && titleCW > 0)
		{
			// Colonne titolo sulle righe dati: xOrigin sposta la colonna
			// C1 a titleX0.
			BRect band(titleX0, titleY0 + titleRH, titleX0 + titleCW - 1, bounds.bottom);
			DrawCellBand(band, fTitleColFirst, fTitleColLast, firstRow, lastRow,
				titleX0 - (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) - fColOffsets[fTitleColFirst - 1], 0);
		}
		if (validRows && validCols && titleRH > 0 && titleCW > 0)
		{
			// Angolo titoli x titoli.
			BRect band(titleX0, titleY0, titleX0 + titleCW - 1, titleY0 + titleRH - 1);
			DrawCellBand(band, fTitleColFirst, fTitleColLast,
				fTitleRowFirst, fTitleRowLast,
				titleX0 - (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) - fColOffsets[fTitleColFirst - 1],
				titleY0 - (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) - fRowOffsets[fTitleRowFirst - 1]);
		}
	}

	// Selezione corrente: un rettangolo di piu' celle (trascinamento
	// del mouse, Maiusc+frecce, Ctrl+A) mostra una tinta leggera su
	// tutto l'intervallo (esclusa la cella attiva, lasciata bianca
	// cosi' resta leggibile) piu' un bordo attorno al rettangolo
	// intero; una selezione di una sola cella (il caso comune) resta
	// visivamente identica a prima -- il rettangolo dell'intervallo
	// coincide con quello della cella attiva, quindi il riempimento
	// "esclude se stesso" e non lascia alcuna tinta visibile.
	range selRange = SelectionRange();
	BRect selOuter = PinnedCellRect(selRange.TopLeft()) | PinnedCellRect(selRange.BotRight());
	// ActiveCellRect (non PinnedCellRect grezzo): se fSelection e'
	// l'angolo di una cella unita, il riquadro si estende a tutto
	// l'intervallo (vedi il commento sul metodo) -- altrimenti resta
	// largo una sola colonna/riga anche se la cella e' visivamente
	// unita con altre, facendola sembrare mai unita. Per il caso comune
	// di selezione a singola cella, selOuter deve combaciare con lo
	// stesso rettangolo esteso (altrimenti i due StrokeRect sotto
	// disegnerebbero due riquadri annidati invece di uno solo).
	BRect activeRect = ActiveCellRect(fSelection);
	if (selRange.left == selRange.right && selRange.top == selRange.bottom)
		selOuter = activeRect;

	if (selRange.left != selRange.right || selRange.top != selRange.bottom)
	{
		// B_OP_ALPHA/B_PIXEL_ALPHA con un colore ad alfa parziale
		// mescola la tinta con cio' che DrawCellBand ha gia' disegnato
		// sotto (sfondo e testo), invece di sostituirlo -- con la
		// modalita' di disegno predefinita B_OP_COPY (colore opaco) la
		// tinta copriva per intero il contenuto delle celle selezionate,
		// nascondendolo: bug reale segnalato dall'utente ("l'area
		// selezionata non e' trasparente e non mostra il contenuto delle
		// celle"). Ripristinata subito dopo: StrokeRect() sotto e il
		// resto di Draw() si aspettano B_OP_COPY.
		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		SetHighColor(80, 130, 220, 60);
		BRegion tint(selOuter);
		tint.Exclude(activeRect);
		FillRegion(&tint);
		SetDrawingMode(B_OP_COPY);
	}

	SetHighColor(30, 100, 200);
	StrokeRect(selOuter);
	StrokeRect(activeRect);
	StrokeRect(activeRect.InsetByCopy(1, 1));

	// Maniglia di riempimento automatico (Fase 29): stesso blu del
	// riquadro di selezione appena sopra (non il grigio delle maniglie
	// di ridimensionamento di immagini/grafici) apposta per legarla
	// visivamente alla SELEZIONE, non a un oggetto incorporato. Sempre
	// visibile (non solo al passaggio del mouse), stesso motivo gia'
	// scritto per le altre maniglie di questo file.
	FillRect(FillHandleRect());

	// Anteprima del riempimento in corso (armata da MouseDown, vedi
	// fAutoFilling): un riquadro tratteggiato (pattern B_MIXED_COLORS,
	// alterna HighColor/LowColor pixel per pixel -- lo standard BeOS/
	// Haiku per un bordo "in corso di trascinamento") sull'intervallo su
	// cui MouseUp scrivera' i nuovi valori se il rilascio avviene qui.
	if (fReorderingCol > 0 && fReorderTargetCol >= 1)
	{
		float gx = (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) + fColOffsets[fReorderTargetCol - 1];
		SetHighColor(225, 40, 40);
		SetPenSize(3.0f);
		StrokeLine(BPoint(gx, Bounds().top), BPoint(gx, Bounds().bottom));
		SetPenSize(1.0f);
	}
	if (fReorderingRow > 0 && fReorderTargetRow >= 1)
	{
		float gy = (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) + fRowOffsets[fReorderTargetRow - 1];
		SetHighColor(225, 40, 40);
		SetPenSize(3.0f);
		StrokeLine(BPoint(Bounds().left, gy), BPoint(Bounds().right, gy));
		SetPenSize(1.0f);
	}
	if (fDraggingRange)
	{
		BRect dstRect = PinnedCellRect(fDragTargetRange.TopLeft())
			| PinnedCellRect(fDragTargetRange.BotRight());
		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		SetHighColor(40, 165, 95, 45);
		FillRect(dstRect);
		SetDrawingMode(B_OP_COPY);
		SetHighColor(30, 145, 75);
		SetPenSize(2.0f);
		StrokeRect(dstRect);
		SetPenSize(1.0f);
	}
	if (fDraggingRange)
	{
		BRect dstRect = PinnedCellRect(fDragTargetRange.TopLeft())
			| PinnedCellRect(fDragTargetRange.BotRight());
		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		SetHighColor(40, 165, 95, 45);
		FillRect(dstRect);
		SetDrawingMode(B_OP_COPY);
		SetHighColor(30, 145, 75);
		SetPenSize(2.0f);
		StrokeRect(dstRect);
		SetPenSize(1.0f);
	}
	if (fDraggingRange)
	{
		fDraggingRange = false;
		range src = fDragSourceRange, dst = fDragTargetRange;
		bool copyMode = (modifiers() & (B_CONTROL_KEY | B_COMMAND_KEY)) != 0;
		if (fDoc && !(src.left == dst.left && src.top == dst.top))
		{
			range affected = UnionRange(src, dst);
			if (GuardProtectedEdit(copyMode ? dst : affected))
			{
				SaveUndoState(copyMode ? dst : affected);
				int nRows = src.bottom - src.top + 1, nCols = src.right - src.left + 1;
				struct DragCell { bool hasF; std::string form; Value val; CellStyle style; std::string link; };
				std::vector<std::vector<DragCell> > buf(nRows, std::vector<DragCell>(nCols));
				for (int r = 0; r < nRows; r++) {
					for (int c = 0; c < nCols; c++) {
						cell sc(src.left + c, src.top + r);
						buf[r][c].hasF = (fDoc->GetCellFormula(sc) != NULL);
						if (buf[r][c].hasF) { char fb[4000]; fDoc->GetCellFormula(sc, fb, sizeof(fb), false); buf[r][c].form = std::string("=") + fb; }
						else fDoc->GetValue(sc, buf[r][c].val);
						fDoc->GetCellStyle(sc, buf[r][c].style);
						buf[r][c].link = fDoc->GetHyperlink(sc);
						if (!copyMode) { fDoc->DisposeCell(sc); fDoc->SetHyperlink(sc, ""); }
					}
				}
				for (int r = 0; r < nRows; r++) {
					for (int c = 0; c < nCols; c++) {
						cell dc(dst.left + c, dst.top + r);
						if (buf[r][c].hasF) { try { TryToParseString(buf[r][c].form.c_str(), dc, fDoc, true); } catch (...) {} }
						else if (buf[r][c].val.fType == eNoData) fDoc->DisposeCell(dc);
						else fDoc->NewCell(dc, buf[r][c].val, NULL);
						fDoc->SetCellStyle(dc, buf[r][c].style);
						if (!buf[r][c].link.empty()) fDoc->SetHyperlink(dc, buf[r][c].link);
					}
				}
				RecalculateOwningWorkbook(affected);
				SetSelection(dst.TopLeft()); ExtendSelection(dst.BotRight());
				NotifySelectionChanged(); NotifyDocumentChanged();
			}
		}
		Invalidate();
	}
	if (fAutoFilling)
	{
		BRect previewRect = PinnedCellRect(fAutoFillPreviewRange.TopLeft())
			| PinnedCellRect(fAutoFillPreviewRange.BotRight());
		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		SetHighColor(30, 110, 220, 35);
		FillRect(previewRect);
		SetDrawingMode(B_OP_COPY);
		SetHighColor(20, 85, 190);
		SetPenSize(2.0f);
		StrokeRect(previewRect);
		SetPenSize(1.0f);
	}

	// Modalita' punta (vedi HandlePointModeArrow): un riquadro
	// tratteggiato arancione attorno alla cella (o all'intervallo, con
	// Maiusc+Freccia) appena puntata con le frecce durante l'editing in-
	// cella -- richiesto dall'utente per vedere subito quale cella sta
	// per finire nella formula, invece di doverlo dedurre dal solo testo
	// nell'editor. Colore ARANCIONE apposta, diverso sia dal blu della
	// selezione corrente sopra sia dal blu tratteggiato dell'anteprima
	// di riempimento appena sopra: le tre cose possono capitare vicine
	// (selezione sempre visibile, riempimento durante un trascinamento)
	// e non vanno confuse fra loro.
	if (fPointMode && fEditor)
	{
		range pointRange = fPointIsRange
			? range(std::min(fPointRangeAnchor.h, fPointAnchor.h), std::min(fPointRangeAnchor.v, fPointAnchor.v),
				std::max(fPointRangeAnchor.h, fPointAnchor.h), std::max(fPointRangeAnchor.v, fPointAnchor.v))
			: range(fPointAnchor.h, fPointAnchor.v, fPointAnchor.h, fPointAnchor.v);
		BRect pointRect = PinnedCellRect(pointRange.TopLeft()) | PinnedCellRect(pointRange.BotRight());
		// Arancione piu' saturo e penna piu' spessa (richiesto
		// dall'utente dopo aver visto la prima versione dal vivo: "puo'
		// essere leggermente piu' marcato") rispetto al blu della
		// selezione/anteprima di riempimento, che usano la penna
		// sottile predefinita.
		SetHighColor(255, 90, 0);
		SetLowColor(255, 255, 255);
		SetPenSize(2.0f);
		StrokeRect(pointRect, B_MIXED_COLORS);
		SetPenSize(1.0f);
	}

	// "Imposta pagina" senza intestazioni (vedi
	// SetSuppressPrintHeaders in SheetView.h): i due blocchi sotto
	// (righe qui, colonne in fondo a Draw()) vengono saltati del tutto
	// -- niente banda grigia, niente numeri/lettere, niente puntini di
	// ridimensionamento. Il resto del disegno non cambia.
	ConstrainClippingRegion(NULL);
	if (!fSuppressPrintHeaders && fPrintGridOverride)
	{
	// Intestazione di riga (numeri): "congelata" durante lo scroll
	// orizzontale -- stessa tecnica e stessa richiesta dell'utente
	// dell'intestazione di colonna sotto, ma sull'altro asse
	// (Bounds().left invece di Bounds().top). I numeri restano
	// comunque quelli delle righe davvero visibili, che seguono lo
	// scroll verticale normalmente (solo la coordinata orizzontale e'
	// "agganciata" al bordo sinistro della viewport).
	float rowHeaderLeft = Bounds().left;
	float rowHdrTop = std::max(updateRect.top, Bounds().top + fPrintTopInset + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight));
	SetHighColor(230, 230, 230);
	if (rowHdrTop <= updateRect.bottom)
		FillRect(BRect(rowHeaderLeft, rowHdrTop, rowHeaderLeft + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) - 1, updateRect.bottom));

	// Blocca riquadri: le etichette delle righe congelate (1..
	// fFrozenRows) restano "incollate" alla cima della viewport
	// (yOrigin = Bounds().top) insieme alla banda di celle che
	// etichettano, invece di scorrere via -- altrimenti la banda
	// congelata perderebbe la sua intestazione durante lo scroll
	// verticale. row/lastRow sopra partono gia' da fFrozenRows+1, quindi
	// questo ciclo copre l'intervallo complementare, mai sovrapposto.
	SetHighColor(0, 0, 0);
	for (int row = 1; row <= fFrozenRows; row++)
	{
		// Riga nascosta: nessuna etichetta (Excel non ne mostra una per
		// una riga che non occupa spazio a schermo). Bug reale: questa
		// formula usava fRowHeights[row-1] (l'altezza VERA/di
		// ripristino della riga, non il suo contributo effettivo alla
		// somma cumulativa quando nascosta, sempre zero) per posizionare
		// l'etichetta -- per una riga nascosta che era stata alta
		// (es. testo a capo su piu' righe) l'etichetta successiva
		// finiva spinta molto piu' in basso di dove sarebbe dovuta
		// essere, sovrapposta ad altre etichette gia' disegnate.
		if (fRowHidden[row - 1])
			continue;
		char name[16];
		snprintf(name, sizeof(name), "%d", row);
		BPoint pos(rowHeaderLeft + 4,
			Bounds().top + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) + fRowOffsets[row - 1] + fRowHeights[row - 1] - 6);
		DrawString(name, pos);
	}
	for (int row = firstRow; row <= lastRow; row++)
	{
		if (fRowHidden[row - 1])
			continue;
		char name[16];
		snprintf(name, sizeof(name), "%d", row);
		BPoint pos(rowHeaderLeft + 4,
			(fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) + fRowOffsets[row - 1] + fRowHeights[row - 1] - 6);
		DrawString(name, pos);
	}

	// Puntini sul confine fra due righe, nella colonna delle
	// intestazioni: indizio visivo di dove si puo' trascinare per
	// ridimensionare la riga (segnalato dall'utente dopo aver provato
	// il ridimensionamento senza nessun riferimento visivo -- prima
	// c'era solo la funzionalita', senza modo di scoprirla guardando
	// lo schermo). Non disegnato dopo l'ultima riga (row == kRowCount),
	// che non ha un confine "dopo" di se'.
	SetHighColor(195, 195, 195);
	StrokeLine(BPoint(rowHeaderLeft + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) - 1, updateRect.top),
		BPoint(rowHeaderLeft + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) - 1, updateRect.bottom));
	for (int row = 1; row <= fFrozenRows && row < kRowCount; row++) {
		if (fRowHidden[row - 1]) continue;
		float y = Bounds().top + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) + fRowOffsets[row];
		StrokeLine(BPoint(rowHeaderLeft, y), BPoint(rowHeaderLeft + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) - 1, y));
	}
	for (int row = firstRow; row <= lastRow && row < kRowCount; row++) {
		if (fRowHidden[row - 1]) continue;
		float y = (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) + fRowOffsets[row];
		StrokeLine(BPoint(rowHeaderLeft, y), BPoint(rowHeaderLeft + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) - 1, y));
	}
	if (selRange.top >= 1 && selRange.bottom <= kRowCount) {
		float y1 = (selRange.top <= fFrozenRows ? Bounds().top : 0) + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) + fRowOffsets[selRange.top - 1];
		float y2 = (selRange.bottom <= fFrozenRows ? Bounds().top : 0) + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) + fRowOffsets[selRange.bottom];
		SetHighColor(30, 100, 200);
		SetPenSize(2.0f);
		StrokeLine(BPoint(rowHeaderLeft + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) - 2, y1), BPoint(rowHeaderLeft + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) - 2, y2));
		SetPenSize(1.0f);
	}
	} // if (!fSuppressPrintHeaders) -- intestazione di riga

	// Grafici incorporati: prima dell'intestazione di colonna (sotto),
	// cosi' quest'ultima -- "congelata", quindi sempre sopra qualunque
	// altra cosa -- copre un eventuale grafico scorso proprio sotto di
	// lei, invece di comparire dietro. I dati si leggono dal vivo
	// (BuildChartSeries) a ogni ridisegno, non da un'istantanea
	// salvata -- cosi' un grafico incorporato riflette sempre lo stato
	// attuale delle celle sorgente.
	if (fCharts && fDoc)
	{
		for (size_t i = 0; i < fCharts->size(); i++)
		{
			const ChartObject& obj = (*fCharts)[i];
			if (!obj.frame.Intersects(updateRect))
				continue;

			// Dispersione (Fase 35): percorso a parte PRIMA del
			// controllo "piu' di due colonne" sotto -- un grafico a
			// dispersione ha SEMPRE esattamente due colonne (X, Y
			// entrambe numeriche), la stessa forma di un grafico a
			// barre/linee a singola serie, quindi va intercettato qui
			// per tipo, non dedotto dalla forma dell'intervallo.
			if (obj.type == eScatterChart)
			{
				std::vector<ScatterPoint> points;
				BuildScatterSeries(fDoc, obj.dataRange, points);
				DrawChartAntialiased(this, obj.frame, [&](BView* v, BRect f) {
					DrawScatterChart(v, f, points, obj.title, obj.seriesColors);
				});

				SetHighColor(80, 80, 80);
				FillRect(ChartResizeHandle(obj));
				if ((int)i == fSelectedChartIndex)
				{
					SetHighColor(30, 100, 200);
					StrokeRect(obj.frame);
				}
				continue;
			}

			// Un intervallo con piu' di due colonne e' un grafico a
			// serie multiple (Fase 17, vedi MultiChartData in
			// Chart.h) -- non supportato dalla torta (vedi il
			// commento su ChartView::Draw), che in quel caso usa
			// comunque solo le prime due colonne tramite il percorso
			// a singola serie sotto.
			// Numero di serie: esplicito se "valueColumns" e' popolato
			// (grafico importato con colonne valore non adiacenti, vedi
			// il commento su ChartObject::valueColumns in Chart.h),
			// altrimenti dedotto dalla larghezza di dataRange come
			// sempre -- riscrittura equivalente del vecchio
			// "columnCount > 2" per il caso comune (dataRange.right -
			// dataRange.left > 1 e' la stessa condizione), estesa per
			// il caso esplicito. Un grafico per RIGA (obj.rowOriented,
			// vedi ChartObject::valueRows in Chart.h) e' SEMPRE
			// multi-serie qui, anche con una sola riga valori: non
			// esiste un percorso a singola serie equivalente a
			// BuildChartSeries per quell'orientamento.
			int seriesCount = obj.rowOriented ? (int)obj.valueRows.size()
				: (!obj.valueColumns.empty()
					? (int)obj.valueColumns.size() : (obj.dataRange.right - obj.dataRange.left));
			if (seriesCount > 0 && obj.type != ePieChart
				&& (obj.rowOriented || seriesCount > 1))
			{
				MultiChartData multi;
				bool built = obj.rowOriented
					? BuildMultiChartSeriesRows(fDoc, obj.dataRange, multi, obj.valueRows)
					: BuildMultiChartSeries(fDoc, obj.dataRange, multi, obj.valueColumns);
				multi.seriesColors = obj.seriesColors;
				multi.seriesOptions = obj.seriesOptions;
				if (built)
				{
					DrawChartAntialiased(this, obj.frame, [&](BView* v, BRect f) {
						if (obj.type == eLineChart)
							DrawMultiLineChart(v, f, multi, obj.title);
						else if (obj.type == eAreaChart)
							DrawMultiAreaChart(v, f, multi, obj.title);
						else if (obj.type == eComboChart)
							DrawComboChart(v, f, multi, obj.title);
						else if (obj.type == eHBarChart)
							DrawGroupedHBarChart(v, f, multi, obj.title);
						else
							DrawGroupedBarChart(v, f, multi, obj.title);
					});
				}
				// Maniglia di ridimensionamento (Fase 20): sempre
				// visibile, stesso motivo gia' scritto per quella
				// delle immagini -- senza un indizio visivo permanente
				// l'interazione non sarebbe scopribile guardando lo
				// schermo.
				SetHighColor(80, 80, 80);
				FillRect(ChartResizeHandle(obj));
				// Riquadro di selezione (Fase 22, comando Elimina
				// grafico): stesso blu/stessa logica del riquadro di
				// selezione delle immagini -- senza questo indizio
				// visivo, un clic che seleziona il grafico (per poi
				// premere Canc) non avrebbe alcun riscontro a schermo.
				if ((int)i == fSelectedChartIndex)
				{
					SetHighColor(30, 100, 200);
					StrokeRect(obj.frame);
				}
				continue;
			}

			std::vector<ChartSeries> series;
			BuildChartSeries(fDoc, obj.dataRange, series);
			DrawChartAntialiased(this, obj.frame, [&](BView* v, BRect f) {
				DrawChart(v, f, series, obj.type, obj.title, obj.seriesColors);
			});

			SetHighColor(80, 80, 80);
			FillRect(ChartResizeHandle(obj));
			if ((int)i == fSelectedChartIndex)
			{
				SetHighColor(30, 100, 200);
				StrokeRect(obj.frame);
			}
		}
	}

	// Slicer (Tier 4, vedi Slicer.h): un riquadro con una barra titolo
	// (trascinabile) e un elenco di pulsanti, uno per valore distinto
	// della colonna AutoFilter che controllano -- letti dal vivo
	// (UniqueColumnValues/IsColumnValueVisible) a ogni ridisegno, stesso
	// principio "sempre aggiornato" dei grafici sopra.
	if (fSlicers && fDoc)
	{
		for (size_t i = 0; i < fSlicers->size(); i++)
		{
			const SlicerObject& obj = (*fSlicers)[i];
			if (!obj.frame.Intersects(updateRect))
				continue;

			SetHighColor(255, 255, 255);
			FillRect(obj.frame);
			SetHighColor(120, 120, 120);
			StrokeRect(obj.frame);

			BRect titleBar = SlicerTitleBarRect(obj);
			SetHighColor(210, 210, 210);
			FillRect(titleBar);
			SetHighColor(0, 0, 0);
			SetFont(be_bold_font);
			DrawString(obj.title.String(), BPoint(titleBar.left + 4, titleBar.bottom - 6));
			SetFont(be_plain_font);

			std::vector<BRect> buttonRects;
			std::vector<BString> buttonValues;
			SlicerButtonRects(obj, &buttonRects, &buttonValues);
			for (size_t b = 0; b < buttonRects.size(); b++)
			{
				bool visible = IsColumnValueVisible(obj.columnIndex, buttonValues[b]);
				SetHighColor(visible ? 225 : 245, visible ? 235 : 220, visible ? 250 : 220);
				FillRect(buttonRects[b]);
				SetHighColor(160, 160, 160);
				StrokeRect(buttonRects[b]);
				SetHighColor(0, 0, 0);
				DrawString(buttonValues[b].String(),
					BPoint(buttonRects[b].left + 4, buttonRects[b].bottom - 5));
			}

			SetHighColor(80, 80, 80);
			FillRect(SlicerResizeHandle(obj));
			if ((int)i == fSelectedSlicerIndex)
			{
				SetHighColor(30, 100, 200);
				StrokeRect(obj.frame);
			}
		}
	}

	// Immagini incorporate (Fase 12): stesso principio dei grafici
	// sopra ma ancorate a una cella (anchor+scarto in pixel, come
	// l'anchor XLSX originale) invece di un BRect assoluto -- cosi'
	// seguono la cella se righe/colonne cambiano dimensione, esattamente
	// come in Excel vero (vedi il commento su EmbeddedImage in
	// EmbeddedImage.h).
	if (fImages && fDoc)
	{
		for (size_t i = 0; i < fImages->size(); i++)
		{
			const EmbeddedImage& img = (*fImages)[i];
			BRect frame = ImageFrame(img);
			if (!frame.Intersects(updateRect))
				continue;

			BBitmap* bitmap = DecodeImageBytes(img.pngData);
			if (bitmap)
			{
				// Bug reale: senza questo cambio di modalita' resta
				// attiva B_OP_COPY (l'impostazione predefinita di
				// BView, mai toccata fin qui in questo Draw()), che
				// scrive il colore del bitmap cosi' com'e' ignorando
				// il canale alpha -- un PNG con sfondo trasparente
				// mostrerebbe uno sfondo pieno/nero invece della
				// cella sottostante. Stesso schema gia' in uso sopra
				// per il tinteggio della selezione (righe 1832-1838).
				SetDrawingMode(B_OP_ALPHA);
				SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
				DrawBitmap(bitmap, bitmap->Bounds(), frame);
				SetDrawingMode(B_OP_COPY);
				delete bitmap;
			}

			// Maniglia di ridimensionamento: sempre visibile (non solo al
			// passaggio del mouse), stesso motivo gia' scritto per i
			// puntini di ridimensionamento riga/colonna -- senza un
			// indizio visivo permanente l'interazione non sarebbe
			// scopribile guardando lo schermo.
			SetHighColor(80, 80, 80);
			FillRect(ImageResizeHandle(img));

			// Riquadro di selezione (Fase 16, comando Elimina immagine):
			// stesso blu/stessa logica del riquadro di selezione delle
			// celle (vedi piu' sotto in questo Draw()) -- senza questo
			// indizio visivo, un clic che seleziona l'immagine (per poi
			// premere Canc) non avrebbe alcun riscontro a schermo.
			if ((int)i == fSelectedImageIndex)
			{
				SetHighColor(30, 100, 200);
				StrokeRect(frame);
			}
		}
	}

	// Testo di intestazione pagina ("Imposta pagina", con codici &P/&N/
	// &D): banda congelata in cima alla pagina, SOPRA le lettere di
	// colonna -- copre di bianco la coda della pagina precedente che
	// DrawCellBand ha disegnato fin qui (stesso meccanismo
	// dell'intestazione ripetuta, vedi il commento in PrintLayout.cpp),
	// poi centra il testo sull'area dati. Solo durante la stampa
	// (fPrintTopInset > 0 e testo non vuoto), mai a video.
	if (fPrintTopInset > 0 && fPrintHeaderText.Length() > 0)
	{
		SetHighColor(255, 255, 255);
		FillRect(BRect(updateRect.left, Bounds().top,
			updateRect.right, Bounds().top + fPrintTopInset - 1));
		SetHighColor(0, 0, 0);
		BString expanded = ExpandPrintHeaderCodes(fPrintHeaderText.String(),
			fPrintPageNum, fPrintPageCount);
		float dataLeft = Bounds().left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth);
		float textX = dataLeft + (updateRect.right - dataLeft - StringWidth(expanded.String())) / 2;
		if (textX < dataLeft)
			textX = dataLeft;
		DrawString(expanded.String(), BPoint(textX, Bounds().top + fPrintTopInset - 6));
	}

	// Intestazione di colonna (lettere): "congelata" durante lo scroll
	// verticale -- disegnata sempre all'inizio dell'area visibile
	// (Bounds().top, che segue la posizione corrente di scroll), non a
	// una posizione fissa nel canvas virtuale (com'era prima, e come
	// resta l'intestazione di riga sopra) -- richiesta esplicita
	// dell'utente dopo aver visto la prima versione della UI. Segue
	// comunque lo scroll orizzontale normalmente (le lettere restano
	// allineate alle colonne vere): solo la coordinata verticale e'
	// "agganciata" alla cima della viewport, non quella orizzontale.
	// Disegnata per ultima cosi' resta sopra a tutto il resto
	// (contenuto delle celle, grafici) che le scorre sotto. Saltata
	// insieme a quella di riga sopra quando le intestazioni di stampa
	// sono disattivate (vedi il commento su fSuppressPrintHeaders).
	// Con testo di intestazione pagina, scende di fPrintTopInset (0 a
	// video e senza intestazione: identica a prima).
	if (!fSuppressPrintHeaders)
	{
	float headerTop = Bounds().top + fPrintTopInset;
	BRect hdrBand(updateRect.left, headerTop, updateRect.right, headerTop + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) - 1);
	if (hdrBand.Intersects(updateRect) && hdrBand.Width() >= 0) {
		BBitmap offBmp(BRect(0, 0, hdrBand.Width(), (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) - 1), B_RGB32, true);
		BView* ov = new BView(offBmp.Bounds(), "hdrBuf", B_FOLLOW_NONE, 0);
		if (offBmp.Lock()) {
			offBmp.AddChild(ov);
			float ox = hdrBand.left;
			ov->SetHighColor(230, 230, 230);
			ov->FillRect(offBmp.Bounds());
			ov->SetHighColor(0, 0, 0);
			ov->SetLowColor(230, 230, 230);
			for (int col = 1; col <= fFrozenCols; col++) {
				char name[8]; ColumnName(col, name);
				ov->DrawString(name, BPoint(Bounds().left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) + fColOffsets[col - 1] + 4 - ox, (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) - 6));
			}
			for (int col = firstCol; col <= lastCol; col++) {
				char name[8]; ColumnName(col, name);
				ov->DrawString(name, BPoint((fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) + fColOffsets[col - 1] + 4 - ox, (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) - 6));
			}
			ov->SetHighColor(195, 195, 195);
			ov->StrokeLine(BPoint(0, (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) - 1), BPoint(hdrBand.Width(), (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) - 1));
			for (int col = 1; col <= fFrozenCols && col < kColCount; col++) {
				float x = Bounds().left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) + fColOffsets[col] - ox;
				ov->StrokeLine(BPoint(x, 0), BPoint(x, (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) - 1));
			}
			for (int col = firstCol; col <= lastCol && col < kColCount; col++) {
				float x = (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) + fColOffsets[col] - ox;
				ov->StrokeLine(BPoint(x, 0), BPoint(x, (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) - 1));
			}
			if (selRange.left >= 1 && selRange.right <= kColCount) {
				float x1 = (selRange.left <= fFrozenCols ? Bounds().left : 0) + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) + fColOffsets[selRange.left - 1] - ox;
				float x2 = (selRange.right <= fFrozenCols ? Bounds().left : 0) + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) + fColOffsets[selRange.right] - ox;
				ov->SetHighColor(30, 100, 200); ov->SetPenSize(2.0f);
				ov->StrokeLine(BPoint(x1, (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) - 2), BPoint(x2, (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) - 2));
			}
			ov->SetHighColor(230, 230, 230);
			ov->FillRect(BRect(Bounds().left - ox, 0, Bounds().left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) - 2 - ox, (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) - 2));
			ov->SetHighColor(195, 195, 195);
			ov->StrokeLine(BPoint(Bounds().left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) - 1 - ox, 0), BPoint(Bounds().left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) - 1 - ox, (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) - 1));
			ov->Sync();
			offBmp.RemoveChild(ov);
			offBmp.Unlock();
			DrawBitmap(&offBmp, BPoint(hdrBand.left, hdrBand.top));
		}
		delete ov;
	}
	} // if (!fSuppressPrintHeaders) -- intestazione di colonna

	// Testo di pie' di pagina ("Imposta pagina", stessi codici
	// dell'intestazione): banda congelata in fondo alla pagina --
	// l'impaginazione la esclude gia' dai dati (vedi ComputePrintJobLayout),
	// qui si copre di bianco l'eventuale coda disegnata e si centra il
	// testo sull'area dati. Dopo TUTTO il resto (anche dopo le
	// intestazioni di riga/colonna, la cui banda verticale arriva fin qui
	// e va coperta nell'angolo). Solo durante la stampa, mai a video.
	if (fPrintFooterH > 0 && fPrintFooterText.Length() > 0)
	{
		SetHighColor(255, 255, 255);
		FillRect(BRect(updateRect.left, updateRect.bottom - fPrintFooterH + 1,
			updateRect.right, updateRect.bottom));
		SetHighColor(0, 0, 0);
		BString expanded = ExpandPrintHeaderCodes(fPrintFooterText.String(),
			fPrintPageNum, fPrintPageCount);
		float dataLeft = Bounds().left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth);
		float textX = dataLeft + (updateRect.right - dataLeft - StringWidth(expanded.String())) / 2;
		if (textX < dataLeft)
			textX = dataLeft;
		DrawString(expanded.String(), BPoint(textX, updateRect.bottom - 6));
	}
}

void SheetView::MouseDown(BPoint where)
{
	if (fEditor) {
		BRect b = Bounds();
		if (where.x >= b.left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) && where.y >= b.top + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight)) {
			cell ptCell = CellAt(where);
			if (HandlePointModeMouse(ptCell, false)) {
				fMousePointDragging = true;
				SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
				return;
			}
		}
		CommitEditing(false);
	}

	// Ridimensionamento riga/colonna: trascinando il confine fra due
	// intestazioni si allarga/stringe quella colonna/riga. Controllato
	// PRIMA di tutto il resto (che oggi non fa nulla per un clic
	// sull'intestazione, vedi sotto), cosi' la maniglia ha sempre la
	// precedenza sul resto. Le bande delle intestazioni sono
	// "congelate" durante lo scroll (vedi Draw(): headerTop/
	// rowHeaderLeft seguono Bounds().top/Bounds().left, non 0 fisso),
	// quindi il confronto usa Bounds() per restare corretto anche a
	// foglio scorso, non solo appena aperto.
	BRect bounds = Bounds();
	if (where.y >= bounds.top && where.y < bounds.top + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight)
		&& where.x >= bounds.left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth))
	{
		// Tasto destro sull'intestazione di colonna: menu Inserisci/Elimina
		// colonna invece di selezione/ridimensionamento. Controllato PRIMA
		// della maniglia di ridimensionamento: trascinare un bordo col destro
		// non deve mai allargare la colonna, come per le immagini sotto che
		// controllano B_SECONDARY_MOUSE_BUTTON prima dello spostamento col
		// sinistro.
		{
			BMessage* btnMsg = Window() ? Window()->CurrentMessage() : NULL;
			int32 buttons = 0;
			if (btnMsg)
				btnMsg->FindInt32("buttons", &buttons);
			if (buttons & B_SECONDARY_MOUSE_BUTTON) {
				int rightCol = ColumnAtX(where.x - (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth));
				ShowColumnHeaderContextMenu(rightCol, where);
				return;
			}
		}
		int col = ColumnBoundaryAt(where.x - (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth));
		if (col > 0)
		{
			int32 hdrClicks = 1;
			if (BMessage* cm = Window() ? Window()->CurrentMessage() : NULL) cm->FindInt32("clicks", &hdrClicks);
			if (hdrClicks >= 2 && fDoc) {
				range b; fDoc->GetBounds(b);
				float bestW = kMinColWidth;
				for (int r = 1; r <= b.bottom; r++) {
					BString txt = FormattedCellText(cell(col, r));
					if (txt.Length() == 0) continue;
					range mr; if (fDoc->GetMergedRange(cell(col, r), &mr) && mr.left != mr.right) continue;
					CellStyle cs; fDoc->GetCellStyle(cell(col, r), cs);
					gFontSizeTable.SetFontID(this, cs.fFont);
					float w = StringWidth(txt.String()) + 14.0f;
					if (w > bestW) bestW = w;
				}
				SetFont(be_plain_font);
				SetSingleColumnWidth(col, bestW);
				return;
			}
			fResizingColumn = col;
			fResizeDragStart = where.x;
			fResizeStartSize = fColWidths[col - 1];
			SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
			return;
		}

		// Non su una maniglia di ridimensionamento: un clic altrove
		// sull'intestazione di colonna seleziona l'intera colonna
		// (Maiusc la estende dall'ancora corrente fino alla colonna
		// cliccata, come un clic normale su una cella) -- come Excel/
		// LibreOffice Calc. Mancava del tutto prima d'ora: bug
		// segnalato dall'utente ("non posso selezionare l'intera
		// colonna o l'intera riga").
		//
		// L'intervallo di righe e' sempre [1, kRowCount] (tutta la
		// colonna) indipendentemente dalla riga dell'ancora corrente:
		// SetSelection() qui sotto fissa entrambi gli angoli sulla
		// riga kRowCount, poi ExtendSelection() sposta solo l'angolo
		// "attivo" alla riga 1 -- la cella attiva finale (fSelection)
		// resta quindi in cima, visibile, invece di trascinare la
		// vista fino in fondo al foglio (16384 righe) come farebbe
		// lasciandola sull'ultima riga.
		int clickedCol = ColumnAtX(where.x - (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth));
		int32 mods = 0;
		BMessage* msg = Window() ? Window()->CurrentMessage() : NULL;
		if (msg)
			msg->FindInt32("modifiers", &mods);
		int anchorCol = (mods & B_SHIFT_KEY) ? fAnchor.h : clickedCol;
		SetSelection(cell(anchorCol, kRowCount));
		ExtendSelection(cell(clickedCol, 1));
		fDraggingColHeader = true;
		SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
		return;
	}
	if (where.x >= bounds.left && where.x < bounds.left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth)
		&& where.y >= bounds.top + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight))
	{
		// Stesso principio del blocco colonna sopra, per l'intestazione di
		// riga: tasto destro apre Inserisci/Elimina riga, mai
		// ridimensionamento.
		{
			BMessage* btnMsg = Window() ? Window()->CurrentMessage() : NULL;
			int32 buttons = 0;
			if (btnMsg)
				btnMsg->FindInt32("buttons", &buttons);
			if (buttons & B_SECONDARY_MOUSE_BUTTON) {
				int rightRow = RowAtY(where.y - (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight));
				ShowRowHeaderContextMenu(rightRow, where);
				return;
			}
		}
		int row = RowBoundaryAt(where.y - (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight));
		if (row > 0)
		{
			int32 hdrClicks = 1;
			if (BMessage* cm = Window() ? Window()->CurrentMessage() : NULL) cm->FindInt32("clicks", &hdrClicks);
			if (hdrClicks >= 2 && fDoc) {
				range b; fDoc->GetBounds(b);
				float bestH = kRowHeight;
				for (int c = 1; c <= b.right; c++) {
					BString txt = FormattedCellText(cell(c, row));
					if (txt.Length() == 0) continue;
					CellStyle cs; fDoc->GetCellStyle(cell(c, row), cs);
					gFontSizeTable.SetFontID(this, cs.fFont);
					font_height fh; GetFontHeight(&fh);
					float h = ceilf(fh.ascent + fh.descent + fh.leading) + 6.0f;
					if (h > bestH) bestH = h;
				}
				SetFont(be_plain_font);
				fRowHeights[row - 1] = bestH;
				RebuildRowOffsets(); UpdateCanvasSize(); Invalidate();
				return;
			}
			fResizingRow = row;
			fResizeDragStart = where.y;
			fResizeStartSize = fRowHeights[row - 1];
			SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
			return;
		}

		// Stesso principio dell'intestazione di colonna sopra, per la
		// riga intera (colonne [1, kColCount] sempre complete, cella
		// attiva finale a sinistra invece che sull'ultima colonna).
		int clickedRow = RowAtY(where.y - (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight));
		int32 mods = 0;
		BMessage* msg = Window() ? Window()->CurrentMessage() : NULL;
		if (msg)
			msg->FindInt32("modifiers", &mods);
		int anchorRow = (mods & B_SHIFT_KEY) ? fAnchor.v : clickedRow;
		SetSelection(cell(kColCount, anchorRow));
		ExtendSelection(cell(1, clickedRow));
		fDraggingRowHeader = true;
		SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
		return;
	}

	// Bug scoperto implementando Blocca riquadri: le bande delle
	// intestazioni sono "congelate" (vedi sopra), quindi il confronto
	// deve usare bounds.left/bounds.top come i controlli di
	// ridimensionamento appena sopra, non 0 fisso -- altrimenti un
	// clic sull'intestazione dopo aver scorso il foglio (ma non su una
	// maniglia di ridimensionamento) non veniva scartato: proseguiva
	// fino a CellAt(), selezionando una cella quasi a caso invece di
	// non fare nulla.
	if (where.x < bounds.left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) || where.y < bounds.top + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight))
		return;

	// Trascinamento con il tasto destro per esportare un'immagine fuori
	// dal programma (vedi fPendingExportImageIndex in SheetView.h):
	// controllato PRIMA di tutto il resto che segue su un'immagine
	// (che non guarda mai quale tasto e' premuto), altrimenti un clic
	// destro cadrebbe comunque nello spostamento/ridimensionamento col
	// tasto sinistro sotto. Non chiama ancora DragMessage() qui: arma
	// solo un potenziale trascinamento, avviato davvero da MouseMoved
	// solo oltre una soglia minima -- un clic destro senza trascinare
	// deve poter restare libero per un futuro menu contestuale.
	{
		int32 buttons = 0;
		BMessage* mouseMsg = Window() ? Window()->CurrentMessage() : NULL;
		if (mouseMsg)
			mouseMsg->FindInt32("buttons", &buttons);

		if ((buttons & B_SECONDARY_MOUSE_BUTTON) && fImages)
		{
			for (int i = (int)fImages->size() - 1; i >= 0; i--)
			{
				if (ImageFrame((*fImages)[i]).Contains(where))
				{
					fPendingExportImageIndex = i;
					fExportDragStart = where;
					SelectImage(i);
					// NIENTE B_LOCK_WINDOW_FOCUS qui (a differenza degli
					// altri trascinamenti in questo file): quel flag
					// forza OGNI evento successivo, rilascio compreso, a
					// tornare comunque a questa finestra anche se il
					// puntatore e' sopra Tracker o un'altra applicazione
					// -- intercettava il rilascio PRIMA che il window
					// server potesse consegnarlo al vero bersaglio,
					// facendo ricadere il trascinamento su se stessi ogni
					// volta (bug reale, diagnosticato dall'utente: il
					// rilascio tornava sempre alla nostra finestra con
					// coordinate locali enormi, anche rilasciando
					// visibilmente sul Desktop). La normale consegna di
					// MouseMoved (senza blocco) basta a rilevare la
					// soglia qui sotto, dato che il movimento iniziale
					// resta quasi sempre dentro i confini di questa
					// vista, molto piu' larga della soglia stessa; una
					// volta chiamato DragMessage(), il resto del
					// trascinamento e' comunque gestito dal sistema, non
					// da questa vista.
					return;
				}
			}
		}
	}

	// Ridimensionamento di un grafico incorporato (Fase 20, richiesta
	// esplicita dell'utente): la maniglia (ChartResizeHandle, angolo in
	// basso a destra) e' un bersaglio piu' piccolo e piu' specifico del
	// corpo del grafico, quindi va controllata PRIMA dello spostamento
	// sotto -- altrimenti un clic sulla maniglia sposterebbe il grafico
	// invece di ridimensionarlo, dato che la maniglia e' sempre
	// contenuta nel suo frame. Stesso ciclo all'INDIETRO del blocco
	// sotto, stesso motivo (un grafico sopra un altro ha la precedenza
	// nella zona di sovrapposizione).
	if (fCharts)
	{
		for (int i = (int)fCharts->size() - 1; i >= 0; i--)
		{
			if (ChartResizeHandle((*fCharts)[i]).Contains(where))
			{
				fResizingChartIndex = i;
				fResizeChartStart = where;
				fResizeChartStartFrame = (*fCharts)[i].frame;
				SelectChart(i);
				SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
				return;
			}
		}
	}

	// Trascinamento di un grafico incorporato (Fase 17, richiesta
	// esplicita dell'utente): un clic dentro il suo rettangolo (il
	// BRect assoluto ChartObject::frame, lo stesso usato da Draw() per
	// disegnarlo) lo afferra per spostarlo invece di selezionare la
	// cella sotto -- stessa precedenza delle immagini sotto, controllato
	// PRIMA della selezione normale. Ciclo all'INDIETRO, stesso motivo
	// del trascinamento immagini: un grafico disegnato sopra un altro
	// (ultimo nell'elenco, vedi Draw()) ha la precedenza su un clic
	// nella zona di sovrapposizione.
	if (fCharts)
	{
		int32 chartClicks = 1;
		BMessage* chartMsg = Window() ? Window()->CurrentMessage() : NULL;
		if (chartMsg)
			chartMsg->FindInt32("clicks", &chartClicks);

		for (int i = (int)fCharts->size() - 1; i >= 0; i--)
		{
			if ((*fCharts)[i].frame.Contains(where))
			{
				// Doppio clic sul corpo di un grafico gia' incorporato:
				// riapre ChartWindow precompilata con le sue impostazioni
				// attuali (intervallo/tipo/titolo) invece di afferrarlo
				// per spostarlo -- stessa richiesta esplicita
				// dell'utente ("si potrebbe avere un editor dei grafici
				// dopo averli creati?"), motivata da grafici con
				// etichette sovrapposte o il tipo sbagliato che prima si
				// potevano solo cancellare e ricreare da zero.
				if (chartClicks >= 2)
				{
					SelectChart(i);
					MainWindow* win = dynamic_cast<MainWindow*>(Window());
					if (win)
						win->EditChart(i);
					return;
				}
				fDraggingChartIndex = i;
				fDragChartStart = where;
				fDragChartStartFrame = (*fCharts)[i].frame;
				SelectChart(i);
				SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
				return;
			}
		}
	}

	// Ridimensionamento di uno slicer (Tier 4): stesso principio esatto
	// del ridimensionamento grafico sopra, controllato PRIMA sia del
	// clic sul pulsante sia del trascinamento (la maniglia e' un
	// bersaglio piu' piccolo e specifico).
	if (fSlicers)
	{
		for (int i = (int)fSlicers->size() - 1; i >= 0; i--)
		{
			if (SlicerResizeHandle((*fSlicers)[i]).Contains(where))
			{
				fResizingSlicerIndex = i;
				fResizeSlicerStart = where;
				fResizeSlicerStartFrame = (*fSlicers)[i].frame;
				SelectSlicer(i);
				SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
				return;
			}
		}
	}

	// Clic su un pulsante dello slicer (Tier 4): esattamente lo stesso
	// cambio di stato di un clic su una voce del menu a tendina
	// dell'AutoFilter (ShowAutoFilterMenu sopra) -- un valore sempre
	// visibile diventa escluso e viceversa. NON annullabile (Undo),
	// stessa scelta gia' fatta per il menu a tendina: e' un cambio di
	// filtro interattivo, non una modifica al documento nel senso di
	// Annulla/Ripeti. Controllato PRIMA del trascinamento sotto: il
	// corpo dello slicer e' tutto pulsanti, solo la barra del titolo
	// trascina.
	if (fSlicers)
	{
		for (int i = (int)fSlicers->size() - 1; i >= 0; i--)
		{
			const SlicerObject& obj = (*fSlicers)[i];
			std::vector<BRect> buttonRects;
			std::vector<BString> buttonValues;
			SlicerButtonRects(obj, &buttonRects, &buttonValues);
			for (size_t b = 0; b < buttonRects.size(); b++)
			{
				if (buttonRects[b].Contains(where))
				{
					bool wasVisible = IsColumnValueVisible(obj.columnIndex, buttonValues[b]);
					SetColumnValueHidden(obj.columnIndex, buttonValues[b], wasVisible);
					SelectSlicer(i);
					return;
				}
			}
		}
	}

	// Trascinamento di uno slicer: solo la barra del titolo (vedi il
	// commento sopra su SlicerTitleBarRect/perche' il corpo non
	// trascina), stesso principio esatto del trascinamento grafico sopra.
	if (fSlicers)
	{
		for (int i = (int)fSlicers->size() - 1; i >= 0; i--)
		{
			if (SlicerTitleBarRect((*fSlicers)[i]).Contains(where))
			{
				fDraggingSlicerIndex = i;
				fDragSlicerStart = where;
				fDragSlicerStartFrame = (*fSlicers)[i].frame;
				SelectSlicer(i);
				SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
				return;
			}
		}
	}

	// Ridimensionamento di un'immagine incorporata: la maniglia
	// (ImageResizeHandle, angolo in basso a destra) e' un bersaglio piu'
	// piccolo e piu' specifico del corpo dell'immagine, quindi va
	// controllata PRIMA dello spostamento sotto -- altrimenti un clic
	// sulla maniglia sposterebbe l'immagine invece di ridimensionarla,
	// dato che la maniglia e' sempre contenuta nel suo ImageFrame.
	// Stesso ciclo all'INDIETRO del blocco sotto, stesso motivo.
	if (fImages)
	{
		for (int i = (int)fImages->size() - 1; i >= 0; i--)
		{
			const EmbeddedImage& img = (*fImages)[i];
			if (ImageResizeHandle(img).Contains(where))
			{
				fResizingImageIndex = i;
				fResizeImageStart = where;
				fResizeImageStartWidth = img.width;
				fResizeImageStartHeight = img.height;
				SelectImage(i);
				SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
				return;
			}
		}
	}

	// Trascinamento di un'immagine incorporata: un clic dentro il suo
	// rettangolo (ImageFrame, lo stesso usato da Draw() per disegnarla)
	// la afferra per spostarla invece di selezionare la cella sotto --
	// stessa precedenza delle maniglie di ridimensionamento sopra,
	// controllato PRIMA della selezione normale. Ciclo all'INDIETRO:
	// un'immagine disegnata sopra un'altra (ultima nell'elenco, vedi
	// Draw()) deve avere la precedenza su un clic nell'area dove si
	// sovrappongono.
	if (fImages)
	{
		for (int i = (int)fImages->size() - 1; i >= 0; i--)
		{
			const EmbeddedImage& img = (*fImages)[i];
			if (ImageFrame(img).Contains(where))
			{
				fDraggingImageIndex = i;
				fDragImageStart = where;
				fDragImageStartOffsetX = img.offsetX;
				fDragImageStartOffsetY = img.offsetY;
				SelectImage(i);
				SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
				return;
			}
		}
	}

	// Riempimento automatico (Fase 29): la maniglia in basso a destra
	// della selezione e' un bersaglio piccolo e specifico, quindi va
	// controllata PRIMA della selezione normale sotto -- stessa
	// precedenza delle maniglie di ridimensionamento di immagini/
	// grafici piu' sopra. Niente ciclo all'indietro qui: esiste al
	// massimo UNA selezione (e quindi una sola maniglia) per volta.
	if (SelectionBorderContains(where))
	{
		fDraggingRange = true;
		fDragSourceRange = SelectionRange();
		fDragTargetRange = fDragSourceRange;
		cell grab = CellAt(where);
		fDragGrabOffset = cell(std::max(0, grab.h - fDragSourceRange.left), std::max(0, grab.v - fDragSourceRange.top));
		SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
		return;
	}
	if (FillHandleRect().Contains(where))
	{
		fAutoFilling = true;
		fAutoFillSourceRange = SelectionRange();
		fAutoFillPreviewRange = fAutoFillSourceRange;
		fAutoFillDragStart = where;
		SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
		return;
	}

	cell c = CellAt(where);

	// AutoFilter: un clic sulla freccia a discesa dell'intestazione (non
	// genericamente sulla cella) apre il menu dei valori invece di
	// selezionare la cella come al solito -- controllato PRIMA della
	// normale gestione della selezione sotto, stessa precedenza delle
	// maniglie di ridimensionamento piu' sopra.
	if (fHasAutoFilter && c.v == fAutoFilterRange.top
		&& c.h >= fAutoFilterRange.left && c.h <= fAutoFilterRange.right
		&& AutoFilterArrowRect(c.h).Contains(where))
	{
		ShowAutoFilterMenu(c.h, where);
		return;
	}

	// Convalida dati (Fase 13): stessa precedenza dell'AutoFilter
	// sopra -- un clic sulla freccia apre l'elenco invece di
	// selezionare la cella. Solo per eListValidation: un intervallo
	// numerico non ha nessun elenco da mostrare in un menu.
	if (fDoc && fDoc->GetValidation(c).type == eListValidation
		&& ValidationArrowRect(c).Contains(where))
	{
		ShowValidationMenu(c, where);
		return;
	}

	// Celle unite: un clic in un punto qualunque dell'intervallo unito
	// deve selezionare la stessa cella logica (l'angolo in alto a
	// sinistra, l'unica che porta davvero contenuto/stile -- stesso
	// principio gia' in uso per il disegno, vedi Draw() sotto) invece
	// della cella fisica sotto il dito: senza questo, un clic su E4 di
	// un intervallo unito D4:F4 selezionava E4 (vuota, nessun valore)
	// invece di D4, facendo sembrare la cella mai unita. Bug reale
	// segnalato dall'utente su un file reale con celle unite.
	if (fDoc)
	{
		range mergedRange;
		if (fDoc->GetMergedRange(c, &mergedRange))
			c = cell(mergedRange.left, mergedRange.top);
	}

	int32 clicks = 1;
	int32 mods = 0;
	BMessage* msg = Window() ? Window()->CurrentMessage() : NULL;
	if (msg)
	{
		msg->FindInt32("clicks", &clicks);
		msg->FindInt32("modifiers", &mods);
	}

	// Collegamenti ipertestuali (Fase 13): Ctrl+click apre il
	// collegamento della cella, come LibreOffice Calc -- non un click
	// semplice, che resterebbe altrimenti impossibile da usare per
	// selezionare/modificare una cella con un URL senza lanciare ogni
	// volta il browser. Seleziona comunque la cella prima di uscire,
	// stesso comportamento di un click normale.
	int32 hlBtns = 0; if (msg) msg->FindInt32("buttons", &hlBtns);
	if (!(mods & B_SHIFT_KEY) && !(hlBtns & B_SECONDARY_MOUSE_BUTTON) && clicks == 1 && fDoc && fDoc->HasHyperlink(c))
	{
		SetSelection(c);
		MainWindow* win = dynamic_cast<MainWindow*>(Window());
		if (win)
			win->OpenCellHyperlink(c.v, c.h);
		return;
	}

	// Tasto destro: menu contestuale della cella invece del solito
	// aggiornamento di selezione sotto -- stesso principio di
	// ShowAutoFilterMenu/ShowValidationMenu sopra, ma qui serve anche
	// "buttons" (non letto altrove in questo punto del metodo).
	// ShowCellContextMenu decide da sola se spostare la selezione sulla
	// cella cliccata o lasciarla invariata (clic dentro un intervallo
	// gia' selezionato, come Excel/LibreOffice Calc).
	int32 buttons = 0;
	if (msg)
		msg->FindInt32("buttons", &buttons);
	if (buttons & B_SECONDARY_MOUSE_BUTTON)
	{
		ShowCellContextMenu(c, where);
		return;
	}
	if (fEditor && HandlePointModeMouse(c, false))
	{
		fMousePointDragging = true;
		SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
		return;
	}

	// Maiusc+click estende la selezione dall'ancora corrente (come
	// Excel/LibreOffice Calc); un click semplice la fa ripartire da
	// qui. Il trascinamento successivo (MouseMoved) estende sempre
	// dall'ancora impostata qui, indipendentemente da Maiusc.
	if (mods & B_SHIFT_KEY)
		ExtendSelection(c);
	else
		SetSelection(c);

	// SetMouseEventMask, non un ciclo di tracking bloccante: MouseMoved
	// continua a essere richiamato dal Interface Kit con le coordinate
	// aggiornate finche' il bottone resta premuto, anche se il mouse
	// esce dai confini della vista (utile scorrendo la selezione oltre
	// il bordo visibile).
	if (clicks < 2)
	{
		fDragging = true;
		fLastDragPoint = ConvertToScreen(where);
		delete fAutoScrollRunner;
		fAutoScrollRunner = new BMessageRunner(BMessenger(this), new BMessage('ascr'), 35000);
		SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
	}

	if (clicks >= 2)
		StartEditing(c);
}

void SheetView::MouseUp(BPoint where)
{
	fDragging = false;
	delete fAutoScrollRunner;
	fAutoScrollRunner = NULL;
	if (fReorderingCol > 0 && fDoc) {
		int srcA = fReorderingCol, srcB = std::max(srcA, fReorderColEnd), dstC = fReorderTargetCol;
		int cnt = srcB - srcA + 1;
		bool copyCol = (modifiers() & (B_CONTROL_KEY | B_COMMAND_KEY)) != 0;
		fReorderingCol = 0; fReorderColEnd = 0; fReorderTargetCol = 0;
		if (copyCol || dstC < srcA || dstC > srcB + 1) {
			range db(0,0,-1,-1); fDoc->GetBounds(db);
			int maxR = std::max(1, (int)db.bottom), maxC = std::min((int)kColCount, std::max((int)db.right, std::max(srcB, dstC)) + cnt);
			SaveUndoState(range(1, 1, maxC, maxR));
			struct SavedCol { float w; std::vector<bool> hf; std::vector<std::string> fm; std::vector<Value> vl; std::vector<CellStyle> st; };
			std::vector<SavedCol> buf(cnt);
			for (int k = 0; k < cnt; k++) {
				int scCol = srcA + k; buf[k].w = fColWidths[scCol - 1];
				buf[k].hf.resize(maxR); buf[k].fm.resize(maxR); buf[k].vl.resize(maxR); buf[k].st.resize(maxR);
				for (int r = 1; r <= maxR; r++) {
					cell sc(scCol, r); buf[k].hf[r-1] = (fDoc->GetCellFormula(sc) != NULL);
					if (buf[k].hf[r-1]) { char fb[4000]; fDoc->GetCellFormula(sc, fb, sizeof(fb), false); buf[k].fm[r-1] = std::string("=") + fb; }
					else fDoc->GetValue(sc, buf[k].vl[r-1]);
					fDoc->GetCellStyle(sc, buf[k].st[r-1]);
					if (!copyCol) fDoc->DisposeCell(sc);
				}
			}
			int insAt = dstC;
			if (copyCol) {
				for (int c = maxC; c >= dstC + cnt; c--) {
					fColWidths[c - 1] = fColWidths[c - 1 - cnt];
					for (int r = 1; r <= maxR; r++) { fDoc->DisposeCell(cell(c, r)); fDoc->CopyCell(fDoc, cell(c - cnt, r), cell(c, r)); }
				}
			} else if (dstC > srcB) {
				for (int c = srcA; c < dstC - cnt; c++) {
					fColWidths[c - 1] = fColWidths[c - 1 + cnt];
					for (int r = 1; r <= maxR; r++) { fDoc->CopyCell(fDoc, cell(c + cnt, r), cell(c, r)); fDoc->DisposeCell(cell(c + cnt, r)); }
				}
				insAt = dstC - cnt;
			} else {
				for (int c = srcB; c >= dstC + cnt; c--) {
					fColWidths[c - 1] = fColWidths[c - 1 - cnt];
					for (int r = 1; r <= maxR; r++) { fDoc->CopyCell(fDoc, cell(c - cnt, r), cell(c, r)); fDoc->DisposeCell(cell(c - cnt, r)); }
				}
			}
			for (int k = 0; k < cnt && insAt + k <= kColCount; k++) {
				int dcCol = insAt + k; fColWidths[dcCol - 1] = buf[k].w;
				for (int r = 1; r <= maxR; r++) {
					cell dc(dcCol, r); fDoc->DisposeCell(dc);
					if (buf[k].hf[r-1]) { try { TryToParseString(buf[k].fm[r-1].c_str(), dc, fDoc, true); } catch (...) {} }
					else if (buf[k].vl[r-1].fType != eNoData) fDoc->NewCell(dc, buf[k].vl[r-1], NULL);
					fDoc->SetCellStyle(dc, buf[k].st[r-1]);
				}
			}
			RebuildColumnOffsets(); UpdateCanvasSize(); RecalculateOwningWorkbook();
			SetSelection(cell(insAt, kRowCount)); ExtendSelection(cell(std::min((int)kColCount, insAt + cnt - 1), 1));
			NotifySelectionChanged(); NotifyDocumentChanged();
		}
		Invalidate(); if (fColHeaderView) fColHeaderView->Invalidate();
	}
	if (fReorderingRow > 0 && fDoc) {
		int srcA = fReorderingRow, srcB = std::max(srcA, fReorderRowEnd), dstR = fReorderTargetRow;
		int cnt = srcB - srcA + 1;
		bool copyRow = (modifiers() & (B_CONTROL_KEY | B_COMMAND_KEY)) != 0;
		fReorderingRow = 0; fReorderRowEnd = 0; fReorderTargetRow = 0;
		if (copyRow || dstR < srcA || dstR > srcB + 1) {
			range db(0,0,-1,-1); fDoc->GetBounds(db);
			int maxC = std::max(1, (int)db.right), maxR = std::min((int)kRowCount, std::max((int)db.bottom, std::max(srcB, dstR)) + cnt);
			SaveUndoState(range(1, 1, maxC, maxR));
			struct SavedRow { float h; std::vector<bool> hf; std::vector<std::string> fm; std::vector<Value> vl; std::vector<CellStyle> st; };
			std::vector<SavedRow> buf(cnt);
			for (int k = 0; k < cnt; k++) {
				int srRow = srcA + k; buf[k].h = fRowHeights[srRow - 1];
				buf[k].hf.resize(maxC); buf[k].fm.resize(maxC); buf[k].vl.resize(maxC); buf[k].st.resize(maxC);
				for (int c = 1; c <= maxC; c++) {
					cell sc(c, srRow); buf[k].hf[c-1] = (fDoc->GetCellFormula(sc) != NULL);
					if (buf[k].hf[c-1]) { char fb[4000]; fDoc->GetCellFormula(sc, fb, sizeof(fb), false); buf[k].fm[c-1] = std::string("=") + fb; }
					else fDoc->GetValue(sc, buf[k].vl[c-1]);
					fDoc->GetCellStyle(sc, buf[k].st[c-1]);
					if (!copyRow) fDoc->DisposeCell(sc);
				}
			}
			int insAt = dstR;
			if (copyRow) {
				for (int r = maxR; r >= dstR + cnt; r--) {
					fRowHeights[r - 1] = fRowHeights[r - 1 - cnt];
					for (int c = 1; c <= maxC; c++) { fDoc->DisposeCell(cell(c, r)); fDoc->CopyCell(fDoc, cell(c, r - cnt), cell(c, r)); }
				}
			} else if (dstR > srcB) {
				for (int r = srcA; r < dstR - cnt; r++) {
					fRowHeights[r - 1] = fRowHeights[r - 1 + cnt];
					for (int c = 1; c <= maxC; c++) { fDoc->CopyCell(fDoc, cell(c, r + cnt), cell(c, r)); fDoc->DisposeCell(cell(c, r + cnt)); }
				}
				insAt = dstR - cnt;
			} else {
				for (int r = srcB; r >= dstR + cnt; r--) {
					fRowHeights[r - 1] = fRowHeights[r - 1 - cnt];
					for (int c = 1; c <= maxC; c++) { fDoc->CopyCell(fDoc, cell(c, r - cnt), cell(c, r)); fDoc->DisposeCell(cell(c, r - cnt)); }
				}
			}
			for (int k = 0; k < cnt && insAt + k <= kRowCount; k++) {
				int drRow = insAt + k; fRowHeights[drRow - 1] = buf[k].h;
				for (int c = 1; c <= maxC; c++) {
					cell dc(c, drRow); fDoc->DisposeCell(dc);
					if (buf[k].hf[c-1]) { try { TryToParseString(buf[k].fm[c-1].c_str(), dc, fDoc, true); } catch (...) {} }
					else if (buf[k].vl[c-1].fType != eNoData) fDoc->NewCell(dc, buf[k].vl[c-1], NULL);
					fDoc->SetCellStyle(dc, buf[k].st[c-1]);
				}
			}
			RebuildRowOffsets(); UpdateCanvasSize(); RecalculateOwningWorkbook();
			SetSelection(cell(kColCount, insAt)); ExtendSelection(cell(1, std::min((int)kRowCount, insAt + cnt - 1)));
			NotifySelectionChanged(); NotifyDocumentChanged();
		}
		Invalidate(); if (fRowHeaderView) fRowHeaderView->Invalidate();
	}
	fDraggingColHeader = false;
	fDraggingRowHeader = false;
	fMousePointDragging = false;
	fResizingColumn = 0;
	fResizingRow = 0;
	// Spostare un grafico CAMBIA il documento (stesso principio delle
	// immagini sotto): il nuovo frame e' gia' scritto nell'elemento del
	// vettore (MouseMoved sopra lo fa direttamente), manca solo
	// segnalarlo e, se e' DAVVERO cambiato, renderlo annullabile.
	if (fDraggingChartIndex >= 0)
	{
		if (fCharts && fDraggingChartIndex < (int)fCharts->size())
		{
			const ChartObject& obj = (*fCharts)[fDraggingChartIndex];
			if (obj.frame != fDragChartStartFrame)
				SaveChartUndoState(fDraggingChartIndex, fDragChartStartFrame);
		}
		NotifyDocumentChanged();
	}
	fDraggingChartIndex = -1;
	// Stesso motivo del blocco sopra: ridimensionare un grafico cambia
	// right/bottom del frame nel documento, non solo una preferenza di
	// visualizzazione.
	if (fResizingChartIndex >= 0)
	{
		if (fCharts && fResizingChartIndex < (int)fCharts->size())
		{
			const ChartObject& obj = (*fCharts)[fResizingChartIndex];
			if (obj.frame != fResizeChartStartFrame)
				SaveChartUndoState(fResizingChartIndex, fResizeChartStartFrame);
		}
		NotifyDocumentChanged();
	}
	fResizingChartIndex = -1;
	// Stesso principio esatto dei due blocchi grafico sopra (Tier 4,
	// slicer).
	if (fDraggingSlicerIndex >= 0)
	{
		if (fSlicers && fDraggingSlicerIndex < (int)fSlicers->size())
		{
			const SlicerObject& obj = (*fSlicers)[fDraggingSlicerIndex];
			if (obj.frame != fDragSlicerStartFrame)
				SaveSlicerUndoState(fDraggingSlicerIndex, fDragSlicerStartFrame);
		}
		NotifyDocumentChanged();
	}
	fDraggingSlicerIndex = -1;
	if (fResizingSlicerIndex >= 0)
	{
		if (fSlicers && fResizingSlicerIndex < (int)fSlicers->size())
		{
			const SlicerObject& obj = (*fSlicers)[fResizingSlicerIndex];
			if (obj.frame != fResizeSlicerStartFrame)
				SaveSlicerUndoState(fResizingSlicerIndex, fResizeSlicerStartFrame);
		}
		NotifyDocumentChanged();
	}
	fResizingSlicerIndex = -1;
	// Un clic destro su un'immagine SENZA superare la soglia di
	// trascinamento (vedi MouseMoved) non ha mai chiamato DragMessage():
	// resta solo da azzerare l'armamento, l'immagine resta selezionata
	// com'e' gia' successo in MouseDown (SelectImage).
	fPendingExportImageIndex = -1;
	// A differenza del ridimensionamento colonna/riga sopra (una
	// preferenza di sola visualizzazione, mai salvata), spostare
	// un'immagine CAMBIA il documento -- lo scarto e' gia' scritto
	// nell'elemento del vettore (MouseMoved sotto lo fa direttamente,
	// niente da ricopiare qui), manca solo segnalarlo cosi' il titolo
	// mostra l'asterisco e "Salva" lo scrive davvero nel file.
	// SaveImageUndoState solo se la posizione e' DAVVERO cambiata: un
	// semplice clic sull'immagine (MouseDown poi MouseUp senza
	// trascinare) non deve riempire la pila di Annulla con un'istantanea
	// che non farebbe nulla di visibile se ripristinata.
	if (fDraggingImageIndex >= 0)
	{
		if (fImages && fDraggingImageIndex < (int)fImages->size())
		{
			const EmbeddedImage& img = (*fImages)[fDraggingImageIndex];
			if (img.offsetX != fDragImageStartOffsetX || img.offsetY != fDragImageStartOffsetY)
			{
				SaveImageUndoState(fDraggingImageIndex, fDragImageStartOffsetX,
					fDragImageStartOffsetY, img.width, img.height);
			}
		}
		NotifyDocumentChanged();
	}
	fDraggingImageIndex = -1;
	// Stesso motivo del blocco sopra: ridimensionare un'immagine cambia
	// width/height nel documento, non solo una preferenza di
	// visualizzazione.
	if (fResizingImageIndex >= 0)
	{
		if (fImages && fResizingImageIndex < (int)fImages->size())
		{
			const EmbeddedImage& img = (*fImages)[fResizingImageIndex];
			if (img.width != fResizeImageStartWidth || img.height != fResizeImageStartHeight)
			{
				SaveImageUndoState(fResizingImageIndex, img.offsetX, img.offsetY,
					fResizeImageStartWidth, fResizeImageStartHeight);
			}
		}
		NotifyDocumentChanged();
	}
	fResizingImageIndex = -1;

	// Riempimento automatico (Fase 29): se il trascinamento e' uscito
	// davvero dalla selezione di partenza, applica GenerateAutoFillSequence
	// colonna per colonna (riempimento verticale) o riga per riga
	// (orizzontale) -- stessa iterazione indipendente per colonna/riga
	// gia' usata da FillDown/FillRight sopra, solo con valori generati
	// invece di duplicati. fAutoFillPreviewRange cresce SEMPRE su un solo
	// asse rispetto a fAutoFillSourceRange (vedi MouseMoved), quindi i due
	// casi sotto sono mutuamente esclusivi.
	if (fAutoFilling)
	{
		range src = fAutoFillSourceRange;
		range preview = fAutoFillPreviewRange;
		if (fDoc && (preview.bottom > src.bottom || preview.right > src.right))
		{
			// Protezione foglio (Fase 32): solo le celle NUOVE (oltre
			// src, mai la selezione di partenza) contano -- stesso
			// principio di FillDown/FillRight sopra.
			range destOnly = (preview.bottom > src.bottom)
				? range(src.left, src.bottom + 1, src.right, preview.bottom)
				: range(src.right + 1, src.top, preview.right, src.bottom);
			if (!GuardProtectedEdit(destOnly))
			{
				Invalidate();
				fAutoFilling = false;
				BView::MouseUp(where);
				return;
			}

			SaveUndoState(preview);

			if (preview.bottom > src.bottom && preview.right > src.right)
			{
				int srcH = src.bottom - src.top + 1, srcW = src.right - src.left + 1;
				for (int row = src.top; row <= preview.bottom; row++)
					for (int col = src.left; col <= preview.right; col++) {
						if (row <= src.bottom && col <= src.right) continue;
						fDoc->CopyCell(fDoc, cell(src.left + ((col - src.left) % srcW), src.top + ((row - src.top) % srcH)), cell(col, row));
					}
			}
			else if (preview.bottom > src.bottom)
			{
				int count = preview.bottom - src.bottom, srcLen = src.bottom - src.top + 1;
				for (int col = src.left; col <= src.right; col++)
				{
					bool hasFormula = false;
					for (int r = src.top; r <= src.bottom; r++)
						if (fDoc->GetCellFormula(cell(col, r)) != NULL) hasFormula = true;
					if (hasFormula) {
						for (int i = 0; i < count; i++)
							fDoc->CopyCell(fDoc, cell(col, src.top + (i % srcLen)), cell(col, src.bottom + 1 + i));
						continue;
					}
					std::vector<Value> sourceValues;
					for (int row = src.top; row <= src.bottom; row++) {
						Value v; fDoc->GetValue(cell(col, row), v); sourceValues.push_back(v);
					}
					std::vector<Value> next = GenerateAutoFillSequence(sourceValues, count);
					for (int i = 0; i < (int)next.size(); i++)
						fDoc->NewCell(cell(col, src.bottom + 1 + i), next[i], NULL);
				}
			}
			else
			{
				int count = preview.right - src.right, srcLen = src.right - src.left + 1;
				for (int row = src.top; row <= src.bottom; row++)
				{
					bool hasFormula = false;
					for (int c = src.left; c <= src.right; c++)
						if (fDoc->GetCellFormula(cell(c, row)) != NULL) hasFormula = true;
					if (hasFormula) {
						for (int i = 0; i < count; i++)
							fDoc->CopyCell(fDoc, cell(src.left + (i % srcLen), row), cell(src.right + 1 + i, row));
						continue;
					}
					std::vector<Value> sourceValues;
					for (int col = src.left; col <= src.right; col++) {
						Value v; fDoc->GetValue(cell(col, row), v); sourceValues.push_back(v);
					}
					std::vector<Value> next = GenerateAutoFillSequence(sourceValues, count);
					for (int i = 0; i < (int)next.size(); i++)
						fDoc->NewCell(cell(src.right + 1 + i, row), next[i], NULL);
				}
			}

			RecalculateOwningWorkbook(preview);
			SetSelection(preview.TopLeft());
			ExtendSelection(preview.BotRight());
			Invalidate(CellRect(preview.TopLeft()) | CellRect(preview.BotRight()));
			NotifySelectionChanged();
			NotifyDocumentChanged();
		}
		else
			Invalidate();
	}
	fAutoFilling = false;

	// Selettore di intervallo (vedi StartRangePicker): un colpo solo, un
	// clic o un trascinamento producono entrambi un MouseUp, quindi
	// funzionano entrambi qui senza distinzione. Si disarma SEMPRE dopo
	// aver inviato, anche se il messaggero non e' piu' valido (finestra
	// gia' chiusa) -- non deve restare armato all'infinito.
	if (fFormatPainterActive)
	{
		fFormatPainterActive = false;
		BCursor cur(B_CURSOR_ID_SYSTEM_DEFAULT);
		SetViewCursor(&cur);
		range dst = SelectionRange();
		if (fDoc && GuardProtectedEdit(dst)) {
			SaveUndoState(dst);
			for (int r = dst.top; r <= dst.bottom; r++)
				for (int c = dst.left; c <= dst.right; c++)
					fDoc->SetCellStyle(cell(c, r), fFormatPainterStyle);
			RecalculateWrappedRowHeights();
			Invalidate(CellRect(dst.TopLeft()) | CellRect(dst.BotRight()));
			NotifyDocumentChanged();
		}
	}

	if (fRangePickerActive)
	{
		fRangePickerActive = false;
		char rangeText[64];
		FormatRangeRef(SelectionRange(), rangeText, sizeof(rangeText));
		BMessage msg(fRangePickerMessage);
		msg.AddString("range", rangeText);
		fRangePickerMessenger.SendMessage(&msg);
	}

	BView::MouseUp(where);
	if (fPointMode && fEditor && fEditor->TextView()) {
		fEditor->MakeFocus(true);
		fEditor->TextView()->Select(fPointRefEnd, fPointRefEnd);
	}
}

void SheetView::MouseMoved(BPoint where, uint32 code, const BMessage* dragMessage)
{
	if (fReorderingCol > 0) {
		float x = where.x - (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth);
		int tc = ColumnAtX(x);
		if (x > (fColOffsets[tc - 1] + fColOffsets[tc]) * 0.5f) tc = std::min((int)kColCount, tc + 1);
		if (tc != fReorderTargetCol) { fReorderTargetCol = tc; Invalidate(); if (fColHeaderView) fColHeaderView->Invalidate(); }
		return;
	}
	if (fReorderingRow > 0) {
		float y = where.y - (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight);
		int tr = RowAtY(y);
		if (y > (fRowOffsets[tr - 1] + fRowOffsets[tr]) * 0.5f) tr = std::min((int)kRowCount, tr + 1);
		if (tr != fReorderTargetRow) { fReorderTargetRow = tr; Invalidate(); if (fRowHeaderView) fRowHeaderView->Invalidate(); }
		return;
	}
	if (fDraggingColHeader) {
		ExtendSelection(cell(ColumnAtX(where.x - (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth)), 1));
		return;
	}
	if (fDraggingRowHeader) {
		ExtendSelection(cell(1, RowAtY(where.y - (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight))));
		return;
	}
	if (fMousePointDragging && fEditor)
	{
		HandlePointModeMouse(CellAt(where), true);
		return;
	}
	// Trascinamento con il tasto destro per esportare un'immagine
	// (armato da MouseDown, vedi il commento li'): il vero
	// drag-and-drop di sistema parte solo qui, e solo la PRIMA volta
	// che il mouse si allontana dal punto di partenza oltre una
	// piccola soglia -- un clic destro senza spostamento reale non
	// deve mai chiamare DragMessage(), altrimenti un semplice clic
	// destro (futuro menu contestuale) diventerebbe indistinguibile da
	// un trascinamento nullo.
	if (fPendingExportImageIndex >= 0)
	{
		// 4px iniziali si sono rivelati troppo sensibili in prova reale
		// (segnalato dall'utente: "click destro non seleziona
		// l'immagine" -- in realta' la selezionava, ma il minimo tremore
		// della mano durante il clic bastava a superare la soglia e
		// avviare subito un vero trascinamento di sistema, che poi
		// ricadeva sulla STESSA finestra invece che su Tracker/un'altra
		// applicazione, vedi il ramo B_SIMPLE_DATA in MessageReceived
		// sotto). 10px e' piu' vicino alla soglia di trascinamento tipica
		// di un desktop reale.
		const float kExportDragThreshold = 10.0f;
		float dx = where.x - fExportDragStart.x;
		float dy = where.y - fExportDragStart.y;
		if (dx * dx + dy * dy >= kExportDragThreshold * kExportDragThreshold)
		{
			int index = fPendingExportImageIndex;
			fPendingExportImageIndex = -1;
			StartImageExportDrag(index);
		}
		return;
	}

	// Riempimento automatico in corso (armato da MouseDown tramite
	// FillHandleRect): la direzione (orizzontale/verticale) si decide
	// dinamicamente confrontando lo spostamento orizzontale/verticale
	// dall'inizio del trascinamento -- una selezione larga e bassa si
	// trascina naturalmente a destra, una stretta e alta in basso, ma
	// nulla vieta all'utente di cambiare direzione a meta' strada.
	// CellAt(where) (non RowAtY/ColumnAtX grezzi) tiene gia' conto delle
	// bande congelate/dello scroll, stesso motivo per cui lo usa
	// MouseDown per la selezione normale. fAutoFillPreviewRange e'
	// SEMPRE ricalcolato da fAutoFillSourceRange (non accumulato), cosi'
	// un rientro verso l'origine lo restringe di nuovo fino al minimo
	// (la sola selezione di partenza), mai oltre.
	if (fAutoFilling)
	{
		range preview = fAutoFillSourceRange;
		cell c = CellAt(where);
		float dx = where.x - fAutoFillDragStart.x;
		float dy = where.y - fAutoFillDragStart.y;
		if (c.h > fAutoFillSourceRange.right && c.v > fAutoFillSourceRange.bottom) {
			preview.right = c.h; preview.bottom = c.v;
		} else if (std::fabs(dx) >= std::fabs(dy))
			preview.right = std::max(fAutoFillSourceRange.right, c.h);
		else
			preview.bottom = std::max(fAutoFillSourceRange.bottom, c.v);
		fAutoFillPreviewRange = preview;
		ScrollToShowRect(PinnedCellRect(cell(preview.right, preview.bottom)));
		Invalidate();
		return;
	}

	// Ridimensionamento di un grafico incorporato in corso (armato da
	// MouseDown tramite ChartResizeHandle): stesso principio esatto del
	// ridimensionamento immagine sotto, ma cambia right/bottom del
	// frame invece di width/height separati (ChartObject::frame e'
	// gia' assoluto) -- l'angolo in alto a sinistra resta fermo, solo
	// quello in basso a destra segue il mouse.
	if (fResizingChartIndex >= 0 && fCharts
		&& fResizingChartIndex < (int)fCharts->size())
	{
		const float kMinChartSize = 40;
		ChartObject& obj = (*fCharts)[fResizingChartIndex];
		float newRight = fResizeChartStartFrame.right + (where.x - fResizeChartStart.x);
		float newBottom = fResizeChartStartFrame.bottom + (where.y - fResizeChartStart.y);
		obj.frame.right = std::max(fResizeChartStartFrame.left + kMinChartSize, newRight);
		obj.frame.bottom = std::max(fResizeChartStartFrame.top + kMinChartSize, newBottom);
		ScrollToShowRect(obj.frame);
		Invalidate();
		return;
	}

	// Trascinamento di un grafico incorporato in corso (armato da
	// MouseDown): la nuova posizione e' quella di partenza (l'intero
	// BRect catturato) piu' lo spostamento del mouse dall'inizio del
	// trascinamento -- stesso principio dello spostamento immagine
	// sotto, ma su OffsetBy dell'intero frame invece che su due offset
	// separati (ChartObject::frame e' gia' assoluto).
	if (fDraggingChartIndex >= 0 && fCharts
		&& fDraggingChartIndex < (int)fCharts->size())
	{
		ChartObject& obj = (*fCharts)[fDraggingChartIndex];
		obj.frame = fDragChartStartFrame;
		obj.frame.OffsetBy(where.x - fDragChartStart.x, where.y - fDragChartStart.y);
		ScrollToShowRect(obj.frame);
		Invalidate();
		return;
	}

	// Ridimensionamento di uno slicer in corso (Tier 4): stesso principio
	// esatto del ridimensionamento grafico sopra.
	if (fResizingSlicerIndex >= 0 && fSlicers
		&& fResizingSlicerIndex < (int)fSlicers->size())
	{
		const float kMinSlicerSize = 60;
		SlicerObject& obj = (*fSlicers)[fResizingSlicerIndex];
		float newRight = fResizeSlicerStartFrame.right + (where.x - fResizeSlicerStart.x);
		float newBottom = fResizeSlicerStartFrame.bottom + (where.y - fResizeSlicerStart.y);
		obj.frame.right = std::max(fResizeSlicerStartFrame.left + kMinSlicerSize, newRight);
		obj.frame.bottom = std::max(fResizeSlicerStartFrame.top + kMinSlicerSize, newBottom);
		ScrollToShowRect(obj.frame);
		Invalidate();
		return;
	}

	// Trascinamento di uno slicer in corso (Tier 4): stesso principio
	// esatto del trascinamento grafico sopra.
	if (fDraggingSlicerIndex >= 0 && fSlicers
		&& fDraggingSlicerIndex < (int)fSlicers->size())
	{
		SlicerObject& obj = (*fSlicers)[fDraggingSlicerIndex];
		obj.frame = fDragSlicerStartFrame;
		obj.frame.OffsetBy(where.x - fDragSlicerStart.x, where.y - fDragSlicerStart.y);
		ScrollToShowRect(obj.frame);
		Invalidate();
		return;
	}

	// Trascinamento di un'immagine incorporata in corso (armato da
	// MouseDown): la nuova posizione e' quella di partenza piu' lo
	// spostamento del mouse dall'inizio del trascinamento, stesso
	// principio del ridimensionamento colonna/riga sotto. Scrive
	// direttamente sull'elemento del vettore di MainWindow (vedi il
	// commento su SetImages in SheetView.h), quindi il nuovo scarto e'
	// gia' "nel modello" a ogni fotogramma, non solo al rilascio del
	// mouse.
	if (fDraggingImageIndex >= 0 && fImages
		&& fDraggingImageIndex < (int)fImages->size())
	{
		EmbeddedImage& img = (*fImages)[fDraggingImageIndex];
		img.offsetX = fDragImageStartOffsetX + (where.x - fDragImageStart.x);
		img.offsetY = fDragImageStartOffsetY + (where.y - fDragImageStart.y);
		// Trascinandola oltre il bordo dell'area visibile il foglio
		// scorre per seguirla (richiesta esplicita dell'utente),
		// stesso principio di ScrollToShowSelection ma su un rettangolo
		// qualunque invece che sulla cella attiva -- senza questo,
		// l'immagine trascinata fuori dall'area visibile spariva dallo
		// schermo con nessun modo di vedere dove si stesse andando a
		// posare.
		ScrollToShowRect(ImageFrame(img));
		Invalidate();
		return;
	}

	// Ridimensionamento di un'immagine incorporata in corso (armato da
	// MouseDown tramite ImageResizeHandle): stesso principio esatto dello
	// spostamento appena sopra, ma su width/height invece di offsetX/
	// offsetY -- mai sotto un minimo (altrimenti l'immagine sparirebbe
	// insieme alla maniglia per ringrandirla, stesso motivo del minimo
	// colonna/riga sotto).
	if (fResizingImageIndex >= 0 && fImages
		&& fResizingImageIndex < (int)fImages->size())
	{
		const float kMinImageSize = 10;
		EmbeddedImage& img = (*fImages)[fResizingImageIndex];
		float newWidth = fResizeImageStartWidth + (where.x - fResizeImageStart.x);
		float newHeight = fResizeImageStartHeight + (where.y - fResizeImageStart.y);
		img.width = std::max(kMinImageSize, newWidth);
		img.height = std::max(kMinImageSize, newHeight);
		// Stesso motivo dello spostamento sopra: la maniglia trascinata
		// oltre il bordo visibile deve restare raggiungibile.
		ScrollToShowRect(ImageFrame(img));
		Invalidate();
		return;
	}

	// Trascinamento di ridimensionamento in corso (armato da
	// MouseDown): la nuova larghezza/altezza e' quella di partenza piu'
	// lo spostamento del mouse dall'inizio del trascinamento, mai sotto
	// il minimo (altrimenti la colonna/riga sparirebbe insieme alla
	// maniglia per riallargarla). Non e' annullabile ne' marcata come
	// "documento modificato": e' una preferenza di sola visualizzazione
	// per questa sessione, non salvata nel file (vedi il commento sui
	// campi fColWidths/fRowHeights in SheetView.h).
	if (fResizingColumn > 0)
	{
		float newWidth = fResizeStartSize + (where.x - fResizeDragStart);
		if (newWidth < kMinColWidth)
			newWidth = kMinColWidth;
		fColWidths[fResizingColumn - 1] = newWidth;
		RebuildColumnOffsets();
		UpdateCanvasSize();
		Invalidate();
		return;
	}
	if (fResizingRow > 0)
	{
		float newHeight = fResizeStartSize + (where.y - fResizeDragStart);
		if (newHeight < kMinRowHeight)
			newHeight = kMinRowHeight;
		fRowHeights[fResizingRow - 1] = newHeight;
		RebuildRowOffsets();
		UpdateCanvasSize();
		Invalidate();
		return;
	}

	// Cursore a doppia freccia passando sopra un confine ridimensionabile
	// (anche senza trascinare): indizio visivo in piu' oltre ai puntini
	// disegnati in Draw(), segnalato dall'utente dopo aver provato il
	// ridimensionamento senza nessun riferimento visivo. B_EXITED_VIEW
	// riporta subito al cursore normale, altrimenti resterebbe
	// "incollato" a doppia freccia una volta che il mouse esce dalla
	// vista. fHoverCursor evita di richiamare SetViewCursor a ogni
	// singolo MouseMoved quando non e' cambiato nulla.
	int hoverCursor = 0;
	if (code != B_EXITED_VIEW)
	{
		BRect bounds = Bounds();
		if (where.y >= bounds.top && where.y < bounds.top + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight)
			&& where.x >= bounds.left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth)
			&& ColumnBoundaryAt(where.x - (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth)) > 0)
			hoverCursor = 1;
		else if (where.x >= bounds.left && where.x < bounds.left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth)
			&& where.y >= bounds.top + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight)
			&& RowBoundaryAt(where.y - (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight)) > 0)
			hoverCursor = 2;
		else if (SelectionBorderContains(where))
			hoverCursor = 3;
		else if (fImages)
		{
			// Immagine incorporata: stesso indizio visivo del
			// ridimensionamento sopra, per lo stesso motivo (segnalato
			// dall'utente per il ridimensionamento, vale identico qui --
			// senza, trascinare un'immagine non sarebbe scopribile
			// guardando lo schermo).
			for (size_t i = 0; i < fImages->size() && hoverCursor == 0; i++)
			{
				if (ImageResizeHandle((*fImages)[i]).Contains(where))
					hoverCursor = 4;
				else if (ImageFrame((*fImages)[i]).Contains(where))
					hoverCursor = 3;
			}
		}
	}

	if (hoverCursor != fHoverCursor)
	{
		fHoverCursor = hoverCursor;
		if (hoverCursor == 1)
		{
			BCursor cursor(B_CURSOR_ID_RESIZE_EAST_WEST);
			SetViewCursor(&cursor);
		}
		else if (hoverCursor == 2)
		{
			BCursor cursor(B_CURSOR_ID_RESIZE_NORTH_SOUTH);
			SetViewCursor(&cursor);
		}
		else if (hoverCursor == 3)
		{
			BCursor cursor(B_CURSOR_ID_MOVE);
			SetViewCursor(&cursor);
		}
		else if (hoverCursor == 4)
		{
			BCursor cursor(B_CURSOR_ID_RESIZE_NORTH_WEST_SOUTH_EAST);
			SetViewCursor(&cursor);
		}
		else if (hoverCursor == 5)
		{
			BCursor cursor(B_CURSOR_ID_FOLLOW_LINK);
			SetViewCursor(&cursor);
		}
		else
		{
			BCursor cursor(B_CURSOR_ID_SYSTEM_DEFAULT);
			SetViewCursor(&cursor);
		}
	}

	// Tooltip leggero del commento (solo testo, come Excel/Calc): passando
	// sopra una cella con commento si mostra il testo senza aprire la
	// finestra. Solo a bottone rilasciato: durante un trascinamento o
	// sopra le intestazioni il tooltip resta spento per non coprire la
	// selezione. SetToolTip solo al cambio cella (fHoverTipCell): a ogni
	// MouseMoved riazzerebbe il timer di comparsa e non si vedrebbe mai.
	if (code == B_EXITED_VIEW)
	{
		if (fHoverTipCell.h != 0) {
			SetToolTip((const char*)NULL);
			fHoverTipCell = cell(0, 0);
		}
	}
	else if (!fDragging)
	{
		BRect bounds = Bounds();
		bool overHeaders = where.x < bounds.left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth)
			|| where.y < bounds.top + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight);
		cell hover(0, 0);
		if (!overHeaders && fDoc) {
			hover = CellAt(where);
			if (fDoc->HasHyperlink(hover) && hoverCursor == 0) {
				fHoverCursor = 5; BCursor lc(B_CURSOR_ID_FOLLOW_LINK); SetViewCursor(&lc);
			}
			// Cella unita: il commento vive sull'angolo in alto a sinistra
			// (stesso principio di MouseDown/Draw), ma l'hover deve scattare
			// ovunque dentro l'intervallo unito.
			range merged;
			if (fDoc->GetMergedRange(hover, &merged))
				hover = cell(merged.left, merged.top);
		}
		if (hover.h != fHoverTipCell.h || hover.v != fHoverTipCell.v) {
			fHoverTipCell = hover;
			if (hover.h == 0 || !fDoc || !fDoc->HasComment(hover))
				SetToolTip((const char*)NULL);
			else
				SetToolTip(WrapCommentTip(fDoc->GetComment(hover)).c_str());
		}
	}
	else if (fHoverTipCell.h != 0)
	{
		SetToolTip((const char*)NULL);
		fHoverTipCell = cell(0, 0);
	}

	if (!fDragging)
	{
		BView::MouseMoved(where, code, dragMessage);
		return;
	}

	// A differenza di MouseDown, qui non si scarta un punto sopra le
	// intestazioni: trascinare fin li' deve comunque estendere la
	// selezione fino al bordo del foglio (colonna/riga 1), non
	// interrompere il trascinamento.
	fLastDragPoint = ConvertToScreen(where);
	ExtendSelection(CellAt(where));
}

void SheetView::KeyDown(const char* bytes, int32 numBytes)
{
	if (fEditor && numBytes == 1) {
		if (bytes[0] == B_RETURN) { CommitEditing(false); return; }
		if (bytes[0] == B_ESCAPE) { CommitEditing(true); return; }
	}
	if (numBytes != 1)
	{
		BView::KeyDown(bytes, numBytes);
		return;
	}

	// Ctrl/Shift non sono nel byte stesso (bytes[0] resta lo stesso
	// tasto, es. B_HOME, indipendentemente dai modificatori): vanno
	// letti dal messaggio B_KEY_DOWN corrente, stesso meccanismo gia'
	// usato in MouseDown per "clicks".
	int32 mods = 0;
	BMessage* msg = Window() ? Window()->CurrentMessage() : NULL;
	if (msg)
		msg->FindInt32("modifiers", &mods);

	if (!HandleKey(bytes[0], (mods & B_CONTROL_KEY) != 0, (mods & B_SHIFT_KEY) != 0))
		BView::KeyDown(bytes, numBytes);
}

bool SheetView::HandleKey(char key, bool ctrl, bool shift)
{
	cell c = fSelection;
	switch (key)
	{
		case B_UP_ARROW:
			c.v--;
			if (shift) ExtendSelection(c); else SetSelection(c);
			return true;
		case B_DOWN_ARROW:
			c.v++;
			if (shift) ExtendSelection(c); else SetSelection(c);
			return true;
		case B_RETURN:
			// Come Excel/LibreOffice Calc: Invio da soli (fuori
			// dall'editing in-cella, gia' gestito a parte da
			// CommitEditing) sposta comunque la selezione in basso;
			// Maiusc+Invio la sposta in alto.
			if (shift)
				c.v--;
			else
				c.v++;
			SetSelection(c);
			return true;
		case B_LEFT_ARROW:
			c.h--;
			if (shift) ExtendSelection(c); else SetSelection(c);
			return true;
		case B_RIGHT_ARROW:
			c.h++;
			if (shift) ExtendSelection(c); else SetSelection(c);
			return true;
		case B_TAB:
			// Maiusc+Tab sposta a sinistra invece che a destra, come
			// in Excel/LibreOffice Calc.
			if (shift)
				c.h--;
			else
				c.h++;
			SetSelection(c);
			return true;
		case 0x1a: // Ctrl+Z
		case 'z':
		case 'Z':
			if (ctrl) { if (shift) Redo(); else Undo(); return true; }
			return false;
		case 0x19: // Ctrl+Y
		case 'y':
		case 'Y':
			if (ctrl) { Redo(); return true; }
			return false;
		case ';':
		case ':':
			if (ctrl && Window()) {
				Window()->PostMessage((shift || key == ':') ? 'inst' : 'insd');
				return true;
			}
			return false;
		case B_HOME:
			c.Set(1, 1);
			SetSelection(c);
			return true;
		case B_END:
			// Come Excel: Ctrl+Fine va all'ultima cella con contenuto
			// (angolo in basso a destra dei dati). Senza Ctrl non ha
			// un comportamento utile in questa griglia (in Excel
			// dipende dalla modalita' "scroll lock", non applicabile
			// qui) -- nessuna azione, ma il tasto e' comunque
			// "gestito" (non passa a BView::KeyDown).
			if (ctrl && fDoc)
			{
				range bounds;
				fDoc->GetBounds(bounds);
				if (bounds.right >= 1 && bounds.bottom >= 1)
				{
					c.Set(bounds.right, bounds.bottom);
					SetSelection(c);
				}
			}
			return true;
		case B_PAGE_UP:
		case B_PAGE_DOWN:
		{
			// Una "pagina" e' alta quanto l'area visibile della
			// BScrollView (stessa fonte di verita' di
			// ScrollToShowSelection/FixupScrollBars), non un numero
			// fisso di righe: coerente con quante righe scompaiono
			// davvero scorrendo di una schermata.
			BRect viewport = Parent() ? Parent()->Bounds() : Bounds();
			int pageRows = (int)(viewport.Height() / kRowHeight);
			if (pageRows < 1)
				pageRows = 1;
			c.v += (key == B_PAGE_DOWN) ? pageRows : -pageRows;
			SetSelection(c);
			return true;
		}
		case B_BACKSPACE:
		case B_DELETE:
			// Un'immagine o un grafico incorporato selezionato (clic
			// sopra, vedi fSelectedImageIndex/fSelectedChartIndex) ha
			// la precedenza sulla cancellazione di celle -- come in
			// Excel/LibreOffice Calc, Canc su un oggetto selezionato lo
			// rimuove invece di toccare il contenuto della cella sotto.
			// I due indici non sono mai entrambi >= 0 insieme (vedi
			// SelectImage/SelectChart, che si deselezionano a vicenda),
			// l'ordine qui non e' quindi significativo.
			if (fSelectedImageIndex >= 0)
				DeleteSelectedImage();
			else if (fSelectedChartIndex >= 0)
				DeleteSelectedChart();
			else if (fSelectedSlicerIndex >= 0)
				DeleteSelectedSlicer();
			else
				ClearSelection();
			return true;
		default:
			// Niente scorciatoia da tastiera per "seleziona tutto" qui:
			// su Haiku B_HOME vale 0x01, lo stesso byte che Ctrl+A
			// genera (vedi InterfaceDefs.h: "B_HOME = 0x01, // Ctrl +
			// A") -- i due sono indistinguibili leggendo solo
			// bytes[0]/"key" del messaggio B_KEY_DOWN, quindi un tasto
			// Ctrl+A qui finirebbe per attivare invece Ctrl+Inizio (o
			// viceversa). SelectAll() resta comunque disponibile
			// pubblicamente, esposta dal menu Modifica > "Seleziona
			// tutto" in MainWindow, che non ha questa ambiguita'.
			// Digitare direttamente su una cella selezionata sostituisce
			// il contenuto (come Excel/LibreOffice Calc): si apre
			// l'editor in-cella gia' con il carattere digitato.
			if (!ctrl && (unsigned char)key >= 0x20 && (unsigned char)key < 0x7f)
			{
				char initial[2] = { key, 0 };
				StartEditing(fSelection, initial);
				return true;
			}
			return false;
	}
}

void SheetView::MessageReceived(BMessage* message)
{
	switch (message->what)
	{
		case kMsgAutoFilterApply:
		{
			int32 col = -1;
			if (message->FindInt32("col", &col) == B_OK) {
				std::vector<BString>& hv = fFilterHiddenValues[col];
				hv.clear();
				BString s;
				for (int32 i = 0; message->FindString("hiddenVal", i, &s) == B_OK; i++)
					hv.push_back(s);
				RecomputeAutoFilterVisibility();
			}
			break;
		}
		case kMsgAutoFilterClearAll:
			ClearColumnFilters();
			break;
		case kMsgAutoFilterSort:
		{
			int32 col = -1; bool asc = true;
			if (message->FindInt32("col", &col) == B_OK && fHasAutoFilter && fDoc) {
				message->FindBool("asc", &asc);
				int bottom = AutoFilterDataBottom();
				if (bottom > fAutoFilterRange.top + 1) {
					// Sortowanie calego zakresu tabeli wedlug wybranej kolumny "col"
					SaveUndoState(range(fAutoFilterRange.left, fAutoFilterRange.top + 1, fAutoFilterRange.right, bottom));
					int nRows = bottom - fAutoFilterRange.top;
					struct AfRow { std::vector<std::string> cells; bool isNum; double num; std::string key; int idx; };
					std::vector<AfRow> rows(nRows);
					for (int r = 0; r < nRows; r++) {
						int row = fAutoFilterRange.top + 1 + r; rows[r].idx = r;
						for (int c = fAutoFilterRange.left; c <= fAutoFilterRange.right; c++) {
							char fb[4096]; fDoc->GetCellFormula(cell(c, row), fb, sizeof(fb), false); rows[r].cells.push_back(fb);
						}
						Value kv; fDoc->GetValue(cell(col, row), kv);
						rows[r].isNum = (kv.fType == eNumData && !kv.IsNan());
						rows[r].num = rows[r].isNum ? (double)kv : 0.0;
						char kb[1024]; fDoc->GetCellResult(cell(col, row), kb, sizeof(kb), true); rows[r].key = kb;
					}
					std::stable_sort(rows.begin(), rows.end(), [asc](const AfRow& a, const AfRow& b) {
						int cmp = (a.isNum && b.isNum) ? ((a.num < b.num) ? -1 : (a.num > b.num ? 1 : 0))
							: (a.isNum != b.isNum ? (a.isNum ? -1 : 1) : LocaleCompareUtf8(a.key.c_str(), b.key.c_str()));
						if (cmp == 0) return a.idx < b.idx;
						return asc ? (cmp < 0) : (cmp > 0);
					});
					for (int r = 0; r < nRows; r++) {
						int row = fAutoFilterRange.top + 1 + r;
						for (int c = fAutoFilterRange.left; c <= fAutoFilterRange.right; c++) {
							cell cc(c, row); const std::string& tx = rows[r].cells[c - fAutoFilterRange.left];
							if (tx.empty()) fDoc->DisposeCell(cc); else { try { TryToParseString(tx.c_str(), cc, fDoc, true); } catch (...) {} }
						}
					}
					RecalculateOwningWorkbook(range(fAutoFilterRange.left, fAutoFilterRange.top + 1, fAutoFilterRange.right, bottom));
					RecomputeAutoFilterVisibility(); Invalidate(); NotifyDocumentChanged();
				}
			}
			break;
		}
		case kMsgCellEditCommit:
			CommitEditing(false);
			break;
		case kMsgCellEditCancel:
			CommitEditing(true);
			break;
		case kMsgCellEditCommitTabRight:
			CommitEditing(false, 1, 0);
			break;
		case kMsgCellEditCommitTabLeft:
			CommitEditing(false, -1, 0);
			break;
		case kMsgCellEditTextChanged:
			UpdateAutocomplete();
			if (fEditor) HighlightMatchingParens(fEditor->TextView());
	if (fEditor && fEditor->TextView()) {
		BRect cr = CellRect(fEditingCell);
		const char* et = fEditor->Text();
		float minW = (et && et[0] == '=') ? 180.0f : cr.Width();
		float needW = std::max({cr.Width(), minW, be_plain_font->StringWidth(et ? et : "") + 24.0f});
		float maxW = Bounds().right - cr.left - 4.0f;
		if (needW > maxW) needW = maxW;
		fEditor->ResizeTo(needW, cr.Height());
	}
			if (MainWindow* mw = dynamic_cast<MainWindow*>(Window()))
				mw->SyncFormulaBarFromEditor(fEditor ? fEditor->Text() : "");
			break;
		case kMsgAutocompleteAccept:
			AcceptAutocompleteSelection();
			break;
		case 'ascr':
		{
			if (!fDragging || !Parent()) break;
			BPoint local = ConvertFromScreen(fLastDragPoint);
			BRect vp = Parent()->Bounds();
			BPoint bTop = Bounds().LeftTop();
			float rx = local.x - bTop.x, ry = local.y - bTop.y;
			float dx = 0, dy = 0;
			if (rx < (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth)) dx = std::max(-40.0f, (rx - (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth)) * 0.4f);
			else if (rx > vp.Width()) dx = std::min(40.0f, (rx - vp.Width()) * 0.4f);
			if (ry < (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight)) dy = std::max(-30.0f, (ry - (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight)) * 0.4f);
			else if (ry > vp.Height()) dy = std::min(30.0f, (ry - vp.Height()) * 0.4f);
			if (dx != 0 || dy != 0) {
				ScrollBy(dx, dy);
				ExtendSelection(CellAt(ConvertFromScreen(fLastDragPoint)));
			}
			break;
		}
		case B_COPY_TARGET:
		{
			// Risposta di Tracker/di un'altra applicazione al
			// trascinamento d'esportazione avviato da
			// StartImageExportDrag: negoziano cosi' un file invece di
			// ricevere subito i byte PNG nel messaggio di drag
			// (vedi il commento su fExportingImageIndex in
			// SheetView.h). "directory"/"name" sono la cartella e il
			// nome scelti dal destinatario (Tracker propone
			// "be:clip_name" ma l'utente puo' averlo cambiato prima di
			// rilasciare, o il destinatario puo' sceglierne uno
			// diverso in caso di conflitto).
			entry_ref dirRef;
			BString name;
			if (message->FindRef("directory", &dirRef) == B_OK
				&& message->FindString("name", &name) == B_OK
				&& fImages && fExportingImageIndex >= 0
				&& fExportingImageIndex < (int)fImages->size())
			{
				const EmbeddedImage& img = (*fImages)[fExportingImageIndex];
				BDirectory dir(&dirRef);
				BFile file(&dir, name.String(), B_CREATE_FILE | B_ERASE_FILE | B_WRITE_ONLY);
				if (file.InitCheck() == B_OK && !img.pngData.empty())
				{
					file.Write(img.pngData.data(), img.pngData.size());
					BNodeInfo info(&file);
					info.SetType("image/png");
				}
			}
			fExportingImageIndex = -1;
			break;
		}
		case B_SIMPLE_DATA:
			// Il trascinamento d'esportazione avviato da
			// StartImageExportDrag e' tornato sulla STESSA finestra
			// (l'utente ha rilasciato dentro BeQuattro invece che su
			// Tracker/un'altra applicazione -- capita facilmente anche
			// solo con un piccolo movimento della mano durante un clic
			// destro, vedi la soglia in MouseMoved sopra). Nessun
			// destinatario esterno ha negoziato B_COPY_TARGET, quindi
			// non c'e' nulla da scrivere: ignorato apposta invece di
			// lasciarlo al ramo predefinito sotto (BView::MessageReceived
			// stampa un avviso "non capito" per ogni messaggio senza
			// gestore, altrimenti visibile a ogni clic destro
			// leggermente impreciso). Invalidate() esplicito: il
			// drag-and-drop di sistema disegna il proprio fantasma sopra
			// la vista finche' dura, garantisce che il riquadro di
			// selezione blu (gia' impostato da MouseDown via
			// SelectImage) torni visibile subito, invece di aspettare
			// un ridisegno causato da qualcos'altro.
			if (fExportingImageIndex >= 0)
			{
				fExportingImageIndex = -1;
				Invalidate();
			}
			else
				BView::MessageReceived(message);
			break;
		default:
			BView::MessageReceived(message);
			break;
	}
}

void SheetView::StartImageExportDrag(int index)
{
	if (!fImages || index < 0 || index >= (int)fImages->size())
		return;

	// Nessun dato incorporato direttamente nel messaggio di drag: solo
	// il tipo MIME offerto ("be:types") e "be:actions" impostato su
	// B_COPY_TARGET, cosi' il destinatario (Tracker per salvare sul
	// Desktop, o un'altra applicazione che accetta un drop d'immagine)
	// negozia un vero file, richiedendo i byte PNG solo al rilascio
	// tramite B_COPY_TARGET sopra -- meccanismo standard di Haiku per
	// "trascina fuori per creare un file", evita di duplicare un PNG
	// potenzialmente grande in ogni fotogramma del trascinamento.
	fExportingImageIndex = index;

	// "be:types"/"be:filetypes" DEVONO essere B_MIME_TYPE (AddData), non
	// B_STRING_TYPE (AddString): Tracker li cerca con quel tipo preciso
	// per capire se offrire la creazione di un file -- se non li trova
	// perche' sono stati aggiunti con il tipo sbagliato, scarta
	// l'offerta senza segnalare nulla, e il sistema fa ricadere il
	// messaggio di trascinamento sulla finestra di origine (esattamente
	// il sintomo osservato: il rilascio tornava sempre a noi come
	// B_SIMPLE_DATA anche rilasciando visibilmente sul Desktop).
	BMessage drag(B_SIMPLE_DATA);
	drag.AddInt32("be:actions", B_COPY_TARGET);
	drag.AddData("be:types", B_MIME_TYPE, "image/png", strlen("image/png") + 1);
	drag.AddData("be:filetypes", B_MIME_TYPE, "image/png", strlen("image/png") + 1);
	drag.AddString("be:type_descriptions", B_TRANSLATE("Immagine PNG"));
	drag.AddString("be:clip_name", B_TRANSLATE("immagine.png"));

	DragMessage(&drag, ImageFrame((*fImages)[index]), this);
}

void SheetView::StartEditing(cell c, const char* initialText)
{
	if (!fDoc)
		return;

	if (fEditor)
		CommitEditing(false);

	// "Modifica" nel footer (Fase 17, come Excel), spento di nuovo in
	// CommitEditing sotto -- stesso schema di NotifySelectionChanged.
	MainWindow* modeWin = dynamic_cast<MainWindow*>(Window());
	if (modeWin)
		modeWin->SetCellMode(true);

	fEditingCell = c;
	fPointMode = false;
	fDirectTypingEdit = (initialText != NULL);
	// fAutocompleteList e' gia' NULL qui: se un editing precedente era
	// in corso, "if (fEditor) CommitEditing(false);" appena sopra l'ha
	// gia' chiuso (vedi HideAutocomplete li' dentro) prima di questo
	// punto.

	BRect r = CellRect(c);
	fEditor = new BTextControl(r, "celledit", NULL, "",
		new BMessage(kMsgCellEditCommit), B_FOLLOW_NONE, B_WILL_DRAW | B_NAVIGABLE);
	fEditor->SetDivider(0);
	fEditor->SetTarget(this);
	// Autocompletamento delle funzioni (vedi UpdateAutocomplete): un
	// messaggio dopo OGNI modifica del testo, non solo alla conferma --
	// stesso meccanismo gia' usato da MainWindow::fFormulaBar
	// (kMsgFormulaModified) per un motivo diverso (solo il footer "*"),
	// qui per ricalcolare l'elenco a ogni tasto.
	fEditor->SetModificationMessage(new BMessage(kMsgCellEditTextChanged));
	AddChild(fEditor);
	fEditor->MoveTo(r.left, r.top);
	fEditor->ResizeTo(r.Width(), r.Height());
	if (BTextView* tv = fEditor->TextView()) {
		rgb_color black = {0, 0, 0, 255};
		tv->SetViewColor(255, 255, 255);
		tv->SetLowColor(255, 255, 255);
		tv->SetHighColor(0, 0, 0);
		tv->SetFontAndColor(be_plain_font, B_FONT_ALL, &black);
	}

	if (initialText)
		fEditor->SetText(initialText);
	else
	{
		char text[4096];
		fDoc->GetCellFormula(c, text, sizeof(text), false);

		// Stesso motivo di MainWindow::SelectionChanged (barra della
		// formula): GetCellFormula non antepone mai "=", quindi senza
		// questo il doppio clic su una formula la mostrerebbe qui
		// identica a un numero/testo normale invece che come "=A1+B1".
		// TryToParseString (CommitEditing sotto) accetta comunque
		// entrambe le forme, quindi aggiungerla qui e' sicuro.
		if (fDoc->GetCellFormula(c) != NULL)
		{
			char withEquals[4097];
			snprintf(withEquals, sizeof(withEquals), "=%s", text);
			strlcpy(text, withEquals, sizeof(text));
		}

		fEditor->SetText(text);
	}

	if (fEditor->TextView())
		fEditor->TextView()->AddFilter(new CellEditKeyFilter(this));

	// MakeFocus() PRIMA di Select(): BTextView seleziona tutto il
	// proprio testo quando acquisisce il fuoco per la prima volta (lo
	// stesso comportamento "seleziona tutto" di un campo di testo
	// standard) -- chiamare Select(len, len) prima di MakeFocus()
	// veniva quindi subito sovrascritto dalla selezione automatica.
	// Bug reale segnalato dall'utente: digitando un numero di piu'
	// cifre (es. "123" su una cella vuota, che apre l'editor gia' con
	// "1" digitato), il primo tasto successivo ("2") sostituiva
	// l'intero contenuto selezionato invece di aggiungersi, dando
	// "23" invece di "123" -- solo il terzo tasto in poi si comportava
	// correttamente, perche' a quel punto non c'era piu' nessuna
	// selezione residua.
	fEditor->MakeFocus(true);

	if (fEditor && fEditor->TextView()) {
		BRect cr = CellRect(fEditingCell);
		const char* et = fEditor->Text();
		float minW = (et && et[0] == '=') ? 180.0f : cr.Width();
		float needW = std::max({cr.Width(), minW, be_plain_font->StringWidth(et ? et : "") + 24.0f});
		float maxW = Bounds().right - cr.left - 4.0f;
		if (needW > maxW) needW = maxW;
		fEditor->ResizeTo(needW, cr.Height());
	}
	if (fEditor->TextView())
	{
		int32 len = (int32)strlen(fEditor->Text());
		fEditor->TextView()->Select(len, len);
	}
}

// Modalita' punta (Excel/LibreOffice Calc): chiamata da
// CellEditKeyFilter quando una freccia viene premuta durante l'editing
// in-cella. Punta solo se il cursore di testo e' alla FINE del testo
// corrente (niente inserimento a meta' formula per questa prima
// versione: costruire una formula scrivendo da sinistra a destra resta
// il caso normale, sia in Excel sia qui) E l'ultimo carattere non
// vuoto e' uno che si aspetta un operando dopo di se' -- "=", un
// operatore aritmetico/di confronto, "(" o ",". Senza questo secondo
// controllo, premere una freccia mentre si scrive un numero o un testo
// normale (mai iniziato a puntare) sposterebbe il cursore di testo in
// modo sorprendente invece di limitarsi al comportamento standard della
// BTextView.
bool SheetView::HandlePointModeMouse(cell c, bool dragging)
{
	if (!fEditor || !fEditor->TextView()) return false;
	BTextView* tv = fEditor->TextView();
	const char* text = tv->Text();
	if (!text || text[0] != '=') return false;
	int32 selStart, selEnd; tv->GetSelection(&selStart, &selEnd);
	if (!dragging) {
		if (selStart != selEnd) return false;
		int32 i = selStart - 1;
		while (i >= 0 && (text[i] == ' ' || text[i] == '\t')) i--;
		if (!fPointMode) {
			if (i < 0 || strchr("=+-*/^(,:<>;", text[i]) == NULL) return false;
			fPointRefStart = selStart;
		}
		fPointRangeAnchor = c; fPointAnchor = c; fPointIsRange = false;
	} else {
		if (!fPointMode) return false;
		fPointAnchor = c;
		fPointIsRange = (c.h != fPointRangeAnchor.h || c.v != fPointRangeAnchor.v);
	}
	range refRange = fPointIsRange
		? range(std::min(fPointRangeAnchor.h, c.h), std::min(fPointRangeAnchor.v, c.v),
			std::max(fPointRangeAnchor.h, c.h), std::max(fPointRangeAnchor.v, c.v))
		: range(c.h, c.v, c.h, c.v);
	char refText[64]; FormatRangeRef(refRange, refText, sizeof(refText));
	if (fPointMode) tv->Delete(fPointRefStart, fPointRefEnd);
	tv->Insert(fPointRefStart, refText, (int32)strlen(refText));
	fPointRefEnd = fPointRefStart + (int32)strlen(refText);
	tv->Select(fPointRefEnd, fPointRefEnd);
	fPointMode = true;
	HideAutocomplete();
	if (!tv->IsFocus()) {
		fEditor->MakeFocus(true);
		tv->Select(fPointRefEnd, fPointRefEnd);
	}
	Invalidate();
	return true;
}

bool SheetView::HandlePointModeArrow(char key, bool shift)
{
	if (!fEditor || !fEditor->TextView())
		return false;

	BTextView* tv = fEditor->TextView();
	int32 selStart, selEnd;
	tv->GetSelection(&selStart, &selEnd);
	int32 len = tv->TextLength();
	if (selStart != selEnd || selStart != len)
		return false;

	if (!fPointMode)
	{
		const char* text = tv->Text();
		int32 i = len - 1;
		while (i >= 0 && (text[i] == ' ' || text[i] == '\t'))
			i--;
		if (i < 0 || strchr("=+-*/^(,:<>;", text[i]) == NULL)
			return false;
		fPointRefStart = len;
	}

	// La sessione precedente (se gia' attiva) continua a muoversi a
	// partire dall'ultima cella puntata, non da capo dalla cella in
	// editing -- esattamente come una vera freccia sposterebbe la
	// selezione di una cella alla volta a partire da dove si trova
	// adesso, non da dove si trovava all'inizio.
	cell base = fPointMode ? fPointAnchor : fEditingCell;
	cell next = base;
	switch (key)
	{
		case B_UP_ARROW:	next.v--; break;
		case B_DOWN_ARROW:	next.v++; break;
		case B_LEFT_ARROW:	next.h--; break;
		case B_RIGHT_ARROW:	next.h++; break;
		default:		return false;
	}
	if (next.h < 1) next.h = 1;
	if (next.v < 1) next.v = 1;

	range refRange;
	if (shift)
	{
		// Maiusc+Freccia: estende a un intervallo invece di spostare un
		// riferimento a singola cella. Il primo Maiusc+Freccia della
		// sessione fissa l'angolo dell'intervallo alla cella puntata
		// finora (non a "base", che sarebbe gia' stata spostata da
		// questa stessa chiamata) -- Maiusc+Freccia successivi nella
		// STESSA sessione continuano a estendere da quell'angolo fisso,
		// mai da quello appena raggiunto.
		if (!fPointIsRange)
			fPointRangeAnchor = base;
		fPointIsRange = true;
		refRange = range(
			std::min(fPointRangeAnchor.h, next.h), std::min(fPointRangeAnchor.v, next.v),
			std::max(fPointRangeAnchor.h, next.h), std::max(fPointRangeAnchor.v, next.v));
	}
	else
	{
		fPointIsRange = false;
		refRange = range(next.h, next.v, next.h, next.v);
	}

	char refText[64];
	FormatRangeRef(refRange, refText, sizeof(refText));

	if (fPointMode)
		tv->Delete(fPointRefStart, fPointRefEnd);
	tv->Insert(fPointRefStart, refText, (int32)strlen(refText));
	fPointRefEnd = fPointRefStart + (int32)strlen(refText);
	tv->Select(fPointRefEnd, fPointRefEnd);

	fPointAnchor = next;
	fPointMode = true;
	// Ridisegna subito il riquadro arancione della cella/intervallo
	// appena puntato (vedi Draw()) -- senza questo resterebbe fermo
	// sulla posizione precedente finche' qualcos'altro non forza un
	// ridisegno per un motivo estraneo.
	Invalidate();
	return true;
}

// Al massimo questo numero di corrispondenze mostrate insieme (Excel
// stesso non mostra mai l'intero elenco delle centinaia di funzioni
// esistenti in una volta sola) -- ricerca lineare su gFuncArrayByName:
// anche con qualche centinaio di funzioni, il costo resta trascurabile
// a ogni tasto premuto durante l'editing, non serve la ricerca binaria
// che l'ordinamento alfabetico di quell'array permetterebbe.
class FormulaCalltipView : public BView {
public:
	FormulaCalltipView(BPoint topLeft, const char* text)
		: BView(BRect(topLeft.x, topLeft.y, topLeft.x + 10, topLeft.y + 20), "arghint", B_FOLLOW_NONE, B_WILL_DRAW), fText(text) {
		SetFont(be_bold_font);
		float w = StringWidth(text) + 14.0f;
		font_height fh; GetFontHeight(&fh);
		ResizeTo(w, ceilf(fh.ascent + fh.descent + fh.leading) + 6.0f);
	}
	virtual void Draw(BRect) {
		BRect b = Bounds();
		SetHighColor(255, 250, 200); FillRect(b);
		SetHighColor(175, 160, 85); StrokeRect(b);
		SetHighColor(25, 25, 25); SetLowColor(255, 250, 200);
		font_height fh; GetFontHeight(&fh);
		DrawString(fText.String(), BPoint(7.0f, 3.0f + fh.ascent));
	}
private: BString fText;
};

static const char* LookupFunctionSignature(const char* name)
{
	static const struct { const char* fn; const char* sig; } kSigs[] = {
		{"SUM", "SUM(number1, number2, ...)"}, {"AVERAGE", "AVERAGE(number1, number2, ...)"},
		{"AVG", "AVG(number1, number2, ...)"}, {"COUNT", "COUNT(value1, value2, ...)"},
		{"COUNTA", "COUNTA(value1, value2, ...)"}, {"COUNTBLANK", "COUNTBLANK(range)"},
		{"COUNTIF", "COUNTIF(range, criteria)"}, {"COUNTIFS", "COUNTIFS(criteria_range1, criteria1, ...)"},
		{"SUMIF", "SUMIF(range, criteria, [sum_range])"}, {"SUMIFS", "SUMIFS(sum_range, criteria_range1, criteria1, ...)"},
		{"AVERAGEIF", "AVERAGEIF(range, criteria, [average_range])"}, {"AVERAGEIFS", "AVERAGEIFS(avg_range, criteria_range1, criteria1, ...)"},
		{"MIN", "MIN(number1, number2, ...)"}, {"MAX", "MAX(number1, number2, ...)"},
		{"MINIFS", "MINIFS(min_range, criteria_range1, criteria1, ...)"}, {"MAXIFS", "MAXIFS(max_range, criteria_range1, criteria1, ...)"},
		{"IF", "IF(logical_test, value_if_true, [value_if_false])"}, {"IFS", "IFS(test1, value1, [test2, value2], ...)"},
		{"IFERROR", "IFERROR(value, value_if_error)"}, {"AND", "AND(logical1, logical2, ...)"},
		{"OR", "OR(logical1, logical2, ...)"}, {"NOT", "NOT(logical)"},
		{"VLOOKUP", "VLOOKUP(lookup_value, table_array, col_index, [range_lookup])"},
		{"HLOOKUP", "HLOOKUP(lookup_value, table_array, row_index, [range_lookup])"},
		{"XLOOKUP", "XLOOKUP(lookup_value, lookup_array, return_array, [if_not_found])"},
		{"XMATCH", "XMATCH(lookup_value, lookup_array, [match_mode])"},
		{"INDEX", "INDEX(array, row_num, [column_num])"}, {"MATCH", "MATCH(lookup_value, lookup_array, [match_type])"},
		{"ROUND", "ROUND(number, num_digits)"}, {"ROUNDUP", "ROUNDUP(number, num_digits)"},
		{"ROUNDDOWN", "ROUNDDOWN(number, num_digits)"}, {"MROUND", "MROUND(number, multiple)"},
		{"RANDBETWEEN", "RANDBETWEEN(bottom, top)"}, {"RAND", "RAND()"},
		{"FACT", "FACT(number)"}, {"POWER", "POWER(number, power)"}, {"SQRT", "SQRT(number)"},
		{"LEFT", "LEFT(text, [num_chars])"}, {"RIGHT", "RIGHT(text, [num_chars])"},
		{"MID", "MID(text, start_num, num_chars)"}, {"LEN", "LEN(text)"},
		{"CONCAT", "CONCAT(text1, text2, ...)"}, {"TEXTJOIN", "TEXTJOIN(delimiter, ignore_empty, text1, ...)"},
		{"DATE", "DATE(year, month, day)"}, {"WEEKNUM", "WEEKNUM(date, [return_type])"},
		{"WEEKDAY", "WEEKDAY(date)"}, {"ISNUMBER", "ISNUMBER(value)"}, {"ISBLANK", "ISBLANK(value)"}
	};
	for (size_t i = 0; i < sizeof(kSigs)/sizeof(kSigs[0]); i++)
		if (strcasecmp(kSigs[i].fn, name) == 0) return kSigs[i].sig;
	return NULL;
}

static const int kMaxAutocompleteMatches = 8;

// Righe "NOME  descrizione" (una stringa sola per voce: BStringItem
// non supporta due font/stili diversi nella stessa riga, una
// semplificazione accettata rispetto al vero elenco a due colonne di
// Excel) per ogni funzione il cui nome inizia con "prefix"
// (case-insensitive: l'utente puo' scrivere "sum" o "SUM" allo stesso
// modo). Vuoto se gFuncArrayByName non e' ancora pronto (nessuna
// funzione con nome caricata in questo eseguibile) o "prefix" e' vuoto.
static void FindMatchingFunctions(const char* prefix, std::vector<BString>* outLabels)
{
	outLabels->clear();
	if (!prefix || !prefix[0] || !gFuncArrayByName)
		return;

	size_t prefixLen = strlen(prefix);
	for (long i = 0; i < gFuncCount && (int)outLabels->size() < kMaxAutocompleteMatches; i++)
	{
		if (strncasecmp(gFuncArrayByName[i].funcName, prefix, prefixLen) != 0)
			continue;

		const char* rawName = gFuncArrayByName[i].funcName;
		if (strcmp(rawName, "COUNTBLAN") == 0) rawName = "COUNTBLANK";
		else if (strcmp(rawName, "RANDBETWE") == 0) rawName = "RANDBETWEEN";
		BString label(rawName);
		const char* desc = gFuncDescriptions ? gFuncDescriptions[gFuncArrayByName[i].funcNr] : NULL;
		if (desc && desc[0])
			label << "  " << desc;
		outLabels->push_back(label);
	}
	static const struct { const char* name; const char* desc; } kExtraAliases[] = {
		{"AVERAGE", "Average of arguments"}, {"COUNTIFS", "Counts cells matching multiple criteria"},
		{"AVERAGEIFS", "Average of cells matching multiple criteria"}, {"SUMIFS", "Adds cells matching multiple criteria"},
		{"ISNUMBER", "Returns TRUE if value is a number"}, {"LEN", "Returns length of text string"},
		{"RAND", "Random number between 0 and 1"}, {"STDEV", "Sample standard deviation"},
		{"VAR", "Sample variance"}, {"WEEKDAY", "Day of week for a date"},
		{"CHAR", "Character specified by code number"}, {"CODE", "Numeric code for first character"}
	};
	for (size_t a = 0; a < sizeof(kExtraAliases)/sizeof(kExtraAliases[0]) && (int)outLabels->size() < kMaxAutocompleteMatches; a++) {
		if (strncasecmp(kExtraAliases[a].name, prefix, prefixLen) == 0) {
			BString lbl(kExtraAliases[a].name); lbl << "  " << kExtraAliases[a].desc;
			outLabels->push_back(lbl);
		}
	}
}

// Richiamata dopo ogni modifica del testo dell'editor in-cella (vedi
// il messaggio di modifica impostato in StartEditing): ricalcola quale
// identificatore precede il cursore e mostra/aggiorna/nasconde
// l'elenco di conseguenza. Stesso principio di "posizione che si
// aspetta un operando" gia' usato da HandlePointModeArrow sopra, ma
// applicato all'ALTRO lato del confine: li' serve che l'ultimo
// carattere SIA un operatore (per puntare), qui che il carattere
// PRIMA dell'identificatore in corso lo sia (l'identificatore stesso
// e' fatto di lettere/cifre/'.', mai di operatori).
void SheetView::UpdateAutocomplete()
{
	if (!fEditor || !fEditor->TextView())
	{
		HideAutocomplete();
		return;
	}

	BTextView* tv = fEditor->TextView();
	int32 selStart, selEnd;
	tv->GetSelection(&selStart, &selEnd);
	if (selStart != selEnd)
	{
		HideAutocomplete();
		return;
	}

	const char* text = tv->Text();
	int32 len = tv->TextLength();

	// Ha senso completare nomi di funzione solo dentro una vera formula.
	if (len == 0 || text[0] != '=')
	{
		HideAutocomplete();
		return;
	}

	// Torna indietro dal cursore raccogliendo un identificatore valido
	// (lettere, cifre, '.' -- come "NORM.DIST"): il prefisso da
	// completare.
	int32 idStart = selStart;
	while (idStart > 0
		&& (isalnum((unsigned char)text[idStart - 1]) || text[idStart - 1] == '.'))
		idStart--;

	if (idStart == selStart)
	{
		HideAutocomplete();
		int depth = 0, fnEnd = -1;
		for (int32 p = selStart - 1; p >= 1; p--) {
			if (text[p] == ')') depth++;
			else if (text[p] == '(') {
				if (depth == 0) { fnEnd = p; break; }
				depth--;
			}
		}
		if (fnEnd > 1) {
			int32 fnStart = fnEnd;
			while (fnStart > 1 && (isalnum((unsigned char)text[fnStart - 1]) || text[fnStart - 1] == '.')) fnStart--;
			BString fnName; fnName.SetTo(text + fnStart, fnEnd - fnStart);
			const char* sig = LookupFunctionSignature(fnName.String());
			if (sig) {
				BRect cr = CellRect(fEditingCell);
				fArgHintView = new FormulaCalltipView(BPoint(cr.left, cr.bottom + 3), sig);
				AddChild(fArgHintView);
			}
		}
		return;
	}

	// Il carattere PRIMA dell'identificatore deve aspettarsi un
	// operando (o essere l'inizio della formula, subito dopo "="):
	// altrimenti l'identificatore trovato e' in realta' la coda di un
	// riferimento di cella gia' completo (es. "A1" dopo aver scritto
	// "=A1"), non l'inizio di un nome di funzione.
	int32 j = idStart - 1;
	while (j >= 0 && (text[j] == ' ' || text[j] == '\t'))
		j--;
	bool operandPosition = (j < 0) || strchr("=+-*/^(,:<>&", text[j]) != NULL;
	if (!operandPosition)
	{
		HideAutocomplete();
		return;
	}

	BString prefix;
	prefix.SetTo(text + idStart, selStart - idStart);

	std::vector<BString> labels;
	FindMatchingFunctions(prefix.String(), &labels);

	if (labels.empty())
	{
		HideAutocomplete();
		return;
	}

	fAutocompleteStart = idStart;
	fAutocompleteEnd = selStart;
	ShowAutocomplete(labels);
}

void SheetView::ShowAutocomplete(const std::vector<BString>& labels)
{
	if (!fAutocompleteList)
	{
		fAutocompleteList = new AutocompleteAcceptListView(BRect(0, 0, 1, 1), "autocomplete");
		fAutocompleteList->SetInvocationMessage(new BMessage(kMsgAutocompleteAccept));
		fAutocompleteList->SetTarget(this);
		AddChild(fAutocompleteList);
	}

	fAutocompleteList->MakeEmpty();
	for (size_t i = 0; i < labels.size(); i++)
		fAutocompleteList->AddItem(new BStringItem(labels[i].String()));
	fAutocompleteList->Select(0);

	// Posizionato subito sotto la cella in editing -- stessa idea di
	// FillHandleRect/altre piccole geometrie derivate dal rettangolo
	// della cella in questo file. Larghezza/altezza fisse per questa
	// prima versione (nessun adattamento al contenuto piu' lungo o
	// evitamento del bordo della viewport, un limite dichiarato, non
	// un bug): un elenco di massimo 8 righe resta comunque leggibile
	// anche se qualche descrizione lunga viene tagliata dalla vista.
	BRect cellRect = CellRect(fEditingCell);
	float itemHeight = fAutocompleteList->ItemAt(0)->Height();
	fAutocompleteList->MoveTo(cellRect.left, cellRect.bottom + 1);
	fAutocompleteList->ResizeTo(420, itemHeight * labels.size());
	fAutocompleteList->Invalidate();
}

void SheetView::HideAutocomplete()
{
	if (fArgHintView) {
		fArgHintView->RemoveSelf();
		delete fArgHintView;
		fArgHintView = NULL;
	}
	if (fAutocompleteList)
	{
		fAutocompleteList->RemoveSelf();
		delete fAutocompleteList;
		fAutocompleteList = NULL;
	}
}

void SheetView::AcceptAutocompleteSelection()
{
	if (!fAutocompleteList || !fEditor || !fEditor->TextView())
	{
		HideAutocomplete();
		return;
	}

	int32 sel = fAutocompleteList->CurrentSelection();
	if (sel < 0)
	{
		HideAutocomplete();
		return;
	}

	// L'etichetta e' "NOME  descrizione" (vedi FindMatchingFunctions):
	// il nome vero finisce al primo doppio spazio, o alla fine
	// dell'etichetta se la funzione non ha una descrizione.
	BStringItem* item = (BStringItem*)fAutocompleteList->ItemAt(sel);
	BString label(item->Text());
	int32 sep = label.FindFirst("  ");
	BString funcName;
	if (sep >= 0)
		label.CopyInto(funcName, 0, sep);
	else
		funcName = label;

	BTextView* tv = fEditor->TextView();
	tv->Delete(fAutocompleteStart, fAutocompleteEnd);
	// "(" subito dopo il nome, come Excel: l'utente e' quasi sempre
	// pronto a scrivere il primo argomento, non ha senso fargli
	// digitare anche la parentesi a mano.
	BString insertText(funcName);
	insertText << "(";
	tv->Insert(fAutocompleteStart, insertText.String(), insertText.Length());
	int32 caretPos = fAutocompleteStart + insertText.Length();
	tv->Select(caretPos, caretPos);

	HideAutocomplete();
}

// Richiamata da CellEditKeyFilter PRIMA di qualunque altro significato
// per Escape/Invio/Tab/Su/Giu'/Sinistra/Destra -- vedi il commento li'.
bool SheetView::HandleAutocompleteKey(char key)
{
	if (!fAutocompleteList)
		return false;

	switch (key)
	{
		case B_UP_ARROW:
		{
			int32 sel = fAutocompleteList->CurrentSelection();
			if (sel > 0)
				fAutocompleteList->Select(sel - 1);
			return true;
		}
		case B_DOWN_ARROW:
		{
			int32 sel = fAutocompleteList->CurrentSelection();
			if (sel < fAutocompleteList->CountItems() - 1)
				fAutocompleteList->Select(sel + 1);
			return true;
		}
		case B_RETURN:
		case B_TAB:
			AcceptAutocompleteSelection();
			return true;
		case B_ESCAPE:
			HideAutocomplete();
			return true;
		case B_LEFT_ARROW:
		case B_RIGHT_ARROW:
			// Il cursore si sta per spostare fuori dall'identificatore
			// appena completato: l'elenco corrente non sarebbe piu'
			// valido, ma il tasto deve comunque proseguire il suo
			// percorso normale (spostamento del cursore/modalita'
			// punta) -- non e' "consumato" qui, solo l'occasione per
			// chiudere un elenco che altrimenti resterebbe visibile ma
			// non piu' sincronizzato con la posizione del cursore.
			HideAutocomplete();
			return false;
		default:
			return false;
	}
}

// Protezione foglio (Fase 32): vedi il commento in SheetView.h. Un
// intervallo con "left"/"right"/"top"/"bottom" fuori dai limiti del
// foglio (es. una selezione a riga/colonna intera, non ancora
// supportata da questa app -- vedi il commento in MainWindow.cpp sul
// menu Dati) non puo' capitare oggi, ma range::Set gia' usato ovunque
// in questo file non fa mai controlli sui limiti: nessuno aggiunto
// neppure qui, stesso principio.
bool SheetView::RangeHasLockedCell(range affected) const
{
	if (!fDoc)
		return false;

	for (int row = affected.top; row <= affected.bottom; row++)
	{
		for (int col = affected.left; col <= affected.right; col++)
		{
			cell c(col, row);
			CellStyle cs;
			fDoc->GetCellStyle(c, cs);
			if (cs.fLocked)
				return true;
		}
	}
	return false;
}

bool SheetView::GuardProtectedEdit(range affected)
{
	if (!fSheetProtected || !RangeHasLockedCell(affected))
		return true;

	BAlert* alert = new BAlert(B_TRANSLATE("Foglio protetto"),
		B_TRANSLATE("La cella che stai cercando di modificare e' protetta. "
			"Per modificarla, sblocca prima la cella (Dati > Sblocca celle "
			"selezionate) oppure disattiva la protezione del foglio (Dati > "
			"Proteggi foglio)."),
		B_TRANSLATE("OK"));
	alert->Go();
	return false;
}

void SheetView::CommitEditing(bool cancel, int moveH, int moveV)
{
	if (!fEditor)
		return;

	BTextControl* editor = fEditor;
	cell editedCell = fEditingCell;
	fEditor = NULL;
	// Il riquadro arancione di Draw() (vedi HandlePointModeArrow) puo'
	// estendersi oltre la sola cella in editing (un intervallo puntato
	// con Maiusc+Freccia) -- ExitPointMode invalida l'intera vista
	// apposta, non solo CellRect(editedCell) qui sotto, cosi' non resta
	// nessun resto visivo fuori da quel singolo rettangolo dopo la
	// conferma/l'annullamento.
	ExitPointMode();
	// L'elenco di autocompletamento e' un child view vero (vedi
	// ShowAutocomplete): va rimosso esplicitamente qui, altrimenti
	// resterebbe agganciato a SheetView per sempre (un vero leak di
	// view, non solo un residuo visivo) se una modifica viene
	// confermata/annullata mentre l'elenco e' ancora visibile.
	HideAutocomplete();

	// "Pronto" nel footer (Fase 17): sia che il valore venga scritto
	// sia che l'editing venga annullato, l'editor in-cella e' comunque
	// chiuso a questo punto -- stesso schema di StartEditing sopra.
	MainWindow* modeWin = dynamic_cast<MainWindow*>(Window());
	if (modeWin)
		modeWin->SetCellMode(false);

	// Convalida dati (Fase 13): controllata PRIMA di scrivere davvero
	// il valore, non dopo -- un valore respinto lascia la cella come
	// stava, esattamente come annullare la modifica (stesso
	// comportamento "Stop" del vero Convalida dati di Excel: il
	// valore non entra mai nella cella).
	if (!cancel && fDoc)
	{
		MainWindow* win = dynamic_cast<MainWindow*>(Window());
		if (win)
		{
			BString errorMessage;
			if (!win->ValidateCellValue(editedCell.v, editedCell.h, editor->Text(), &errorMessage))
			{
				BAlert* alert = new BAlert(B_TRANSLATE("Convalida dati"), errorMessage.String(), B_TRANSLATE("OK"));
				alert->Go();
				cancel = true;
			}
		}
	}

	// Protezione foglio (Fase 32): stesso principio della convalida dati
	// appena sopra, controllata PRIMA di scrivere il valore.
	if (!cancel && fDoc
		&& !GuardProtectedEdit(range(editedCell.h, editedCell.v, editedCell.h, editedCell.v)))
		cancel = true;

	if (!cancel && fDoc)
	{
		SaveUndoState(editedCell);
		BString finalExpr(editor->Text());
		if (finalExpr.ByteAt(0) == '=') {
			int openP = 0;
			for (int32 k = 0; k < finalExpr.Length(); k++) {
				if (finalExpr.ByteAt(k) == '(') openP++;
				else if (finalExpr.ByteAt(k) == ')' && openP > 0) openP--;
			}
			while (openP-- > 0) finalExpr << ')';
		}
		try
		{
			TryToParseString(finalExpr.String(), editedCell, fDoc, true);
		BString trimmedUrl(finalExpr);
		trimmedUrl.Trim();
		if (trimmedUrl.FindFirst(' ') < 0 && trimmedUrl.FindFirst('\t') < 0
			&& (trimmedUrl.IFindFirst("http://") == 0
				|| trimmedUrl.IFindFirst("https://") == 0
				|| trimmedUrl.IFindFirst("mailto:") == 0))
		{
			fDoc->SetHyperlink(editedCell, trimmedUrl.String());
		}
		}
		catch (...)
		{
		}
		RecalculateOwningWorkbook(&editedCell);
		NotifyDocumentChanged();
	}

	editor->RemoveSelf();
	delete editor;

	MakeFocus(true);

	if (!cancel)
	{
		// Come Excel/LibreOffice Calc: confermando la selezione avanza
		// (in basso per Invio, a destra/sinistra per Tab/Maiusc+Tab --
		// vedi moveH/moveV, passati dai chiamanti in MessageReceived),
		// invece di restare ferma -- altrimenti, dopo aver scritto un
		// valore, sembra che non sia successo nulla (segnalato
		// dall'utente) anche se il valore e' stato scritto
		// correttamente. fSelection e' ancora editedCell a questo
		// punto (mai cambiata durante l'editing), quindi SetSelection
		// si occupa gia' da sola di invalidare/notificare/scorrere se
		// la cella di destinazione e' fuori dall'area visibile -- non
		// serve piu' farlo qui a mano.
		cell next(editedCell.h + moveH, editedCell.v + moveV);
		SetSelection(next);
	}
	else
	{
		Invalidate(CellRect(editedCell));
		NotifySelectionChanged();
	}
}

void SheetView::StartFormatPainter()
{
	if (!fDoc) return;
	fDoc->GetCellStyle(fSelection, fFormatPainterStyle);
	fFormatPainterActive = true;
	BCursor cur(B_CURSOR_ID_CROSS_HAIR);
	SetViewCursor(&cur);
}

void SheetView::StartRangePicker(BMessenger target, uint32 message)
{
	fRangePickerActive = true;
	fRangePickerMessenger = target;
	fRangePickerMessage = message;
}

void SheetView::CancelRangePicker()
{
	fRangePickerActive = false;
}

void SheetView::NotifySelectionChanged()
{
	// Rilancia il calcolo delle frecce Traccia precedenti/dipendenti
	// (se accese) sulla NUOVA cella attiva -- unico punto di richiamo,
	// dato che ogni cambio di selezione nel file finisce sempre qui
	// (frecce, Tab/Invio, ridimensionamento colonna che sposta la
	// selezione, ecc.), invece di ripetere la stessa chiamata in ogni
	// singolo chiamante di NotifySelectionChanged.
	RefreshTraceArrows();

	MainWindow* win = dynamic_cast<MainWindow*>(Window());
	if (win)
		win->SelectionChanged(fSelection);
}

void SheetView::RefreshTraceArrows()
{
	if (!fShowPrecedents && !fShowDependents)
		return;

	if (fShowPrecedents && fDoc)
		fDoc->GetPrecedents(fSelection, fPrecedentTargets);
	else
		fPrecedentTargets.clear();

	if (fShowDependents && fDoc)
		fDoc->GetDependents(fSelection, fDependentTargets);
	else
		fDependentTargets.clear();

	// Ridisegno per intero: le frecce possono toccare qualunque cella
	// del foglio, non solo l'area appena invalidata dal cambio di
	// selezione -- costo trascurabile per un comando innescato
	// dall'utente (non a ogni tasto premuto in edizione), stesso
	// principio gia' accettato per Traccia precedenti/dipendenti nel
	// piano (nessun indice mantenuto, si ricalcola quando serve).
	Invalidate();
}

void SheetView::ToggleTracePrecedents()
{
	fShowPrecedents = !fShowPrecedents;
	if (!fShowPrecedents)
		fPrecedentTargets.clear();
	RefreshTraceArrows();
	Invalidate();
}

void SheetView::ToggleTraceDependents()
{
	fShowDependents = !fShowDependents;
	if (!fShowDependents)
		fDependentTargets.clear();
	RefreshTraceArrows();
	Invalidate();
}

void SheetView::RemoveTraceArrows()
{
	fShowPrecedents = false;
	fShowDependents = false;
	fPrecedentTargets.clear();
	fDependentTargets.clear();
	Invalidate();
}

void SheetView::NotifyDocumentChanged()
{
	MainWindow* win = dynamic_cast<MainWindow*>(Window());
	if (win)
		win->DocumentChanged();
}

void SheetView::RecalculateOwningWorkbook(const cell* touched)
{
	MainWindow* win = dynamic_cast<MainWindow*>(Window());
	if (win)
		win->RecalculateActiveWorkbook(touched);
	else if (touched)
	{
		QualifiedCell qc;
		qc.container = fDoc;
		qc.loc = *touched;
		std::vector<QualifiedCell> seeds(1, qc);
		RecalculateMinimal(seeds);
	}
	else
		RecalculateAll(fDoc);

	// Il ricalcolo puo' cambiare il valore di QUALSIASI cella con una
	// formula che dipende (anche indirettamente) da quella appena
	// modificata, non solo le celle nell'intervallo toccato
	// direttamente dall'operazione che ha chiamato questo metodo --
	// es. una riga di totali lontana dalla cella modificata. I
	// chiamanti storicamente invalidano solo il loro intervallo diretto
	// (CommitEditing si affida persino solo a SetSelection, che
	// invalida solo il rettangolo cursore vecchio/nuovo): il valore
	// nuovo restava quindi corretto nel motore ma non ridisegnato,
	// finche' qualcos'altro non forzava un repaint (scroll, resize,
	// cambio scheda) -- bug reale segnalato dall'utente ("il foglio
	// non si aggiorna in automatico"). Un solo Invalidate() qui, invece
	// di doverlo aggiungere in ogni chiamante, copre tutti i percorsi
	// in un colpo solo.
	Invalidate();
}

void SheetView::RecalculateOwningWorkbook(const range& touched)
{
	MainWindow* win = dynamic_cast<MainWindow*>(Window());
	if (win)
		win->RecalculateActiveWorkbook(touched);
	else
	{
		std::vector<QualifiedCell> seeds;
		for (int row = touched.top; row <= touched.bottom; row++)
		{
			for (int col = touched.left; col <= touched.right; col++)
			{
				QualifiedCell qc;
				qc.container = fDoc;
				qc.loc = cell(col, row);
				seeds.push_back(qc);
			}
		}
		RecalculateMinimal(seeds);
	}

	Invalidate();
}

void SheetView::RecalculateOwningWorkbook(const std::vector<cell>& touched)
{
	MainWindow* win = dynamic_cast<MainWindow*>(Window());
	if (win)
		win->RecalculateActiveWorkbook(touched);
	else
	{
		std::vector<QualifiedCell> seeds;
		seeds.reserve(touched.size());
		for (size_t i = 0; i < touched.size(); i++)
		{
			QualifiedCell qc;
			qc.container = fDoc;
			qc.loc = touched[i];
			seeds.push_back(qc);
		}
		RecalculateMinimal(seeds);
	}

	Invalidate();
}

void SheetView::RecalculateOwningWorkbook(const std::vector<QualifiedCell>& touched)
{
	MainWindow* win = dynamic_cast<MainWindow*>(Window());
	if (win)
		win->RecalculateActiveWorkbook(touched);
	else
		RecalculateMinimal(touched);

	Invalidate();
}

void SheetView::SetZoom(float zoom)
{
	if (zoom < 0.5f) zoom = 0.5f;
	if (zoom > 2.0f) zoom = 2.0f;
	if (fabs(zoom - fZoom) < 0.005f) return;
	float ratio = zoom / fZoom;
	BPoint oldPos = Bounds().LeftTop();
	fZoom = zoom;
	RebuildColumnOffsets();
	RebuildRowOffsets();
	UpdateCanvasSize();
	FixupScrollBars();
	ScrollTo(BPoint(oldPos.x * ratio, oldPos.y * ratio));
	Invalidate();
	if (fColHeaderView) fColHeaderView->Invalidate();
	if (fRowHeaderView) fRowHeaderView->Invalidate();
}

void SheetView::DrawExternalColumnHeader(BView* v, BRect)
{
	BRect b = v->Bounds();
	v->SetHighColor(230, 230, 230); v->FillRect(b);
	v->SetHighColor(0, 0, 0); v->SetLowColor(230, 230, 230);
	float sx = Bounds().left;
	int fc = ColumnAtX(Bounds().left), lc = std::min((int)kColCount, ColumnAtX(Bounds().left + b.Width()) + 1);
	for (int c = 1; c <= fFrozenCols; c++) { if (fColHidden[c - 1]) continue; char n[8]; ColumnName(c, n); v->DrawString(n, BPoint(fColOffsets[c - 1] + 4, 15)); }
	for (int c = fc; c <= lc; c++) {
		if (fColHidden[c - 1]) {
			float hx = fColOffsets[c - 1] - sx;
			v->SetHighColor(30, 110, 220);
			v->FillRect(BRect(hx - 1.5f, 1, hx + 1.5f, b.bottom - 1));
			BPoint al[3] = {BPoint(hx - 5, 6), BPoint(hx - 2, 3), BPoint(hx - 2, 9)}; v->FillPolygon(al, 3);
			BPoint ar[3] = {BPoint(hx + 5, 6), BPoint(hx + 2, 3), BPoint(hx + 2, 9)}; v->FillPolygon(ar, 3);
			v->SetHighColor(0, 0, 0);
			continue;
		}
		char n[8]; ColumnName(c, n); v->DrawString(n, BPoint(fColOffsets[c - 1] + 4 - sx, 15));
	}
	v->SetHighColor(195, 195, 195); v->StrokeLine(BPoint(0, b.bottom), BPoint(b.right, b.bottom));
	for (int c = 1; c <= fFrozenCols && c < kColCount; c++) { float x = fColOffsets[c]; v->StrokeLine(BPoint(x, 0), BPoint(x, b.bottom)); }
	for (int c = fc; c <= lc && c < kColCount; c++) { float x = fColOffsets[c] - sx; v->StrokeLine(BPoint(x, 0), BPoint(x, b.bottom)); }
	range sel = SelectionRange();
	for (size_t i = 0; i < fColGroups.size(); i++) {
		const ColGroup& g = fColGroups[i];
		float x1 = fColOffsets[g.left - 1] - (g.left <= fFrozenCols ? 0 : sx);
		float x2 = fColOffsets[g.right] - (g.right <= fFrozenCols ? 0 : sx);
		if (x2 < 0 || x1 > b.right) continue;
		float by = 2.0f;
		BRect btn(x1 + 22.0f, by, x1 + 31.0f, by + 9.0f);
		if (!g.collapsed && x2 > btn.right + 3.0f) {
			v->SetHighColor(60, 105, 185);
			v->StrokeLine(BPoint(btn.right, by + 4.5f), BPoint(x2 - 3.0f, by + 4.5f));
			v->StrokeLine(BPoint(x2 - 3.0f, by + 4.5f), BPoint(x2 - 3.0f, b.bottom - 2.0f));
		}
		v->SetHighColor(g.collapsed ? rgb_color{225, 236, 252, 255} : rgb_color{248, 250, 253, 255});
		v->FillRect(btn);
		v->SetHighColor(45, 90, 175);
		v->StrokeRect(btn);
		v->StrokeLine(BPoint(btn.left + 2.0f, btn.top + 4.5f), BPoint(btn.right - 2.0f, btn.top + 4.5f));
		if (g.collapsed)
			v->StrokeLine(BPoint(btn.left + 4.5f, btn.top + 2.0f), BPoint(btn.left + 4.5f, btn.bottom - 2.0f));
	}
	if (sel.left >= 1 && sel.right <= kColCount) {
		float x1 = fColOffsets[sel.left - 1] - (sel.left <= fFrozenCols ? 0 : sx);
		float x2 = fColOffsets[sel.right] - (sel.right <= fFrozenCols ? 0 : sx);
		v->SetHighColor(30, 100, 200); v->SetPenSize(2.0f); v->StrokeLine(BPoint(x1, b.bottom - 1), BPoint(x2, b.bottom - 1)); v->SetPenSize(1.0f);
	}
}

void SheetView::DrawExternalRowHeader(BView* v, BRect)
{
	BRect b = v->Bounds();
	v->SetHighColor(230, 230, 230); v->FillRect(b);
	v->SetHighColor(0, 0, 0); v->SetLowColor(230, 230, 230);
	float sy = Bounds().top;
	int fr = RowAtY(Bounds().top), lr = std::min((int)kRowCount, RowAtY(Bounds().top + b.Height()) + 1);
	for (int r = 1; r <= fFrozenRows; r++) { if (fRowHidden[r - 1]) continue; char n[16]; snprintf(n, sizeof(n), "%d", r); v->DrawString(n, BPoint(4, (fRowOffsets[r - 1] + fRowHeights[r - 1]) - 5)); }
	for (int r = fr; r <= lr; r++) {
		if (fRowHidden[r - 1]) {
			float hy = fRowOffsets[r - 1] - sy;
			v->SetHighColor(30, 110, 220);
			v->FillRect(BRect(1, hy - 1.5f, b.right - 14, hy + 1.5f));
			v->SetHighColor(0, 0, 0);
			continue;
		}
		char n[16]; snprintf(n, sizeof(n), "%d", r); v->DrawString(n, BPoint(4, (fRowOffsets[r - 1] + fRowHeights[r - 1]) - 5 - sy));
	}
	v->SetHighColor(195, 195, 195); v->StrokeLine(BPoint(b.right, 0), BPoint(b.right, b.bottom));
	for (int r = 1; r <= fFrozenRows && r < kRowCount; r++) { if (fRowHidden[r - 1]) continue; float y = fRowOffsets[r]; v->StrokeLine(BPoint(0, y), BPoint(b.right, y)); }
	for (int r = fr; r <= lr && r < kRowCount; r++) { if (fRowHidden[r - 1]) continue; float y = fRowOffsets[r] - sy; v->StrokeLine(BPoint(0, y), BPoint(b.right, y)); }
	range sel = SelectionRange();
	for (size_t i = 0; i < fRowGroups.size(); i++) {
		const RowGroup& g = fRowGroups[i];
		float y1 = fRowOffsets[g.top - 1] - (g.top <= fFrozenRows ? 0 : sy);
		float y2 = fRowOffsets[g.bottom] - (g.bottom <= fFrozenRows ? 0 : sy);
		if (y2 < 0 || y1 > b.bottom) continue;
		float bx = b.right - 13.0f;
		BRect btn(bx, y1 + 3.0f, bx + 9.0f, y1 + 12.0f);
		if (!g.collapsed && y2 > btn.bottom + 3.0f) {
			v->SetHighColor(60, 105, 185);
			v->StrokeLine(BPoint(bx + 4.5f, btn.bottom), BPoint(bx + 4.5f, y2 - 3.0f));
			v->StrokeLine(BPoint(bx + 4.5f, y2 - 3.0f), BPoint(b.right - 2.0f, y2 - 3.0f));
		}
		v->SetHighColor(g.collapsed ? rgb_color{225, 236, 252, 255} : rgb_color{248, 250, 253, 255});
		v->FillRect(btn);
		v->SetHighColor(45, 90, 175);
		v->StrokeRect(btn);
		v->StrokeLine(BPoint(btn.left + 2.0f, btn.top + 4.5f), BPoint(btn.right - 2.0f, btn.top + 4.5f));
		if (g.collapsed)
			v->StrokeLine(BPoint(btn.left + 4.5f, btn.top + 2.0f), BPoint(btn.left + 4.5f, btn.bottom - 2.0f));
	}
	if (sel.top >= 1 && sel.bottom <= kRowCount) {
		float y1 = fRowOffsets[sel.top - 1] - (sel.top <= fFrozenRows ? 0 : sy);
		float y2 = fRowOffsets[sel.bottom] - (sel.bottom <= fFrozenRows ? 0 : sy);
		v->SetHighColor(30, 100, 200); v->SetPenSize(2.0f); v->StrokeLine(BPoint(b.right - 1, y1), BPoint(b.right - 1, y2)); v->SetPenSize(1.0f);
	}
}

void SheetView::HandleExternalColumnHeaderMouseDown(BView* v, BPoint w)
{
	float sx = Bounds().left;
	for (size_t i = 0; i < fColGroups.size(); i++) {
		const ColGroup& g = fColGroups[i];
		float x1 = fColOffsets[g.left - 1] - (g.left <= fFrozenCols ? 0 : sx);
		BRect btn(x1 + 20.0f, 0.0f, x1 + 34.0f, 13.0f);
		if (btn.Contains(w)) { ToggleColGroup((int)i); return; }
	}
	BPoint mapped(w.x + Bounds().left, Bounds().top);
	int32 btns = 0; if (Window() && Window()->CurrentMessage()) Window()->CurrentMessage()->FindInt32("buttons", &btns);
	if (btns & B_SECONDARY_MOUSE_BUTTON) { ShowColumnHeaderContextMenu(ColumnAtX(mapped.x), ConvertFromScreen(v->ConvertToScreen(w))); return; }
	int col = ColumnBoundaryAt(mapped.x);
	if (col > 0) {
		int32 clicks = 1; if (Window() && Window()->CurrentMessage()) Window()->CurrentMessage()->FindInt32("clicks", &clicks);
		if (clicks >= 2 && fDoc) {
			range b; fDoc->GetBounds(b); float bestW = kMinColWidth;
			for (int r = 1; r <= b.bottom; r++) {
				BString txt = FormattedCellText(cell(col, r)); if (txt.Length() == 0) continue;
				range mr; if (fDoc->GetMergedRange(cell(col, r), &mr) && mr.left != mr.right) continue;
				CellStyle cs; fDoc->GetCellStyle(cell(col, r), cs); gFontSizeTable.SetFontID(this, cs.fFont);
				float cw = StringWidth(txt.String()) + 14.0f; if (cw > bestW) bestW = cw;
			}
			SetFont(be_plain_font); SetSingleColumnWidth(col, bestW); if (fColHeaderView) fColHeaderView->Invalidate(); return;
		}
		fResizingColumn = col; fResizeDragStart = mapped.x; fResizeStartSize = fColWidths[col - 1];
		SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS); return;
	}
	int clickedCol = ColumnAtX(mapped.x); int32 mods = 0;
	if (Window() && Window()->CurrentMessage()) Window()->CurrentMessage()->FindInt32("modifiers", &mods);
	int anchorCol = (mods & B_SHIFT_KEY) ? fAnchor.h : clickedCol;
	range curSel = SelectionRange();
	if (!(mods & B_SHIFT_KEY) && curSel.top == 1 && curSel.bottom >= kRowCount && clickedCol >= curSel.left && clickedCol <= curSel.right) {
		fReorderingCol = curSel.left;
		fReorderColEnd = curSel.right;
		fReorderTargetCol = clickedCol;
		SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
		return;
	}
	SetSelection(cell(anchorCol, kRowCount)); ExtendSelection(cell(clickedCol, 1));
	fDraggingColHeader = true; SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
}

void SheetView::HandleExternalColumnHeaderMouseMoved(BView* v, BPoint w, uint32 tr, const BMessage*)
{
	float x = w.x / fZoom + Bounds().left;
	if (tr != B_EXITED_VIEW && ColumnBoundaryAt(x) > 0) { BCursor c(B_CURSOR_ID_RESIZE_EAST_WEST); v->SetViewCursor(&c); }
	else { BCursor c(B_CURSOR_ID_SYSTEM_DEFAULT); v->SetViewCursor(&c); }
}

void SheetView::HandleExternalColumnHeaderMouseUp(BPoint w) { MouseUp(w); }

void SheetView::HandleExternalRowHeaderMouseDown(BView* v, BPoint w)
{
	float sy = Bounds().top;
	for (size_t i = 0; i < fRowGroups.size(); i++) {
		const RowGroup& g = fRowGroups[i];
		float y1 = fRowOffsets[g.top - 1] - (g.top <= fFrozenRows ? 0 : sy);
		BRect btn(v->Bounds().right - 15, y1, v->Bounds().right - 1, y1 + 15);
		if (btn.Contains(w)) { ToggleRowGroup((int)i); return; }
	}
	BPoint mapped(Bounds().left, w.y + Bounds().top);
	int32 btns = 0; if (Window() && Window()->CurrentMessage()) Window()->CurrentMessage()->FindInt32("buttons", &btns);
	if (btns & B_SECONDARY_MOUSE_BUTTON) { ShowRowHeaderContextMenu(RowAtY(mapped.y), ConvertFromScreen(v->ConvertToScreen(w))); return; }
	int row = RowBoundaryAt(mapped.y);
	if (row > 0) {
		int32 clicks = 1; if (Window() && Window()->CurrentMessage()) Window()->CurrentMessage()->FindInt32("clicks", &clicks);
		if (clicks >= 2 && fDoc) {
			range b; fDoc->GetBounds(b); float bestH = kRowHeight;
			for (int c = 1; c <= b.right; c++) {
				BString txt = FormattedCellText(cell(c, row)); if (txt.Length() == 0) continue;
				CellStyle cs; fDoc->GetCellStyle(cell(c, row), cs); gFontSizeTable.SetFontID(this, cs.fFont);
				font_height fh; GetFontHeight(&fh); float ch = ceilf(fh.ascent + fh.descent + fh.leading) + 6.0f; if (ch > bestH) bestH = ch;
			}
			SetFont(be_plain_font); fRowHeights[row - 1] = bestH; RebuildRowOffsets(); UpdateCanvasSize(); Invalidate();
			if (fRowHeaderView) fRowHeaderView->Invalidate();
			return;
		}
		fResizingRow = row; fResizeDragStart = mapped.y; fResizeStartSize = fRowHeights[row - 1];
		SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS); return;
	}
	int clickedRow = RowAtY(mapped.y); int32 mods = 0;
	if (Window() && Window()->CurrentMessage()) Window()->CurrentMessage()->FindInt32("modifiers", &mods);
	int anchorRow = (mods & B_SHIFT_KEY) ? fAnchor.v : clickedRow;
	range curSel = SelectionRange();
	if (!(mods & B_SHIFT_KEY) && curSel.left == 1 && curSel.right >= kColCount && clickedRow >= curSel.top && clickedRow <= curSel.bottom) {
		fReorderingRow = curSel.top;
		fReorderRowEnd = curSel.bottom;
		fReorderTargetRow = clickedRow;
		SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
		return;
	}
	SetSelection(cell(kColCount, anchorRow)); ExtendSelection(cell(1, clickedRow));
	fDraggingRowHeader = true; SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
}

void SheetView::HandleExternalRowHeaderMouseMoved(BView* v, BPoint w, uint32 tr, const BMessage*)
{
	float y = w.y / fZoom + Bounds().top;
	if (tr != B_EXITED_VIEW && RowBoundaryAt(y) > 0) { BCursor c(B_CURSOR_ID_RESIZE_NORTH_SOUTH); v->SetViewCursor(&c); }
	else { BCursor c(B_CURSOR_ID_SYSTEM_DEFAULT); v->SetViewCursor(&c); }
}

void SheetView::HandleExternalRowHeaderMouseUp(BPoint w) { MouseUp(w); }
