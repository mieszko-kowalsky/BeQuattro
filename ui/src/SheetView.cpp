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
			BTextView* etv = dynamic_cast<BTextView*>(*target);
			bool isFormulaEdit = (etv && etv->Text() && etv->Text()[0] == '=');
			if (fTarget->IsDirectTypingEdit() && !isFormulaEdit && (modifiers & B_SHIFT_KEY) == 0) {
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
		B_WILL_DRAW | B_FRAME_EVENTS | B_FULL_UPDATE_ON_RESIZE),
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
	fShowPageBreaks(false),
	fPageBreakW(0),
	fPageBreakH(0),
	fDragPageBreakAxis(0),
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
	fAutoFilterWinCol(-1),
	fSavedUndoDepth(0),
	fAutoFilterSortCol(-1),
	fAutoFilterSortAsc(true),
	fHasPreSortSnap(false),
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

class SheetNavKeyFilter : public BMessageFilter {
public:
	SheetNavKeyFilter(SheetView* v) : BMessageFilter(B_KEY_DOWN), fView(v) {}
	virtual filter_result Filter(BMessage* msg, BHandler**) {
		if (!fView || !fView->IsFocus()) return B_DISPATCH_MESSAGE;
		int32 ch = 0, mods = 0;
		if (msg->FindInt32("raw_char", &ch) == B_OK && msg->FindInt32("modifiers", &mods) == B_OK) {
			if ((mods & (B_CONTROL_KEY | B_COMMAND_KEY)) != 0) {
				if (ch == B_UP_ARROW || ch == B_DOWN_ARROW || ch == B_LEFT_ARROW || ch == B_RIGHT_ARROW
					|| ch == B_HOME || ch == B_END) {
					if (fView->HandleKey((char)ch, true, (mods & B_SHIFT_KEY) != 0))
						return B_SKIP_MESSAGE;
				} else if ((ch == B_PAGE_UP || ch == B_PAGE_DOWN) && fView->Window()) {
					BMessage sw('swdt'); sw.AddInt32("delta", ch == B_PAGE_DOWN ? 1 : -1);
					fView->Window()->PostMessage(&sw);
					return B_SKIP_MESSAGE;
				} else if (ch == '+' || ch == '=' || ch == '-') {
					range sr = fView->SelectionRange();
					bool fullCol = (sr.top == 1 && sr.bottom >= kRowCount && sr.right < kColCount);
					bool fullRow = (sr.left == 1 && sr.right >= kColCount && sr.bottom < kRowCount);
					bool colMode = fullCol || (!fullRow && ((mods & B_SHIFT_KEY) != 0));
					if (ch == '-') { if (colMode) fView->DeleteColumns(); else fView->DeleteRows(); }
					else { if (colMode) fView->InsertColumns(); else fView->InsertRows(); }
					return B_SKIP_MESSAGE;
				}
			}
		}
		return B_DISPATCH_MESSAGE;
	}
private:
	SheetView* fView;
};

void SheetView::AttachedToWindow()
{
	BView::AttachedToWindow();
	if (Window()) Window()->AddCommonFilter(new SheetNavKeyFilter(this));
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
	BView::ScrollTo(where);

	if (fColHeaderView) fColHeaderView->Invalidate();
	if (fRowHeaderView) fRowHeaderView->Invalidate();
	if (Window()) {
		if (BView* ft = Window()->FindView("frozenTop")) if (!ft->IsHidden()) ft->Invalidate();
		if (BView* fl = Window()->FindView("frozenLeft")) if (!fl->IsHidden()) fl->Invalidate();
	}
}

// Frame() copre l'intero intervallo virtuale del motore
// (kColCount/kRowCount in Config/Constants.h) fin dalla costruzione
// (vedi FullCanvasFrame()), non i limiti reali dei dati inseriti --
// coerente con un foglio di calcolo vero, dove si puo' sempre
// scorrere oltre l'ultima cella con contenuto.
BRect SheetView::FullCanvasFrame()
{
	return BRect(0, 0, kHeaderWidth + kColCount * kColWidth - 1, kHeaderHeight + kRowCount * kRowHeight - 1);
}

void SheetView::FixupScrollBars()
{
	BScrollBar* hsb = ScrollBar(B_HORIZONTAL);
	BScrollBar* vsb = ScrollBar(B_VERTICAL);
	if (!hsb || !vsb)
		return;

	float totalWidth = ((fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) + fColOffsets[kColCount]);
	float totalHeight = ((fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) + fRowOffsets[kRowCount]);

	// Bounds() riflette sempre la dimensione piena del Frame() (vedi
	// sopra), non la porzione effettivamente visibile: la vera area
	// visibile e' quella del genitore (la BScrollView stessa).
	BRect viewport = Parent() ? Parent()->Bounds() : Bounds();

	// Posizione/dimensione delle due barre: MAI competenza di questa
	// funzione. Sono view indipendenti (MainWindow::fVScrollBar/
	// fHScrollBar), fratelli di "scroll" nel layout della finestra,
	// non figlie automatiche di una BScrollView -- BLayoutBuilder le
	// sistema da solo (vedi MainWindow::MainWindow per il perche' di
	// questa scelta: le barre automatiche di BScrollView si
	// posizionano in base al Frame() del bersaglio, l'intero canvas
	// virtuale di questa stessa SheetView, mai in base alla vera area
	// visibile -- bug reale segnalato dall'utente, "non si vedono le
	// barre di scorrimento"). Qui resta solo l'intervallo/proporzione
	// di scorrimento, sempre legato alla vera area visibile
	// (viewport, calcolata sopra).
	float maxH = totalWidth - viewport.Width();
	if (maxH < 0)
		maxH = 0;
	hsb->SetRange(0, maxH);
	hsb->SetProportion(viewport.Width() / totalWidth);
	hsb->SetSteps(kColWidth, viewport.Width());

	float maxV = totalHeight - viewport.Height();
	if (maxV < 0)
		maxV = 0;
	vsb->SetRange(0, maxV);
	vsb->SetProportion(viewport.Height() / totalHeight);
	vsb->SetSteps(kRowHeight, viewport.Height());
}

void SheetView::RebuildColumnOffsets()
{
	fColOffsets.resize(kColCount + 1);
	fColOffsets[0] = 0;
	for (int i = 0; i < kColCount; i++)
		fColOffsets[i + 1] = fColOffsets[i] + (((i < (int)fColHidden.size() && fColHidden[i]) || i < fFrozenCols) ? 0.0f : roundf(fColWidths[i] * fZoom));
}

void SheetView::SetColumnWidths(const std::vector<std::pair<int, float> >& widths)
{
	fColWidths.assign(kColCount, kColWidth);
	for (size_t i = 0; i < widths.size(); i++)
	{
		int col = widths[i].first;
		if (col < 1 || col > kColCount)
			continue;
		float w = widths[i].second;
		if (w < kMinColWidth)
			w = kMinColWidth;
		fColWidths[col - 1] = w;
	}
	RebuildColumnOffsets();
	UpdateCanvasSize();
	Invalidate();
	if (fColHeaderView) fColHeaderView->Invalidate();
}

void SheetView::SetPageBreaks(bool show, float pageW, float pageH)
{
	fShowPageBreaks = show;
	if (show && pageW > 20.0f && !fColOffsets.empty()) {
		int c = ColumnAtX(pageW);
		float l = fColOffsets[c - 1], r = fColOffsets[c];
		pageW = (fabs(pageW - l) < fabs(pageW - r) && l >= 40.0f) ? l : r;
	}
	if (show && pageH > 20.0f && !fRowOffsets.empty()) {
		int row = RowAtY(pageH);
		float t = fRowOffsets[row - 1], b = fRowOffsets[row];
		pageH = (fabs(pageH - t) < fabs(pageH - b) && t >= 24.0f) ? t : b;
	}
	fPageBreakW = pageW;
	fPageBreakH = pageH;
	Invalidate();
}

void SheetView::SetShowGrid(bool show)
{
	fShowGrid = show;
	Invalidate();
}

float SheetView::TitleRowsHeight(int first, int last) const
{
	if (first < 1 || last < first || first > kRowCount)
		return 0;
	if (last > kRowCount)
		last = kRowCount;
	float total = 0;
	for (int row = first; row <= last; row++)
	{
		if (!fRowHidden[row - 1])
			total += fRowHeights[row - 1];
	}
	return total;
}

float SheetView::TitleColsWidth(int first, int last) const
{
	if (first < 1 || last < first || first > kColCount)
		return 0;
	if (last > kColCount)
		last = kColCount;
	float total = 0;
	for (int col = first; col <= last; col++)
		total += fColWidths[col - 1];
	return total;
}

void SheetView::SetFreezePanes(int rows, int cols)
{
	if (rows < 0)
		rows = 0;
	if (rows > kRowCount - 1)
		rows = kRowCount - 1;
	if (cols < 0)
		cols = 0;
	if (cols > kColCount - 1)
		cols = kColCount - 1;

	fFrozenRows = rows;
	fFrozenCols = cols;
	RebuildRowOffsets();
	RebuildColumnOffsets();
	UpdateCanvasSize();
	FixupScrollBars();
	if (Window()) {
		float fh = 0.0f;
		for (int r = 0; r < fFrozenRows; r++) if (!fRowHidden[r]) fh += roundf(fRowHeights[r] * fZoom);
		float fw = 0.0f;
		for (int c = 0; c < fFrozenCols; c++) if (!fColHidden[c]) fw += roundf(fColWidths[c] * fZoom);
		float leftTotal = 48.0f + fw;
		if (BView* ch0 = Window()->FindView("cornerHeader")) {
			ch0->SetExplicitMinSize(BSize(leftTotal, 20)); ch0->SetExplicitMaxSize(BSize(leftTotal, 20));
		}
		if (BView* fc = Window()->FindView("frozenCorner")) {
			fc->SetExplicitMinSize(BSize(leftTotal, fh)); fc->SetExplicitMaxSize(BSize(leftTotal, fh));
			fc->Invalidate();
		}
		if (BView* ft = Window()->FindView("frozenTop")) {
			ft->SetExplicitMinSize(BSize(0, fh)); ft->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, fh));
			ft->Invalidate();
		}
		if (BView* fl = Window()->FindView("frozenLeft")) {
			fl->SetExplicitMinSize(BSize(fw, 0)); fl->SetExplicitMaxSize(BSize(fw, B_SIZE_UNLIMITED));
			fl->Invalidate();
		}
	}
	if (fSelection.h <= fFrozenCols || fSelection.v <= fFrozenRows || fAnchor.h <= fFrozenCols || fAnchor.v <= fFrozenRows) {
		cell safe(std::max(fFrozenCols + 1, (int)fSelection.h), std::max(fFrozenRows + 1, (int)fSelection.v));
		fSelection = safe;
		fAnchor = safe;
		NotifySelectionChanged();
	}
	if (fColHeaderView) fColHeaderView->Invalidate();
	if (fRowHeaderView) fRowHeaderView->Invalidate();
	Invalidate(Bounds());
	if (Window()) Window()->UpdateIfNeeded();
}

void SheetView::ToggleFreezePanes()
{
	if (HasFreezePanes())
		SetFreezePanes(0, 0);
	else
		SetFreezePanes(fSelection.v - 1, fSelection.h - 1);
}

void SheetView::ToggleShowFormulas()
{
	fShowFormulas = !fShowFormulas;
	Invalidate();
}

std::vector<std::pair<int, float> > SheetView::CustomColumnWidths() const
{
	std::vector<std::pair<int, float> > result;
	for (int i = 0; i < kColCount; i++)
	{
		if (fColWidths[i] != kColWidth)
			result.push_back(std::make_pair(i + 1, fColWidths[i]));
	}
	return result;
}

float SheetView::ColumnWidth(int col) const
{
	if (col < 1 || col > kColCount)
		return 0.0f;
	return fColWidths[col - 1];
}

// Stessa logica di clamp del trascinamento manuale del bordo colonna
// (vedi MouseMoved piu' sotto), ma per una singola colonna data
// direttamente, senza bisogno di un trascinamento del mouse.
void SheetView::SetSingleColumnWidth(int col, float width)
{
	if (col < 1 || col > kColCount)
		return;
	if (width < kMinColWidth)
		width = kMinColWidth;
	fColWidths[col - 1] = width;
	RebuildColumnOffsets();
	UpdateCanvasSize();
	Invalidate();
	if (fColHeaderView) fColHeaderView->Invalidate();
}

void SheetView::SetRowHeights(const std::vector<std::pair<int, float> >& heights)
{
	fRowHeights.assign(kRowCount, kRowHeight);
	for (size_t i = 0; i < heights.size(); i++)
	{
		int row = heights[i].first;
		if (row < 1 || row > kRowCount)
			continue;
		float h = heights[i].second;
		if (h < kMinRowHeight)
			h = kMinRowHeight;
		fRowHeights[row - 1] = h;
	}
	RebuildRowOffsets();
	UpdateCanvasSize();
	Invalidate();
	if (fRowHeaderView) fRowHeaderView->Invalidate();
}

std::vector<std::pair<int, float> > SheetView::CustomRowHeights() const
{
	std::vector<std::pair<int, float> > result;
	for (int i = 0; i < kRowCount; i++)
	{
		if (fRowHeights[i] != kRowHeight)
			result.push_back(std::make_pair(i + 1, fRowHeights[i]));
	}
	return result;
}

void SheetView::SetHiddenRows(const std::vector<int>& rows)
{
	fRowHidden.assign(kRowCount, false);
	for (size_t i = 0; i < rows.size(); i++)
	{
		int row = rows[i];
		if (row >= 1 && row <= kRowCount)
			fRowHidden[row - 1] = true;
	}
	RebuildRowOffsets();
	UpdateCanvasSize();
	Invalidate();
	if (fRowHeaderView) fRowHeaderView->Invalidate();
}

std::vector<int> SheetView::HiddenRows() const
{
	std::vector<int> result;
	for (int i = 0; i < kRowCount; i++)
		if (fRowHidden[i])
			result.push_back(i + 1);
	return result;
}

bool SheetView::IsRowHidden(int row) const
{
	if (row < 1 || row > kRowCount)
		return false;
	return fRowHidden[row - 1];
}

BRect SheetView::AutoFilterArrowRect(int col) const
{
	BRect r = CellRect(cell(col, fAutoFilterRange.top));
	return BRect(r.right - 12, r.bottom - 10, r.right - 4, r.bottom - 4);
}

BRect SheetView::ValidationArrowRect(cell c) const
{
	BRect r = CellRect(c);
	return BRect(r.right - 14, r.top + 2, r.right - 2, r.bottom - 2);
}

void SheetView::SetAutoFilter(range headerRange)
{
	fHasAutoFilter = true;
	fAutoFilterRange = headerRange;
	if (fHasPreSortSnap && fAutoFilterSortCol != -1) {
		ApplySnapshot(fPreSortSnap);
		fHasPreSortSnap = false;
	}
	fFilterHiddenValues.clear(); fFilterCondState.clear(); fAutoFilterSortCol = -1; Invalidate(); if (fColHeaderView) fColHeaderView->Invalidate();
}

void SheetView::HideSelectedColumns()
{
	range sel = SelectionRange();
	for (int c = sel.left; c <= sel.right; c++) fColHidden[c - 1] = true;
	RebuildColumnOffsets(); UpdateCanvasSize(); Invalidate();
	if (fColHeaderView) fColHeaderView->Invalidate();
}

void SheetView::UnhideColumnsAroundSelection()
{
	range sel = SelectionRange();
	bool anyLocal = false;
	int l = std::max(1, sel.left - 1), r = std::min((int)kColCount, sel.right + 1);
	for (int c = l; c <= r; c++) if (fColHidden[c - 1]) { fColHidden[c - 1] = false; anyLocal = true; }
	if (!anyLocal) std::fill(fColHidden.begin(), fColHidden.end(), false);
	RebuildColumnOffsets(); UpdateCanvasSize(); Invalidate();
	if (fColHeaderView) fColHeaderView->Invalidate();
}

void SheetView::HideSelectedRows()
{
	range sel = SelectionRange();
	for (int r = sel.top; r <= sel.bottom; r++) fRowHidden[r - 1] = true;
	RebuildRowOffsets(); UpdateCanvasSize(); Invalidate();
	if (fRowHeaderView) fRowHeaderView->Invalidate();
}

void SheetView::UnhideRowsAroundSelection()
{
	range sel = SelectionRange();
	bool anyLocal = false;
	int t = std::max(1, sel.top - 1), b = std::min((int)kRowCount, sel.bottom + 1);
	for (int r = t; r <= b; r++) if (fRowHidden[r - 1]) { fRowHidden[r - 1] = false; anyLocal = true; }
	if (!anyLocal) std::fill(fRowHidden.begin(), fRowHidden.end(), false);
	RebuildRowOffsets(); UpdateCanvasSize(); Invalidate();
	if (fRowHeaderView) fRowHeaderView->Invalidate();
}

void SheetView::SaveAutoFilterUndoState()
{
	UndoSnapshot snap;
	snap.isAutoFilterSnapshot = true;
	snap.afHasBefore = fHasAutoFilter;
	snap.afRangeBefore = fAutoFilterRange;
	snap.afHiddenBefore = fFilterHiddenValues;
	snap.afCondBefore = fFilterCondState;
	snap.afSortColBefore = fAutoFilterSortCol;
	snap.afSortAscBefore = fAutoFilterSortAsc;
	snap.afRowHiddenBefore = fRowHidden;
	fUndoStack.push_back(snap);
	if (fSavedUndoDepth > (int)fUndoStack.size()) fSavedUndoDepth = -1;
	fRedoStack.clear();
	NotifyDocumentChanged();
}

void SheetView::SaveGroupUndoState()
{
	UndoSnapshot snap;
	snap.isGroupSnapshot = true;
	snap.rowGroupsBefore = fRowGroups;
	snap.colGroupsBefore = fColGroups;
	snap.rowHiddenBefore = fRowHidden;
	snap.colHiddenBefore = fColHidden;
	fUndoStack.push_back(snap);
	if (fSavedUndoDepth > (int)fUndoStack.size()) fSavedUndoDepth = -1;
	fRedoStack.clear();
	NotifyDocumentChanged();
}

bool SheetView::CanGroupSelectedRows() const {
	range sel = SelectionRange();
	if (sel.bottom <= sel.top) return false;
	for (size_t i = 0; i < fRowGroups.size(); i++)
		if (fRowGroups[i].bottom >= sel.top && fRowGroups[i].top <= sel.bottom) return false;
	return true;
}
bool SheetView::CanUngroupSelectedRows() const {
	range sel = SelectionRange();
	for (size_t i = 0; i < fRowGroups.size(); i++)
		if (fRowGroups[i].bottom >= sel.top && fRowGroups[i].top <= sel.bottom) return true;
	return false;
}
bool SheetView::CanGroupSelectedCols() const {
	range sel = SelectionRange();
	if (sel.right <= sel.left) return false;
	for (size_t i = 0; i < fColGroups.size(); i++)
		if (fColGroups[i].right >= sel.left && fColGroups[i].left <= sel.right) return false;
	return true;
}
bool SheetView::CanUngroupSelectedCols() const {
	range sel = SelectionRange();
	for (size_t i = 0; i < fColGroups.size(); i++)
		if (fColGroups[i].right >= sel.left && fColGroups[i].left <= sel.right) return true;
	return false;
}

void SheetView::GroupSelectedColumns()
{
	range sel = SelectionRange();
	SaveGroupUndoState();
	if (sel.right <= sel.left) return;
	for (size_t i = 0; i < fColGroups.size(); i++)
		if (fColGroups[i].left == sel.left && fColGroups[i].right == sel.right) return;
	ColGroup g = { sel.left, sel.right, false };
	fColGroups.push_back(g);
	std::sort(fColGroups.begin(), fColGroups.end(), [](const ColGroup& a, const ColGroup& b) { return a.left < b.left; });
	Invalidate();
	if (fColHeaderView) fColHeaderView->Invalidate();
}

void SheetView::UngroupSelectedColumns()
{
	range sel = SelectionRange();
	SaveGroupUndoState();
	for (int i = (int)fColGroups.size() - 1; i >= 0; i--) {
		if (fColGroups[i].right >= sel.left && fColGroups[i].left <= sel.right) {
			for (int c = fColGroups[i].left; c <= fColGroups[i].right; c++) fColHidden[c - 1] = false;
			fColGroups.erase(fColGroups.begin() + i);
		}
	}
	RebuildColumnOffsets(); UpdateCanvasSize(); FixupScrollBars(); Invalidate();
	if (fColHeaderView) fColHeaderView->Invalidate();
}

void SheetView::ToggleColGroup(int idx)
{
	if (idx < 0 || idx >= (int)fColGroups.size()) return;
	fColGroups[idx].collapsed = !fColGroups[idx].collapsed;
	fColHidden[fColGroups[idx].left - 1] = false;
	for (int c = fColGroups[idx].left + 1; c <= fColGroups[idx].right; c++)
		fColHidden[c - 1] = fColGroups[idx].collapsed;
	RebuildColumnOffsets(); UpdateCanvasSize(); FixupScrollBars();
	float grpLeftX = fColOffsets[fColGroups[idx].left - 1];
	if (grpLeftX < Bounds().left) ScrollTo(BPoint(grpLeftX, Bounds().top));
	SetSelection(cell(fColGroups[idx].left, fSelection.v));
	Invalidate();
	if (fColHeaderView) fColHeaderView->Invalidate();
}

void SheetView::GroupSelectedRows()
{
	range sel = SelectionRange();
	SaveGroupUndoState();
	if (sel.bottom <= sel.top) return;
	for (size_t i = 0; i < fRowGroups.size(); i++)
		if (fRowGroups[i].top == sel.top && fRowGroups[i].bottom == sel.bottom) return;
	RowGroup g = { sel.top, sel.bottom, false };
	fRowGroups.push_back(g);
	std::sort(fRowGroups.begin(), fRowGroups.end(), [](const RowGroup& a, const RowGroup& b) { return a.top < b.top; });
	Invalidate();
	if (fRowHeaderView) fRowHeaderView->Invalidate();
}

void SheetView::UngroupSelectedRows()
{
	range sel = SelectionRange();
	SaveGroupUndoState();
	for (int i = (int)fRowGroups.size() - 1; i >= 0; i--) {
		if (fRowGroups[i].bottom >= sel.top && fRowGroups[i].top <= sel.bottom) {
			for (int r = fRowGroups[i].top; r <= fRowGroups[i].bottom; r++) fRowHidden[r - 1] = false;
			fRowGroups.erase(fRowGroups.begin() + i);
		}
	}
	RebuildRowOffsets(); UpdateCanvasSize(); FixupScrollBars(); Invalidate();
	if (fRowHeaderView) fRowHeaderView->Invalidate();
}

void SheetView::ToggleRowGroup(int idx)
{
	if (idx < 0 || idx >= (int)fRowGroups.size()) return;
	fRowGroups[idx].collapsed = !fRowGroups[idx].collapsed;
	fRowHidden[fRowGroups[idx].top - 1] = false;
	for (int r = fRowGroups[idx].top + 1; r <= fRowGroups[idx].bottom; r++)
		fRowHidden[r - 1] = fRowGroups[idx].collapsed;
	RebuildRowOffsets(); UpdateCanvasSize(); FixupScrollBars();
	float grpTopY = fRowOffsets[fRowGroups[idx].top - 1];
	if (grpTopY < Bounds().top) ScrollTo(BPoint(Bounds().left, grpTopY));
	SetSelection(cell(fSelection.h, fRowGroups[idx].top));
	Invalidate();
	if (fRowHeaderView) fRowHeaderView->Invalidate();
}

void SheetView::ClearAutoFilter()
{
	fHasAutoFilter = false;
	fFilterHiddenValues.clear();
	std::fill(fRowHidden.begin(), fRowHidden.end(), false);
	RebuildRowOffsets();
	UpdateCanvasSize();
	Invalidate();
}

int SheetView::AutoFilterDataBottom() const
{
	if (!fDoc)
		return fAutoFilterRange.top;
	range bounds;
	fDoc->GetBounds(bounds);
	int bottom = bounds.bottom;
	if (bottom < fAutoFilterRange.top)
		bottom = fAutoFilterRange.top;
	if (bottom > kRowCount)
		bottom = kRowCount;
	return bottom;
}

std::vector<BString> SheetView::UniqueColumnValues(int col) const
{
	std::vector<BString> result;
	if (!fHasAutoFilter || !fDoc || col < fAutoFilterRange.left || col > fAutoFilterRange.right)
		return result;

	int bottom = AutoFilterDataBottom();
	for (int row = fAutoFilterRange.top + 1; row <= bottom; row++)
	{
		char text[4096];
		fDoc->GetCellResult(cell(col, row), text, sizeof(text), true);
		BString value(text);

		bool found = false;
		for (size_t i = 0; i < result.size(); i++)
		{
			if (result[i] == value)
			{
				found = true;
				break;
			}
		}
		if (!found)
			result.push_back(value);
	}
	return result;
}

bool SheetView::IsColumnValueVisible(int col, const BString& value) const
{
	std::map<int, std::vector<BString> >::const_iterator it = fFilterHiddenValues.find(col);
	if (it == fFilterHiddenValues.end())
		return true;
	for (size_t i = 0; i < it->second.size(); i++)
	{
		if (it->second[i] == value)
			return false;
	}
	return true;
}

void SheetView::SetColumnValueHidden(int col, const BString& value, bool hidden)
{
	std::vector<BString>& hiddenValues = fFilterHiddenValues[col];

	int existingIndex = -1;
	for (size_t i = 0; i < hiddenValues.size(); i++)
	{
		if (hiddenValues[i] == value)
		{
			existingIndex = (int)i;
			break;
		}
	}

	if (hidden && existingIndex < 0)
		hiddenValues.push_back(value);
	else if (!hidden && existingIndex >= 0)
		hiddenValues.erase(hiddenValues.begin() + existingIndex);

	RecomputeAutoFilterVisibility();
}

void SheetView::ClearColumnFilters()
{
	if (fHasPreSortSnap && fAutoFilterSortCol != -1) {
		ApplySnapshot(fPreSortSnap);
		fHasPreSortSnap = false;
	}
	fFilterHiddenValues.clear(); fFilterCondState.clear(); fAutoFilterSortCol = -1; RecomputeAutoFilterVisibility();
}

// Ripassa ogni riga dei dati filtrati e decide se va nascosta in base
// a TUTTI i criteri per colonna attivi contemporaneamente (AND fra
// colonne, come Excel vero: una riga resta nascosta se anche una sola
// colonna filtrata la esclude) -- richiamata dopo OGNI cambio di
// criterio invece di limitarsi alle sole righe toccate, altrimenti un
// criterio su una seconda colonna non potrebbe mai "aggiungersi" a
// quello gia' attivo su un'altra senza ricalcolare da zero.
void SheetView::RecomputeAutoFilterVisibility()
{
	if (!fHasAutoFilter || !fDoc)
		return;

	int bottom = AutoFilterDataBottom();
	for (int row = fAutoFilterRange.top + 1; row <= bottom; row++)
	{
		bool hide = false;
		for (std::map<int, std::vector<BString> >::const_iterator it = fFilterHiddenValues.begin();
			it != fFilterHiddenValues.end() && !hide; ++it)
		{
			if (it->second.empty())
				continue;
			char text[4096];
			fDoc->GetCellResult(cell(it->first, row), text, sizeof(text), true);
			BString value(text);
			for (size_t i = 0; i < it->second.size(); i++)
			{
				if (it->second[i] == value)
				{
					hide = true;
					break;
				}
			}
		}
		fRowHidden[row - 1] = hide;
	}
	RebuildRowOffsets();
	UpdateCanvasSize();
	Invalidate();
	if (fColHeaderView) fColHeaderView->Invalidate();
	if (fRowHeaderView) fRowHeaderView->Invalidate();
	}

void SheetView::ShowAutoFilterMenu(int col, BPoint screenAnchor)
{
	std::map<std::string, int> freq;
	std::vector<BString> values;
	if (fHasAutoFilter && fDoc && col >= fAutoFilterRange.left && col <= fAutoFilterRange.right) {
		int bottom = AutoFilterDataBottom();
		for (int row = fAutoFilterRange.top + 1; row <= bottom; row++) {
			char text[4096]; fDoc->GetCellResult(cell(col, row), text, sizeof(text), true);
			std::string key(text);
			if (freq.find(key) == freq.end()) values.push_back(BString(text));
			freq[key]++;
		}
	}
	std::sort(values.begin(), values.end(), [](const BString& a, const BString& b) {
		return strcasecmp(a.String(), b.String()) < 0;
	});
	std::vector<bool> visFlags(values.size(), true);
	std::vector<int> counts(values.size(), 1);
	for (size_t i = 0; i < values.size(); i++) {
		visFlags[i] = IsColumnValueVisible(col, values[i]);
		counts[i] = freq[std::string(values[i].String())];
	}

	ConvertToScreen(&screenAnchor);
	int sOp = fFilterCondState.count(col) ? fFilterCondState[col].first : 0;
	const char* sVal = fFilterCondState.count(col) ? fFilterCondState[col].second.String() : "";
	bool wasSameOpen = fAutoFilterWin.IsValid() && fAutoFilterWinCol == col;
	if (fAutoFilterWin.IsValid()) { fAutoFilterWin.SendMessage(B_QUIT_REQUESTED); fAutoFilterWin = BMessenger(); fAutoFilterWinCol = -1; }
	if (wasSameOpen) return;
	int sDir = (fAutoFilterSortCol == col) ? (fAutoFilterSortAsc ? 1 : -1) : 0;
	AutoFilterWindow* win = new AutoFilterWindow(BMessenger(this), col, values, visFlags, counts, sOp, sVal, sDir);
	fAutoFilterWin = BMessenger(win);
	fAutoFilterWinCol = col;
	BRect scr = Window() ? Window()->Frame() : BRect(0, 0, 1024, 768);
	float wx = std::max(scr.left + 8.0f, std::min(screenAnchor.x - 10.0f, scr.right - 275.0f));
	float wy = std::max(scr.top + 24.0f, std::min(screenAnchor.y + 8.0f, scr.bottom - 390.0f));
	win->MoveTo(wx, wy);
	win->Show();
}

void SheetView::ShowValidationMenu(cell c, BPoint screenAnchor)
{
	if (!fDoc)
		return;
	ValidationRule rule = fDoc->GetValidation(c);
	if (rule.type != eListValidation)
		return;

	// Stesso schema di split di MainWindow::ValidateCellValue (virgola
	// come separatore, spazi ai bordi scartati).
	std::vector<BString> values;
	BString candidates(rule.list.c_str());
	int32 start = 0;
	while (start <= candidates.Length())
	{
		int32 comma = candidates.FindFirst(',', start);
		BString piece;
		if (comma < 0)
		{
			candidates.CopyInto(piece, start, candidates.Length() - start);
			start = candidates.Length() + 1;
		}
		else
		{
			candidates.CopyInto(piece, start, comma - start);
			start = comma + 1;
		}
		piece.Trim();
		if (piece.Length() > 0)
			values.push_back(piece);
	}
	if (values.empty())
		return;

	BPopUpMenu menu("validationList");
	for (size_t i = 0; i < values.size(); i++)
		menu.AddItem(new BMenuItem(values[i].String(), NULL));

	ConvertToScreen(&screenAnchor);
	BMenuItem* chosen = menu.Go(screenAnchor, false, false, false);
	if (!chosen)
		return;

	// Scrive direttamente il valore scelto, senza passare da un vero
	// editor a schermo -- gia' convalidato per costruzione (viene
	// dalla stessa lista), TryToParseString non ha bisogno di nessun
	// controllo aggiuntivo qui.
	SaveUndoState(c);
	try
	{
		TryToParseString(chosen->Label(), c, fDoc, true);
	}
	catch (...)
	{
	}
	RecalculateOwningWorkbook(&c);
	NotifyDocumentChanged();
	Invalidate(CellRect(c));
}

class CtxIconItem : public BMenuItem {
public:
	CtxIconItem(const char* l, BMessage* m, const IconData& ic) : BMenuItem(l, m), fIc(IconCatalog::Render(ic)) {}
	CtxIconItem(BMenu* sub, const IconData& ic) : BMenuItem(sub), fIc(IconCatalog::Render(ic)) {}
	virtual ~CtxIconItem() { delete fIc; }
protected:
	virtual void GetContentSize(float* w, float* h) { BMenuItem::GetContentSize(w, h); if (w) *w += 22.0f; if (h && *h < 18.0f) *h = 18.0f; }
	virtual void DrawContent() {
		if (Menu() && fIc) {
			BPoint p = ContentLocation(); BRect f = Frame();
			Menu()->SetDrawingMode(B_OP_ALPHA); Menu()->DrawBitmap(fIc, BPoint(p.x, f.top + (f.Height() - 16.0f) * 0.5f));
			Menu()->SetDrawingMode(B_OP_COPY); Menu()->MovePenTo(p.x + 22.0f, p.y);
		}
		BMenuItem::DrawContent();
	}
private: BBitmap* fIc;
};

void SheetView::ShowCellContextMenu(cell target, BPoint screenAnchor)
{
	MainWindow* win = dynamic_cast<MainWindow*>(Window());
	if (!win)
		return;

	// Clic fuori dalla selezione corrente: si sposta su questa sola
	// cella, come un clic sinistro normale. Clic DENTRO la selezione
	// corrente (anche multi-cella): la selezione resta invariata, come
	// in Excel/LibreOffice Calc -- cosi' si puo' tagliare/copiare/
	// cancellare/ordinare un intero intervallo col tasto destro senza
	// doverlo riselezionare prima.
	range sel = SelectionRange();
	bool inside = target.h >= sel.left && target.h <= sel.right
		&& target.v >= sel.top && target.v <= sel.bottom;
	if (!inside)
		SetSelection(target);

	bool hasComment = !win->CellComment(target.v, target.h).IsEmpty();

	BPopUpMenu menu("cellContext");

	BMenuItem* cutItem = new CtxIconItem(B_TRANSLATE("Taglia"), NULL, kIconCut);
	menu.AddItem(cutItem);
	BMenuItem* copyItem = new CtxIconItem(B_TRANSLATE("Copia"), NULL, kIconCopy);
	menu.AddItem(copyItem);
	BMenuItem* pasteItem = new CtxIconItem(B_TRANSLATE("Incolla"), NULL, kIconPaste);
	menu.AddItem(pasteItem);
	BMenuItem* pasteSpecItem = new CtxIconItem(B_TRANSLATE("Incolla speciale" B_UTF8_ELLIPSIS), NULL, kIconPaste);
	menu.AddItem(pasteSpecItem);
	BMenuItem* pasteCsvItem = new CtxIconItem(B_TRANSLATE("Incolla CSV da appunti" B_UTF8_ELLIPSIS), NULL, kIconPaste);
	menu.AddItem(pasteCsvItem);
	bool hasClipText = false;
	if (be_clipboard->Lock()) {
		const void* cd = NULL; ssize_t cl = 0;
		hasClipText = (be_clipboard->Data() && be_clipboard->Data()->FindData("text/plain", B_MIME_TYPE, &cd, &cl) == B_OK && cl > 0 && ((const char*)cd)[0] != '\0');
		be_clipboard->Unlock();
	}
	pasteItem->SetEnabled(hasClipText);
	pasteSpecItem->SetEnabled(hasClipText);
	pasteCsvItem->SetEnabled(hasClipText);
	menu.AddSeparatorItem();
	BMenu* clrSub = new BMenu(B_TRANSLATE("Cancella"));
	BMenuItem* clearItem = new CtxIconItem(B_TRANSLATE("Contenuto"), NULL, kIconDelete);
	BMenuItem* clearFmtItem = new CtxIconItem(B_TRANSLATE("Formattazione"), NULL, kIconHighlight);
	BMenuItem* clearComItem = new CtxIconItem(B_TRANSLATE("Commenti e collegamenti"), NULL, kIconComment);
	BMenuItem* clearAllItem = new CtxIconItem(B_TRANSLATE("Tutto"), NULL, kIconDelete);
	clrSub->AddItem(clearItem); clrSub->AddItem(clearFmtItem); clrSub->AddItem(clearComItem);
	clrSub->AddSeparatorItem(); clrSub->AddItem(clearAllItem);
	menu.AddItem(new CtxIconItem(clrSub, kIconDelete));
	menu.AddSeparatorItem();
	BMenuItem* sortAscItem = new CtxIconItem(B_TRANSLATE("Ordina crescente"), NULL, kIconSortAscending);
	menu.AddItem(sortAscItem);
	BMenuItem* sortDescItem = new CtxIconItem(B_TRANSLATE("Ordina decrescente"), NULL, kIconSortDescending);
	menu.AddItem(sortDescItem);
	bool multiRowSel = (SelectionRange().bottom > SelectionRange().top);
	sortAscItem->SetEnabled(multiRowSel);
	sortDescItem->SetEnabled(multiRowSel);
	menu.AddSeparatorItem();

	// "Formato celle" e' un sottomenu che raggruppa voci gia' esistenti
	// (barra dei menu/toolbar) invece di un vero dialogo unificato "come
	// Excel" -- questa app non ne ha uno, ogni aspetto (grassetto,
	// colore, bordo, allineamento...) e' gia' la sua azione a se'
	// stante, quindi il sottomenu si limita a raccoglierle nello stesso
	// posto invece di duplicarne la logica.
	BMenuItem* fmtDlgItem = new CtxIconItem(B_TRANSLATE("Formato celle" B_UTF8_ELLIPSIS), NULL, kIconHighlight);
	menu.AddItem(fmtDlgItem);
	BMenuItem* afCtxItem = new CtxIconItem(B_TRANSLATE("Filtro automatico"), NULL, kIconFilter);
	afCtxItem->SetMarked(fHasAutoFilter);
	menu.AddItem(afCtxItem);
	menu.AddSeparatorItem();

	BMenuItem* commentItem = new CtxIconItem(hasComment
		? B_TRANSLATE("Modifica commento" B_UTF8_ELLIPSIS)
		: B_TRANSLATE("Commento cella" B_UTF8_ELLIPSIS), NULL, kIconComment);
	menu.AddItem(commentItem);
	BMenuItem* removeCommentItem = NULL;
	if (hasComment)
	{
		removeCommentItem = new CtxIconItem(B_TRANSLATE("Rimuovi commento"), NULL, kIconDelete);
		menu.AddItem(removeCommentItem);
	}

	ConvertToScreen(&screenAnchor);
	BMenuItem* chosen = menu.Go(screenAnchor, false, false, false);
	if (!chosen)
		return;

	if (chosen == cutItem)
		win->CopySelection(true);
	else if (chosen == copyItem)
		win->CopySelection(false);
	else if (chosen == pasteItem)
		win->PasteSelection();
	else if (chosen == pasteSpecItem)
		win->PostMessage('shps');
	else if (chosen == pasteCsvItem)
		win->PostMessage('pscv');
	else if (chosen == clearItem)
		ClearSelection();
	else if (chosen == clearFmtItem)
		win->PostMessage('clrf');
	else if (chosen == clearComItem)
		win->PostMessage('clrc');
	else if (chosen == clearAllItem)
		win->PostMessage('clra');
	else if (chosen == sortAscItem)
		SortSelection(true);
	else if (chosen == sortDescItem)
		SortSelection(false);
	else if (chosen == fmtDlgItem)
		win->PostMessage('shfc');
	else if (chosen == afCtxItem)
		win->PostMessage('tgaf');
	else if (chosen == commentItem)
		win->ShowCommentWindow(target.v, target.h);
	else if (chosen == removeCommentItem)
		win->RemoveCellComment(target.v, target.h);
}

void SheetView::ShowColumnHeaderContextMenu(int clickedCol, BPoint screenAnchor)
{
	range sel = SelectionRange();
	if (clickedCol < sel.left || clickedCol > sel.right) {
		SetSelection(cell(clickedCol, kRowCount));
		ExtendSelection(cell(clickedCol, 1));
		sel = SelectionRange();
	}
	bool anyHidden = false;
	for (size_t i = 0; i < fColHidden.size(); i++) if (fColHidden[i]) { anyHidden = true; break; }

	BPopUpMenu menu("columnHeader");
	BMenuItem* insBefore = new CtxIconItem(B_TRANSLATE("Inserisci colonne prima"), NULL, kIconInsertCol);
	BMenuItem* insAfter = new CtxIconItem(B_TRANSLATE("Inserisci colonne dopo"), NULL, kIconInsertCol);
	BMenuItem* delCol = new CtxIconItem(B_TRANSLATE("Elimina colonna"), NULL, kIconDelete);
	BMenuItem* hideCol = new CtxIconItem(B_TRANSLATE("Nascondi colonne"), NULL, kIconDelete);
	BMenuItem* unhideCol = new CtxIconItem(B_TRANSLATE("Mostra colonne nascoste"), NULL, kIconInsertCol);
	unhideCol->SetEnabled(anyHidden);
	menu.AddItem(insBefore); menu.AddItem(insAfter); menu.AddItem(delCol);
	menu.AddSeparatorItem();
	menu.AddItem(hideCol); menu.AddItem(unhideCol);
	menu.AddSeparatorItem();
	BMenuItem* grpCol = new CtxIconItem(B_TRANSLATE("Raggruppa colonne"), NULL, kIconGroup);
	grpCol->SetEnabled(CanGroupSelectedCols());
	BMenuItem* ugrpCol = new CtxIconItem(B_TRANSLATE("Separa colonne"), NULL, kIconUngroup);
	ugrpCol->SetEnabled(CanUngroupSelectedCols());
	menu.AddItem(grpCol); menu.AddItem(ugrpCol);
	menu.AddSeparatorItem();
	BMenuItem* frzFirstCol = new CtxIconItem(B_TRANSLATE("Blocca prima colonna"), NULL, kIconFreeze);
	frzFirstCol->SetMarked(fFrozenCols == 1);
	menu.AddItem(frzFirstCol);

	ConvertToScreen(&screenAnchor);
	BMenuItem* chosen = menu.Go(screenAnchor, false, false, false);
	if (!chosen) return;
	if (chosen == insBefore) InsertColumns();
	else if (chosen == insAfter) {
		int count = sel.right - sel.left + 1;
		int targetCol = std::min((int)kColCount, sel.right + 1);
		SetSelection(cell(targetCol, kRowCount));
		ExtendSelection(cell(std::min((int)kColCount, targetCol + count - 1), 1));
		InsertColumns();
	}
	else if (chosen == delCol) DeleteColumns();
	else if (chosen == hideCol) HideSelectedColumns();
	else if (chosen == unhideCol) UnhideColumnsAroundSelection();
	else if (chosen == grpCol) GroupSelectedColumns();
	else if (chosen == ugrpCol) UngroupSelectedColumns();
	else if (chosen == frzFirstCol) { SetFreezePanes(fFrozenRows, fFrozenCols == 1 ? 0 : 1); if (Window()) Window()->PostMessage('syfr'); }
}

void SheetView::ShowRowHeaderContextMenu(int clickedRow, BPoint screenAnchor)
{
	range sel = SelectionRange();
	if (clickedRow < sel.top || clickedRow > sel.bottom) {
		SetSelection(cell(kColCount, clickedRow));
		ExtendSelection(cell(1, clickedRow));
		sel = SelectionRange();
	}
	bool anyHidden = false;
	for (size_t i = 0; i < fRowHidden.size(); i++) if (fRowHidden[i]) { anyHidden = true; break; }

	BPopUpMenu menu("rowHeader");
	BMenuItem* insAbove = new CtxIconItem(B_TRANSLATE("Inserisci righe sopra"), NULL, kIconInsertRow);
	BMenuItem* insBelow = new CtxIconItem(B_TRANSLATE("Inserisci righe sotto"), NULL, kIconInsertRow);
	BMenuItem* delRow = new CtxIconItem(B_TRANSLATE("Elimina riga"), NULL, kIconDelete);
	BMenuItem* hideRow = new CtxIconItem(B_TRANSLATE("Nascondi righe"), NULL, kIconDelete);
	BMenuItem* unhideRow = new CtxIconItem(B_TRANSLATE("Mostra righe nascoste"), NULL, kIconInsertRow);
	unhideRow->SetEnabled(anyHidden);
	BMenuItem* grpRow = new CtxIconItem(B_TRANSLATE("Raggruppa righe"), NULL, kIconGroup);
	grpRow->SetEnabled(CanGroupSelectedRows());
	BMenuItem* ugrpRow = new CtxIconItem(B_TRANSLATE("Separa righe"), NULL, kIconUngroup);
	ugrpRow->SetEnabled(CanUngroupSelectedRows());
	menu.AddItem(insAbove); menu.AddItem(insBelow); menu.AddItem(delRow);
	menu.AddSeparatorItem();
	menu.AddItem(hideRow); menu.AddItem(unhideRow);
	menu.AddSeparatorItem();
	menu.AddItem(grpRow); menu.AddItem(ugrpRow);
	menu.AddSeparatorItem();
	BMenuItem* frzTopRow = new CtxIconItem(B_TRANSLATE("Blocca riga superiore"), NULL, kIconFreeze);
	frzTopRow->SetMarked(fFrozenRows == 1);
	menu.AddItem(frzTopRow);

	ConvertToScreen(&screenAnchor);
	BMenuItem* chosen = menu.Go(screenAnchor, false, false, false);
	if (!chosen) return;
	if (chosen == insAbove) InsertRows();
	else if (chosen == insBelow) {
		int count = sel.bottom - sel.top + 1;
		int targetRow = std::min((int)kRowCount, sel.bottom + 1);
		SetSelection(cell(kColCount, targetRow));
		ExtendSelection(cell(1, std::min((int)kRowCount, targetRow + count - 1)));
		InsertRows();
	}
	else if (chosen == delRow) DeleteRows();
	else if (chosen == hideRow) HideSelectedRows();
	else if (chosen == unhideRow) UnhideRowsAroundSelection();
	else if (chosen == grpRow) GroupSelectedRows();
	else if (chosen == ugrpRow) UngroupSelectedRows();
	else if (chosen == frzTopRow) { SetFreezePanes(fFrozenRows == 1 ? 0 : 1, fFrozenCols); if (Window()) Window()->PostMessage('syfr'); }
}

void SheetView::RecalculateWrappedRowHeights()
{
	if (!fDoc)
		return;

	std::vector<int> neededLines(kRowCount + 1, 0); // 1-based, indice 0 inutilizzato

	CCellIterator iter(fDoc, NULL);
	cell c;
	while (iter.NextExisting(c))
	{
		// Celle unite (Fase 12): solo la cella in alto a sinistra ha
		// testo proprio (stesso principio di DrawCellBand -- le altre
		// nell'intervallo, anche se anch'esse marcate a capo,
		// restano sempre vuote qui sotto), ma il calcolo dell'a capo
		// deve usare la larghezza dell'INTERO intervallo unito, non
		// solo la prima colonna: una descrizione lunga in una cella
		// unita su piu' colonne (comune per un'intestazione
		// descrittiva in una sola colonna stretta) andava a capo su
		// molte piu' righe del necessario contando solo quella prima
		// colonna -- bug reale scoperto confrontando con Excel vero
		// una fattura reale: righe altissime dove Excel le mostra a
		// una riga sola, perche' la cella e' in realta' unita su
		// sei colonne.
		range mergedRange;
		bool isMerged = fDoc->GetMergedRange(c, &mergedRange);
		if (isMerged && (mergedRange.top != c.v || mergedRange.left != c.h))
			continue;

		CellStyle cs;
		fDoc->GetCellStyle(c, cs);
		if (!cs.fWrapText)
			continue;

		char text[4096];
		fDoc->GetCellResult(c, text, sizeof(text), true);
		if (text[0] == 0)
			continue;

		// Stesso font della cella per una misura coerente con Draw()
		// (StringWidth dipende dal font attivo sulla view).
		gFontSizeTable.SetFontID(this, cs.fFont);

		float width;
		if (isMerged)
		{
			width = 0;
			for (int col = mergedRange.left; col <= mergedRange.right; col++)
				width += fColWidths[col - 1];
		}
		else
			width = fColWidths[c.h - 1];
		width -= 6;

		int lines = (int)WrapTextLines(this, text, width).size();
		if (lines > neededLines[c.v])
			neededLines[c.v] = lines;
	}
	SetFont(be_plain_font);

	bool changed = false;
	for (int row = 1; row <= kRowCount; row++)
	{
		if (neededLines[row] == 0)
			continue;
		float needed = neededLines[row] * kRowHeight;
		if (needed > fRowHeights[row - 1])
		{
			fRowHeights[row - 1] = needed;
			changed = true;
		}
	}

	if (changed)
	{
		RebuildRowOffsets();
		UpdateCanvasSize();
		Invalidate();
	}
}

void SheetView::RebuildRowOffsets()
{
	fRowOffsets.resize(kRowCount + 1);
	fRowOffsets[0] = 0;
	for (int i = 0; i < kRowCount; i++)
	{
		// Una riga nascosta (AutoFilter o "hidden" da XLSX) occupa zero
		// spazio a schermo, esattamente come in Excel -- fRowHeights[i]
		// resta intatta (la sua "altezza vera", ripristinata quando
		// torna visibile), solo il contributo alla somma cumulativa
		// diventa zero.
		float h = (fRowHidden[i] || i < fFrozenRows) ? 0 : roundf(fRowHeights[i] * fZoom);
		fRowOffsets[i + 1] = fRowOffsets[i] + h;
	}
}

int SheetView::ColumnAtX(float x) const
{
	// upper_bound trova il primo offset STRETTAMENTE maggiore di x:
	// l'indice prima di quello (meno 1, per passare da "confine" a
	// "colonna") e' la colonna che contiene x. Bloccato dentro
	// [1, kColCount] perche' fColOffsets copre solo quell'intervallo
	// (x negativo o oltre l'ultima colonna non deve uscire dall'array).
	std::vector<float>::const_iterator it =
		std::upper_bound(fColOffsets.begin(), fColOffsets.end(), x);
	int col = (int)(it - fColOffsets.begin());
	if (col < 1) col = 1;
	if (col > kColCount) col = kColCount;
	return col;
}

int SheetView::RowAtY(float y) const
{
	std::vector<float>::const_iterator it =
		std::upper_bound(fRowOffsets.begin(), fRowOffsets.end(), y);
	int row = (int)(it - fRowOffsets.begin());
	if (row < 1) row = 1;
	if (row > kRowCount) row = kRowCount;
	return row;
}

int SheetView::ColumnBoundaryAt(float x) const
{
	int col = ColumnAtX(x);
	// Bordo destro di "col" (che e' anche l'inizio di "col + 1").
	if (fabs(x - fColOffsets[col]) <= kResizeGrip)
		return col;
	// Bordo sinistro di "col" (che e' il bordo destro di "col - 1").
	if (col > 1 && fabs(x - fColOffsets[col - 1]) <= kResizeGrip)
		return col - 1;
	return 0;
}

int SheetView::RowBoundaryAt(float y) const
{
	int row = RowAtY(y);
	if (fabs(y - fRowOffsets[row]) <= kResizeGrip)
		return row;
	if (row > 1 && fabs(y - fRowOffsets[row - 1]) <= kResizeGrip)
		return row - 1;
	return 0;
}

void SheetView::UpdateCanvasSize()
{
	ResizeTo((fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) + fColOffsets[kColCount] - 1,
		(fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) + fRowOffsets[kRowCount] - 1);
}

void SheetView::SetDocument(CContainer* doc)
{
	fDoc = doc;
	fSelection.Set(1, 1);
	fAnchor.Set(1, 1);
	// Il tooltip commento puntava a una cella del documento precedente:
	// va spento e dimenticato, altrimenti resterebbe appeso al passaggio
	// successivo sullo stesso punto del nuovo foglio.
	SetToolTip((const char*)NULL);
	fHoverTipCell = cell(0, 0);
	// Le istantanee di Annulla/Ripeti si riferiscono al documento
	// precedente: applicarle a questo (nuovo/appena aperto) scambierebbe
	// il contenuto di celle senza relazione.
	fDraggingRange = false;
	fDragTargetRange = range(0, 0, -1, -1);
	fSelectedChartIndex = -1;
	fSelectedImageIndex = -1;
	fSelectedSlicerIndex = -1;
	fUndoStack.clear();
	if (fSavedUndoDepth > (int)fUndoStack.size()) fSavedUndoDepth = -1;
	fRedoStack.clear();
	fSavedUndoDepth = 0;
	Invalidate();
	NotifySelectionChanged();
}

// Rettangolo (in coordinate cella, non pixel) che contiene sia
// l'ultima selezione sia quella nuova: e' l'area minima da
// invalidare quando la selezione cambia -- invalidare le due sole
// celle (vecchia e nuova) non basta piu' come bastava a selezione
// singola, perche' un range che si accorcia deve comunque far
// scomparire l'evidenziazione delle celle che ne uscivano.
static range UnionRange(const range& a, const range& b)
{
	range r;
	r.left = std::min(a.left, b.left);
	r.top = std::min(a.top, b.top);
	r.right = std::max(a.right, b.right);
	r.bottom = std::max(a.bottom, b.bottom);
	return r;
}

void SheetView::SetSelection(cell c)
{
	if (fColHeaderView) fColHeaderView->Invalidate();
	if (fRowHeaderView) fRowHeaderView->Invalidate();
		if (c.h < 1)
		c.h = 1;
	if (c.v < 1)
		c.v = 1;

	// Selezionare una cella deseleziona un'eventuale immagine
	// incorporata (come in Excel): controllato PRIMA del "return" sotto
	// per selezione di cella invariata, altrimenti ricliccare la stessa
	// cella attiva dopo aver selezionato un'immagine non la
	// deselezionerebbe mai. Invalidato a parte (non tramite "invalid"
	// sotto, calcolato solo per il riquadro di selezione): stesso bug
	// di ridisegno parziale gia' corretto per il ricalcolo delle
	// formule, qui sul riquadro blu dell'immagine deselezionata.
	if (fSelectedImageIndex >= 0)
	{
		if (fImages && fSelectedImageIndex < (int)fImages->size())
			Invalidate(ImageFrame((*fImages)[fSelectedImageIndex]));
		fSelectedImageIndex = -1;
	}
	// Stesso principio esatto del blocco immagine sopra, ma per un
	// grafico incorporato selezionato.
	if (fSelectedChartIndex >= 0)
	{
		if (fCharts && fSelectedChartIndex < (int)fCharts->size())
			Invalidate((*fCharts)[fSelectedChartIndex].frame);
		fSelectedChartIndex = -1;
	}
	// Stesso principio esatto dei due blocchi sopra, ma per uno slicer
	// selezionato (Tier 4).
	if (fSelectedSlicerIndex >= 0)
	{
		if (fSlicers && fSelectedSlicerIndex < (int)fSlicers->size())
			Invalidate((*fSlicers)[fSelectedSlicerIndex].frame);
		fSelectedSlicerIndex = -1;
	}

	range oldRange = SelectionRange();
	if (c == fSelection && c == fAnchor)
		return;

	// Catturato PRIMA di sovrascrivere fSelection: se la vecchia cella
	// attiva era l'angolo di una cella unita, il riquadro disegnato da
	// Draw() era esteso a tutto l'intervallo (vedi ActiveCellRect) --
	// invalidare solo CellRect(oldRange) grezzo lascerebbe fuori quella
	// parte, un "fantasma" del vecchio riquadro blu mai ripulito. Bug
	// reale segnalato dall'utente subito dopo il fix del clic sulle
	// celle unite.
	BRect oldActive = ActiveCellRect(fSelection);

	fSelection = c;
	fAnchor = c;

	range newRange = SelectionRange();
	BRect invalid = CellRect(UnionRange(oldRange, newRange).TopLeft());
	invalid = invalid | CellRect(UnionRange(oldRange, newRange).BotRight());
	invalid = invalid | oldActive.InsetByCopy(-3, -3) | ActiveCellRect(fSelection).InsetByCopy(-3, -3);
	Invalidate(invalid);

	ScrollToShowSelection();
	NotifySelectionChanged();
}

void SheetView::ExtendSelection(cell c)
{
	if (fColHeaderView) fColHeaderView->Invalidate();
	if (fRowHeaderView) fRowHeaderView->Invalidate();
		if (c.h < 1)
		c.h = 1;
	if (c.v < 1)
		c.v = 1;

	// Vedi il commento in SetSelection sopra, stesso motivo e stesso
	// ordine (prima del "return" sotto per estensione invariata).
	if (fSelectedImageIndex >= 0)
	{
		if (fImages && fSelectedImageIndex < (int)fImages->size())
			Invalidate(ImageFrame((*fImages)[fSelectedImageIndex]));
		fSelectedImageIndex = -1;
	}
	if (fSelectedChartIndex >= 0)
	{
		if (fCharts && fSelectedChartIndex < (int)fCharts->size())
			Invalidate((*fCharts)[fSelectedChartIndex].frame);
		fSelectedChartIndex = -1;
	}
	if (fSelectedSlicerIndex >= 0)
	{
		if (fSlicers && fSelectedSlicerIndex < (int)fSlicers->size())
			Invalidate((*fSlicers)[fSelectedSlicerIndex].frame);
		fSelectedSlicerIndex = -1;
	}

	if (c == fSelection)
		return;

	range oldRange = SelectionRange();
	// Vedi il commento in SetSelection sopra, stesso motivo.
	BRect oldActive = ActiveCellRect(fSelection);
	fSelection = c;
	range newRange = SelectionRange();

	BRect invalid = CellRect(UnionRange(oldRange, newRange).TopLeft());
	invalid = invalid | CellRect(UnionRange(oldRange, newRange).BotRight());
	invalid = invalid | oldActive.InsetByCopy(-3, -3) | ActiveCellRect(fSelection).InsetByCopy(-3, -3);
	Invalidate(invalid);

	ScrollToShowSelection();
	NotifySelectionChanged();
}

range SheetView::SelectionRange() const
{
	range r;
	r.left = std::min(fAnchor.h, fSelection.h);
	r.right = std::max(fAnchor.h, fSelection.h);
	r.top = std::min(fAnchor.v, fSelection.v);
	r.bottom = std::max(fAnchor.v, fSelection.v);
	return r;
}

void SheetView::SelectAll()
{
	if (!fDoc)
		return;

	range bounds;
	fDoc->GetBounds(bounds);

	range oldRange = SelectionRange();
	fAnchor.Set(1, 1);
	fSelection.Set(kColCount, kRowCount);

	range newRange = SelectionRange();
	BRect invalid = CellRect(UnionRange(oldRange, newRange).TopLeft());
	invalid = invalid | CellRect(UnionRange(oldRange, newRange).BotRight());
	Invalidate(invalid);

	NotifySelectionChanged();
}

void SheetView::ClearSelection()
{
	if (!fDoc)
		return;

	range sel = SelectionRange(), db(0, 0, -1, -1);
	fDoc->GetBounds(db);
	if (db.left < 1 || db.top < 1 || db.right < db.left || db.bottom < db.top) return;
	sel.left = std::max(sel.left, db.left); sel.top = std::max(sel.top, db.top);
	sel.right = std::min(sel.right, db.right); sel.bottom = std::min(sel.bottom, db.bottom);
	if (sel.left > sel.right || sel.top > sel.bottom) return;
	if (!GuardProtectedEdit(sel))
		return;
	SaveUndoState(sel);

	ClearSparklinesInRange(sel);
	CCellIterator iter(fDoc, &sel);
	cell c;
	while (iter.NextExisting(c))
		fDoc->ClearCellContent(c);

	RecalculateOwningWorkbook(sel);
	Invalidate(CellRect(sel.TopLeft()) | CellRect(sel.BotRight()));
	NotifySelectionChanged();
	NotifyDocumentChanged();
}

void SheetView::FillDown()
{
	if (!fDoc)
		return;

	range sel = SelectionRange();
	if (sel.top == sel.bottom)
		return; // una sola riga: niente da riempire

	// Protezione foglio (Fase 32): solo le righe di DESTINAZIONE
	// contano (sel.top e' la sola sorgente, mai sovrascritta).
	if (!GuardProtectedEdit(range(sel.left, sel.top + 1, sel.right, sel.bottom)))
		return;

	SaveUndoState(sel);

	for (int col = sel.left; col <= sel.right; col++)
	{
		cell src(col, sel.top);
		std::string srcLink = fDoc->GetHyperlink(src);
		for (int row = sel.top + 1; row <= sel.bottom; row++) {
			fDoc->CopyCell(fDoc, src, cell(col, row));
			if (!srcLink.empty()) fDoc->SetHyperlink(cell(col, row), srcLink);
		}
	}

	RecalculateOwningWorkbook(sel);
	Invalidate(CellRect(sel.TopLeft()) | CellRect(sel.BotRight()));
	NotifySelectionChanged();
	NotifyDocumentChanged();
}

void SheetView::FillRight()
{
	if (!fDoc)
		return;

	range sel = SelectionRange();
	if (sel.left == sel.right)
		return; // una sola colonna: niente da riempire

	// Protezione foglio (Fase 32): solo le colonne di DESTINAZIONE
	// contano (sel.left e' la sola sorgente, mai sovrascritta).
	if (!GuardProtectedEdit(range(sel.left + 1, sel.top, sel.right, sel.bottom)))
		return;

	SaveUndoState(sel);

	for (int row = sel.top; row <= sel.bottom; row++)
	{
		cell src(sel.left, row);
		std::string srcLink = fDoc->GetHyperlink(src);
		for (int col = sel.left + 1; col <= sel.right; col++) {
			fDoc->CopyCell(fDoc, src, cell(col, row));
			if (!srcLink.empty()) fDoc->SetHyperlink(cell(col, row), srcLink);
		}
	}

	RecalculateOwningWorkbook(sel);
	Invalidate(CellRect(sel.TopLeft()) | CellRect(sel.BotRight()));
	NotifySelectionChanged();
	NotifyDocumentChanged();
}

void SheetView::SortSelection(bool ascending)
{
	if (!fDoc) return;
	range sel = SelectionRange(), db; fDoc->GetBounds(db);
	if (db.right < 1 || db.bottom < 1) return;
	int sortKeyCol = sel.left;
	bool fullColSelected = (sel.top == 1 && sel.bottom >= kRowCount && sel.left == sel.right);
	if (sel.right > db.right) sel.right = db.right;
	if (sel.bottom > db.bottom) sel.bottom = db.bottom;
	if (fullColSelected) {
		while (sel.left > 1 && FormattedCellText(cell(sel.left - 1, 1)).Length() > 0) sel.left--;
		while (sel.right < db.right && FormattedCellText(cell(sel.right + 1, 1)).Length() > 0) sel.right++;
		if (sel.bottom > 1 && FormattedCellText(cell(sortKeyCol, 1)).Length() > 0) sel.top = 2;
	}
	if (sel.top >= sel.bottom) return;

	SaveUndoState(sel);
	int numRows = sel.bottom - sel.top + 1, numCols = sel.right - sel.left + 1;
	struct SItem { std::vector<bool> hasF; std::vector<std::string> form; std::vector<Value> vals; std::vector<CellStyle> styles; bool isNum; double num; std::string key; int idx; };
	std::vector<SItem> rows(numRows);
	for (int i = 0; i < numRows; i++) {
		int row = sel.top + i; rows[i].idx = i;
		rows[i].hasF.resize(numCols); rows[i].form.resize(numCols); rows[i].vals.resize(numCols); rows[i].styles.resize(numCols);
		for (int j = 0; j < numCols; j++) {
			cell c(sel.left + j, row);
			rows[i].hasF[j] = (fDoc->GetCellFormula(c) != NULL);
			if (rows[i].hasF[j]) { char fb[4000]; fDoc->GetCellFormula(c, fb, sizeof(fb), false); rows[i].form[j] = std::string("=") + fb; }
			else fDoc->GetValue(c, rows[i].vals[j]);
			fDoc->GetCellStyle(c, rows[i].styles[j]);
		}
		Value kv; fDoc->GetValue(cell(sortKeyCol, row), kv);
		rows[i].isNum = (kv.fType == eNumData && !kv.IsNan());
		rows[i].num = rows[i].isNum ? (double)kv : 0.0;
		char kb[4096]; fDoc->GetCellResult(cell(sortKeyCol, row), kb, sizeof(kb), true); rows[i].key = kb;
	}
	std::stable_sort(rows.begin(), rows.end(), [ascending](const SItem& a, const SItem& b) {
		int cmp = (a.isNum && b.isNum) ? (a.num < b.num ? -1 : (a.num > b.num ? 1 : 0))
			: (a.isNum != b.isNum ? (a.isNum ? -1 : 1) : LocaleCompareUtf8(a.key.c_str(), b.key.c_str()));
		if (cmp == 0) return a.idx < b.idx;
		return ascending ? (cmp < 0) : (cmp > 0);
	});
	for (int i = 0; i < numRows; i++) {
		int row = sel.top + i;
		for (int j = 0; j < numCols; j++) {
			cell c(sel.left + j, row);
			if (rows[i].hasF[j]) { try { TryToParseString(rows[i].form[j].c_str(), c, fDoc, true); } catch (...) {} }
			else if (rows[i].vals[j].fType == eNoData) fDoc->DisposeCell(c);
			else fDoc->NewCell(c, rows[i].vals[j], NULL);
			fDoc->SetCellStyle(c, rows[i].styles[j]);
		}
	}
	RecalculateOwningWorkbook(sel);
	RecomputeAutoFilterVisibility();
	Invalidate(CellRect(sel.TopLeft()) | CellRect(sel.BotRight()));
	NotifySelectionChanged();
	NotifyDocumentChanged();
}

static void AdjustMergedRanges(CContainer* doc, int first, int count, bool vertical)
{
	if (!doc || count == 0)
		return;

	std::vector<range> existing = doc->GetMergedRanges();
	std::vector<range> kept;

	if (count > 0)
	{
		// Inserimento: un bordo GIA' oltre il punto di inserimento si
		// sposta in avanti; uno prima resta fermo; un intervallo
		// attraversato dal punto (bordo iniziale prima, bordo finale
		// dopo) si allarga per includere le righe/colonne nuove, senza
		// bisogno di un caso a parte -- vale per entrambi i bordi presi
		// singolarmente.
		for (size_t i = 0; i < existing.size(); i++)
		{
			range r = existing[i];
			int top = vertical ? r.top : r.left;
			int bottom = vertical ? r.bottom : r.right;
			if (top >= first)
				top += count;
			if (bottom >= first)
				bottom += count;
			if (vertical)
				kept.push_back(range(r.left, top, r.right, bottom));
			else
				kept.push_back(range(top, r.top, bottom, r.bottom));
		}
	}
	else
	{
		int last = first - count - 1; // count e' negativo: -count righe/colonne eliminate, [first, last]
		for (size_t i = 0; i < existing.size(); i++)
		{
			range r = existing[i];
			int top = vertical ? r.top : r.left;
			int bottom = vertical ? r.bottom : r.right;

			if (top >= first && bottom <= last)
				continue; // interamente dentro la zona eliminata: sparisce

			if (top > last)
				top += count; // count negativo, sottrae
			else if (top >= first)
				top = first; // il bordo iniziale collassa al punto di eliminazione
			if (bottom > last)
				bottom += count;
			else if (bottom >= first)
				bottom = first - 1; // il bordo finale collassa appena prima

			if (vertical)
				kept.push_back(range(r.left, top, r.right, bottom));
			else
				kept.push_back(range(top, r.top, bottom, r.bottom));
		}
	}

	doc->ClearMergedRanges();
	for (size_t i = 0; i < kept.size(); i++)
		doc->AddMergedRange(kept[i]);
}

void SheetView::InsertRows()
{
	if (!fDoc)
		return;

	range sel = SelectionRange();
	int count = sel.bottom - sel.top + 1;
	int first = sel.top;

	// Se ci sono gia' dati nelle ultime "count" righe del foglio,
	// inserire le spingerebbe oltre kRowCount (il limite fisso del
	// motore): si rifiuta invece di perderle silenziosamente, come
	// faceva anche Sum-It storico (errCellsWouldFallOf).
	range overflow(1, kRowCount - count + 1, kColCount, kRowCount);
	CCellIterator overflowIter(fDoc, &overflow);
	cell dummy;
	bool hasContent = false;
	while (overflowIter.NextExisting(dummy)) { Value dv; fDoc->GetValue(dummy, dv); if (dv.fType != eNoData || fDoc->GetCellFormula(dummy) != NULL) { hasContent = true; break; } }
	if (hasContent)
	{
		BAlert* alert = new BAlert(B_TRANSLATE("Inserisci riga"),
			B_TRANSLATE("Non si puo' inserire: alcune celle in fondo al foglio uscirebbero dal limite."),
			B_TRANSLATE("OK"));
		alert->Go();
		return;
	}

	range bounds;
	fDoc->GetBounds(bounds);
	if (bounds.right >= 1 && bounds.bottom >= 1)
		SaveUndoState(bounds);

	AdjustMergedRanges(fDoc, first, count, true);

	// Scandisce le righe dal basso verso l'alto: una formula sopra il
	// punto di inserimento puo' riferirsi a una cella sotto (che si
	// sposta), quindi va toccata anche se lei stessa non si sposta --
	// MoveCell con split diverso da noSplit aggiorna i riferimenti
	// della formula anche quando destLoc == srcLoc. Scendere dal basso
	// evita di sovrascrivere celle non ancora spostate (la
	// destinazione ha sempre v maggiore o uguale alla sorgente).
	for (int v = kRowCount - count; v >= 1; v--)
	{
		cell c(0, v);
		while (fDoc->GetNextCellInRow(c, true))
		{
			cell newLoc = c;
			if (newLoc.v >= first)
				newLoc.v += count;
			fDoc->MoveCell(fDoc, c, newLoc, vSplit, first, count);
		}
	}

	// Seme "largo ma sicuro" limitato all'estensione REALE dei dati
	// (bounds, gia' calcolato sopra) invece dell'intero foglio: ogni
	// cella toccata da MoveCell vive per forza dentro
	// (1..bounds.right, first..bounds.bottom+count), mai oltre --
	// ancora piu' largo del necessario (include anche celle non
	// spostate dentro quel rettangolo), ma sempre corretto, e molto
	// piu' stretto di "ogni cella con formula di ogni foglio aperto".
	// bounds.right < 1 (foglio vuoto): il ciclo dentro l'overload a
	// range non itera nulla (right < left), nessun caso speciale
	// serve qui.
	RecalculateOwningWorkbook(range(1, first, bounds.right, bounds.bottom + count));
	// Vedi il commento gemello alla fine di SortSelection sopra: le
	// righe filtrate nascoste vanno ricalcolate anche qui, non solo
	// quando l'utente cambia un criterio -- inserire righe sposta il
	// contenuto senza aggiornare fRowHidden da solo.
	RecomputeAutoFilterVisibility();
	Invalidate();
	NotifySelectionChanged();
	NotifyDocumentChanged();
}

void SheetView::InsertColumns()
{
	if (!fDoc)
		return;

	range sel = SelectionRange();
	int count = sel.right - sel.left + 1;
	int first = sel.left;

	range overflow(kColCount - count + 1, 1, kColCount, kRowCount);
	CCellIterator overflowIter(fDoc, &overflow);
	cell dummy;
	bool hasContent = false;
	while (overflowIter.NextExisting(dummy)) { Value dv; fDoc->GetValue(dummy, dv); if (dv.fType != eNoData || fDoc->GetCellFormula(dummy) != NULL) { hasContent = true; break; } }
	if (hasContent)
	{
		BAlert* alert = new BAlert(B_TRANSLATE("Inserisci colonna"),
			B_TRANSLATE("Non si puo' inserire: alcune celle in fondo al foglio uscirebbero dal limite."),
			B_TRANSLATE("OK"));
		alert->Go();
		return;
	}

	range bounds;
	fDoc->GetBounds(bounds);
	if (bounds.right >= 1 && bounds.bottom >= 1)
		SaveUndoState(bounds);

	AdjustMergedRanges(fDoc, first, count, false);

	// Le righe sono indipendenti fra loro per uno spostamento di
	// colonne, quindi l'ordine fra righe non conta -- conta pero'
	// l'ordine ALL'INTERNO di ogni riga: da destra verso sinistra
	// (GetPreviousCellInRow, partendo oltre l'ultima colonna), stessa
	// ragione di InsertRows ma sull'asse orizzontale.
	for (int v = 1; v <= kRowCount; v++)
	{
		cell c(kColCount + 1, v);
		while (fDoc->GetPreviousCellInRow(c, true))
		{
			cell newLoc = c;
			if (newLoc.h >= first)
				newLoc.h += count;
			fDoc->MoveCell(fDoc, c, newLoc, hSplit, first, count);
		}
	}

	// Seme "largo ma sicuro" limitato all'estensione reale dei dati,
	// stesso principio di InsertRows sopra (trasposto: righe invece di
	// colonne per il bordo, colonne invece di righe per lo spostamento).
	RecalculateOwningWorkbook(range(first, 1, bounds.right + count, bounds.bottom));
	// Vedi il commento gemello alla fine di SortSelection sopra.
	RecomputeAutoFilterVisibility();
	Invalidate();
	NotifySelectionChanged();
	NotifyDocumentChanged();
}

void SheetView::DeleteRows()
{
	if (!fDoc)
		return;

	range sel = SelectionRange();
	int count = sel.bottom - sel.top + 1;
	int first = sel.top;
	int last = sel.bottom;

	range bounds;
	fDoc->GetBounds(bounds);
	if (bounds.right < 1 || bounds.bottom < 1)
		return; // foglio vuoto: niente da eliminare

	SaveUndoState(bounds);

	AdjustMergedRanges(fDoc, first, -count, true);

	// Dipendenti "esterni" di ogni cella che sta per sparire del tutto
	// -- ovunque si trovino, anche SOPRA il punto di cancellazione o su
	// un altro foglio (es. "=A50" scritta in A10, cancellando la riga
	// 50): il seme "largo ma sicuro" qui sotto copre solo la zona
	// cancellata e tutto cio' che sta SOTTO di essa, mai quello che sta
	// sopra, quindi un simile riferimento diretto restava per sempre
	// non ricalcolato (il suo valore visualizzato restava quello di
	// PRIMA della cancellazione) anche se MoveCell/UpdateReferences
	// sotto ne riscriveva gia' correttamente il bytecode. Bug reale
	// scoperto 2026-09-30 verificando la correzione di #REF! (vedi
	// CFormula::Calculate) -- letto da GetDependentsMap() PRIMA di
	// DisposeCell sotto, che non tocca affatto questa mappa (rimuovere
	// gli archi "chi dipende da questa cella" non e' compito suo, vedi
	// il commento su DisposeCell in Container.h).
	std::vector<QualifiedCell> externalDependents;
	{
		range deletedZone(1, first, kColCount, last);
		CCellIterator scanIter(fDoc, &deletedZone);
		cell disappearing;
		while (scanIter.NextExisting(disappearing))
		{
			const std::map<cell, std::set<QualifiedCell> >& deps = fDoc->GetDependentsMap();
			std::map<cell, std::set<QualifiedCell> >::const_iterator found = deps.find(disappearing);
			if (found != deps.end())
				externalDependents.insert(externalDependents.end(),
					found->second.begin(), found->second.end());
		}
	}

	// Le celle dentro le righe eliminate spariscono (nessuna
	// destinazione valida per loro, a differenza di quelle sotto, che
	// si spostano in su).
	{
		range deletedZone(1, first, kColCount, last);
		CCellIterator deletedIter(fDoc, &deletedZone);
		cell toDelete;
		while (deletedIter.NextExisting(toDelete))
			fDoc->DisposeCell(toDelete);
	}

	// Scandisce dall'alto verso il basso stavolta: la destinazione ha
	// sempre v minore o uguale alla sorgente per una cancellazione,
	// quindi l'ordine ascendente evita di sovrascrivere celle non
	// ancora spostate (speculare a InsertRows).
	for (int v = 1; v <= kRowCount; v++)
	{
		cell c(0, v);
		while (fDoc->GetNextCellInRow(c, true))
		{
			cell newLoc = c;
			if (newLoc.v > last)
				newLoc.v -= count;
			fDoc->MoveCell(fDoc, c, newLoc, vSplit, first, -count);
		}
	}

	// Seme "largo ma sicuro" limitato all'estensione reale ORIGINALE
	// dei dati (bounds, calcolato PRIMA della cancellazione): copre sia
	// la zona cancellata (first..last, per i dipendenti di celle ora
	// sparite) sia la zona spostata in su sotto di essa, in un colpo
	// solo -- una cancellazione non puo' mai allargare l'estensione
	// del foglio, quindi bounds.bottom (non aggiornato) resta un
	// limite superiore valido.
	RecalculateOwningWorkbook(range(1, first, bounds.right, bounds.bottom));
	// Secondo seme, separato: i dipendenti esterni raccolti sopra,
	// tipicamente FUORI dal rettangolo appena seminato (vedi il
	// commento su externalDependents) -- una seconda chiamata invece di
	// fondere i due elenchi, piu' semplice e comunque corretta (ogni
	// chiamata a RecalculateMinimal e' di per se' completa).
	if (!externalDependents.empty())
		RecalculateOwningWorkbook(externalDependents);
	// Vedi il commento gemello alla fine di SortSelection sopra.
	RecomputeAutoFilterVisibility();
	Invalidate();
	NotifySelectionChanged();
	NotifyDocumentChanged();
}

void SheetView::DeleteColumns()
{
	if (!fDoc)
		return;

	range sel = SelectionRange();
	int count = sel.right - sel.left + 1;
	int first = sel.left;
	int last = sel.right;

	range bounds;
	fDoc->GetBounds(bounds);
	if (bounds.right < 1 || bounds.bottom < 1)
		return; // foglio vuoto: niente da eliminare

	SaveUndoState(bounds);

	AdjustMergedRanges(fDoc, first, -count, false);

	// Dipendenti esterni, stesso principio di DeleteRows sopra
	// (trasposto): una formula a SINISTRA del punto di cancellazione
	// puo' riferirsi direttamente a una colonna che sta per sparire.
	std::vector<QualifiedCell> externalDependents;
	{
		range deletedZone(first, 1, last, kRowCount);
		CCellIterator scanIter(fDoc, &deletedZone);
		cell disappearing;
		while (scanIter.NextExisting(disappearing))
		{
			const std::map<cell, std::set<QualifiedCell> >& deps = fDoc->GetDependentsMap();
			std::map<cell, std::set<QualifiedCell> >::const_iterator found = deps.find(disappearing);
			if (found != deps.end())
				externalDependents.insert(externalDependents.end(),
					found->second.begin(), found->second.end());
		}
	}

	{
		range deletedZone(first, 1, last, kRowCount);
		CCellIterator deletedIter(fDoc, &deletedZone);
		cell toDelete;
		while (deletedIter.NextExisting(toDelete))
			fDoc->DisposeCell(toDelete);
	}

	for (int v = 1; v <= kRowCount; v++)
	{
		cell c(0, v);
		while (fDoc->GetNextCellInRow(c, true))
		{
			cell newLoc = c;
			if (newLoc.h > last)
				newLoc.h -= count;
			fDoc->MoveCell(fDoc, c, newLoc, hSplit, first, -count);
		}
	}

	// Seme "largo ma sicuro", stesso principio di DeleteRows sopra
	// (trasposto).
	RecalculateOwningWorkbook(range(first, 1, bounds.right, bounds.bottom));
	if (!externalDependents.empty())
		RecalculateOwningWorkbook(externalDependents);
	// Vedi il commento gemello alla fine di SortSelection sopra.
	RecomputeAutoFilterVisibility();
	Invalidate();
	NotifySelectionChanged();
	NotifyDocumentChanged();
}

SheetView::UndoSnapshot SheetView::CaptureSnapshot(range r) const
{
	UndoSnapshot snap;
	snap.r = r;
	snap.selBefore = fSelection;
	snap.anchorBefore = fAnchor;
	snap.scrollBefore = Bounds().LeftTop();
	snap.colWidthsBefore = fColWidths;
	snap.rowHeightsBefore = fRowHeights;

	CCellIterator iter(fDoc, &r);
	cell c;
	while (iter.NextExisting(c))
	{
		UndoCellSnapshot cs;
		cs.c = c;
		cs.hasFormula = (fDoc->GetCellFormula(c) != NULL);
		if (cs.hasFormula) {
			char fb[4000]; fDoc->GetCellFormula(c, fb, sizeof(fb), false);
			cs.text = std::string("=") + fb;
		} else {
			fDoc->GetValue(c, cs.val);
		}
		fDoc->GetCellStyle(c, cs.style);
		snap.cells.push_back(cs);
	}

	return snap;
}

SheetView::UndoSnapshot SheetView::CaptureImageSnapshot(int imageIndex) const
{
	UndoSnapshot snap;
	snap.imageIndex = imageIndex;
	if (fImages && imageIndex >= 0 && imageIndex < (int)fImages->size())
	{
		const EmbeddedImage& img = (*fImages)[imageIndex];
		snap.imageOffsetX = img.offsetX;
		snap.imageOffsetY = img.offsetY;
		snap.imageWidth = img.width;
		snap.imageHeight = img.height;
	}
	return snap;
}

SheetView::UndoSnapshot SheetView::CaptureChartSnapshot(int chartIndex) const
{
	UndoSnapshot snap;
	snap.chartIndex = chartIndex;
	if (fCharts && chartIndex >= 0 && chartIndex < (int)fCharts->size())
		snap.chartFrameBefore = (*fCharts)[chartIndex].frame;
	return snap;
}

SheetView::UndoSnapshot SheetView::CaptureImageDeleteSnapshot(int imageIndex) const
{
	UndoSnapshot snap;
	snap.isImageDeleteSnapshot = true;
	snap.deletedImageIndex = imageIndex;
	if (fImages && imageIndex >= 0 && imageIndex < (int)fImages->size())
		snap.deletedImage = (*fImages)[imageIndex];
	return snap;
}

void SheetView::SelectImage(int index)
{
	// Selezionare un'immagine deseleziona un eventuale grafico
	// selezionato (Fase 22, aggiunto insieme alla selezione dei
	// grafici): senza questo i due potevano restare selezionati
	// insieme (un clic su un'immagine non passa da SetSelection/
	// ExtendSelection, che sono gli unici altri punti che deselezionano
	// un grafico), rendendo ambiguo cosa cancellerebbe Canc.
	if (index >= 0 && fSelectedChartIndex >= 0)
		SelectChart(-1);
	if (index >= 0 && fSelectedSlicerIndex >= 0)
		SelectSlicer(-1);

	if (index == fSelectedImageIndex)
		return;

	if (fSelectedImageIndex >= 0 && fImages && fSelectedImageIndex < (int)fImages->size())
		Invalidate(ImageFrame((*fImages)[fSelectedImageIndex]));

	fSelectedImageIndex = index;

	if (fSelectedImageIndex >= 0 && fImages && fSelectedImageIndex < (int)fImages->size())
		Invalidate(ImageFrame((*fImages)[fSelectedImageIndex]));
}

void SheetView::DeleteSelectedImage()
{
	if (!fImages || fSelectedImageIndex < 0 || fSelectedImageIndex >= (int)fImages->size())
		return;

	fUndoStack.push_back(CaptureImageDeleteSnapshot(fSelectedImageIndex));
	if (fSavedUndoDepth > (int)fUndoStack.size()) fSavedUndoDepth = -1;
	fRedoStack.clear();

	BRect dirty = ImageFrame((*fImages)[fSelectedImageIndex]);
	fImages->erase(fImages->begin() + fSelectedImageIndex);
	fSelectedImageIndex = -1;

	Invalidate(dirty);
	NotifyDocumentChanged();
}

SheetView::UndoSnapshot SheetView::CaptureChartDeleteSnapshot(int chartIndex) const
{
	UndoSnapshot snap;
	snap.isChartDeleteSnapshot = true;
	snap.deletedChartIndex = chartIndex;
	if (fCharts && chartIndex >= 0 && chartIndex < (int)fCharts->size())
		snap.deletedChart = (*fCharts)[chartIndex];
	return snap;
}

// Stesso principio esatto di CaptureChartDeleteSnapshot sopra, ma per
// una modifica sul posto (vedi SaveChartEditUndoState): il grafico
// resta nel vettore, cattura solo com'e' ADESSO (prima di applicare
// "toRestore", vedi Undo/Redo) per il giro simmetrico opposto.
SheetView::UndoSnapshot SheetView::CaptureChartEditSnapshot(int chartIndex) const
{
	UndoSnapshot snap;
	snap.isChartEditSnapshot = true;
	snap.editedChartIndex = chartIndex;
	if (fCharts && chartIndex >= 0 && chartIndex < (int)fCharts->size())
		snap.chartBefore = (*fCharts)[chartIndex];
	return snap;
}

// Stesso principio esatto di CaptureChartSnapshot (Tier 4, slicer).
SheetView::UndoSnapshot SheetView::CaptureSlicerSnapshot(int slicerIndex) const
{
	UndoSnapshot snap;
	snap.slicerIndex = slicerIndex;
	if (fSlicers && slicerIndex >= 0 && slicerIndex < (int)fSlicers->size())
		snap.slicerFrameBefore = (*fSlicers)[slicerIndex].frame;
	return snap;
}

// Stesso principio esatto di CaptureChartDeleteSnapshot sopra.
SheetView::UndoSnapshot SheetView::CaptureSlicerDeleteSnapshot(int slicerIndex) const
{
	UndoSnapshot snap;
	snap.isSlicerDeleteSnapshot = true;
	snap.deletedSlicerIndex = slicerIndex;
	if (fSlicers && slicerIndex >= 0 && slicerIndex < (int)fSlicers->size())
		snap.deletedSlicer = (*fSlicers)[slicerIndex];
	return snap;
}

// Stesso principio esatto di SelectImage sopra, simmetrico: selezionare
// un grafico deseleziona un'eventuale immagine selezionata (vedi il
// commento gemello li'), e ora anche uno slicer selezionato (Tier 4).
void SheetView::SelectChart(int index)
{
	if (index >= 0 && fSelectedImageIndex >= 0)
		SelectImage(-1);
	if (index >= 0 && fSelectedSlicerIndex >= 0)
		SelectSlicer(-1);

	if (index == fSelectedChartIndex)
		return;

	if (fSelectedChartIndex >= 0 && fCharts && fSelectedChartIndex < (int)fCharts->size())
		Invalidate((*fCharts)[fSelectedChartIndex].frame);

	fSelectedChartIndex = index;

	if (fSelectedChartIndex >= 0 && fCharts && fSelectedChartIndex < (int)fCharts->size())
		Invalidate((*fCharts)[fSelectedChartIndex].frame);
}

// Stesso principio esatto di DeleteSelectedImage sopra.
void SheetView::DeleteSelectedChart()
{
	if (!fCharts || fSelectedChartIndex < 0 || fSelectedChartIndex >= (int)fCharts->size())
		return;

	fUndoStack.push_back(CaptureChartDeleteSnapshot(fSelectedChartIndex));
	if (fSavedUndoDepth > (int)fUndoStack.size()) fSavedUndoDepth = -1;
	fRedoStack.clear();

	BRect dirty = (*fCharts)[fSelectedChartIndex].frame;
	fCharts->erase(fCharts->begin() + fSelectedChartIndex);
	fSelectedChartIndex = -1;

	Invalidate(dirty);
	NotifyDocumentChanged();
}

// Stesso principio esatto di SelectImage/SelectChart sopra, simmetrico
// in entrambe le direzioni (Tier 4).
void SheetView::SelectSlicer(int index)
{
	if (index >= 0 && fSelectedImageIndex >= 0)
		SelectImage(-1);
	if (index >= 0 && fSelectedChartIndex >= 0)
		SelectChart(-1);

	if (index == fSelectedSlicerIndex)
		return;

	if (fSelectedSlicerIndex >= 0 && fSlicers && fSelectedSlicerIndex < (int)fSlicers->size())
		Invalidate((*fSlicers)[fSelectedSlicerIndex].frame);

	fSelectedSlicerIndex = index;

	if (fSelectedSlicerIndex >= 0 && fSlicers && fSelectedSlicerIndex < (int)fSlicers->size())
		Invalidate((*fSlicers)[fSelectedSlicerIndex].frame);
}

// Stesso principio esatto di DeleteSelectedChart sopra.
void SheetView::DeleteSelectedSlicer()
{
	if (!fSlicers || fSelectedSlicerIndex < 0 || fSelectedSlicerIndex >= (int)fSlicers->size())
		return;

	fUndoStack.push_back(CaptureSlicerDeleteSnapshot(fSelectedSlicerIndex));
	if (fSavedUndoDepth > (int)fUndoStack.size()) fSavedUndoDepth = -1;
	fRedoStack.clear();

	BRect dirty = (*fSlicers)[fSelectedSlicerIndex].frame;
	fSlicers->erase(fSlicers->begin() + fSelectedSlicerIndex);
	fSelectedSlicerIndex = -1;

	Invalidate(dirty);
	NotifyDocumentChanged();
}

SheetView::UndoSnapshot SheetView::CaptureValidationSnapshot(range r) const
{
	UndoSnapshot snap;
	snap.isValidationSnapshot = true;
	snap.validationRange = r;
	// Denso apposta (vedi il commento sul campo in SheetView.h): una
	// voce per OGNI cella dell'intervallo, valore predefinito compreso
	// per le celle senza convalida propria.
	for (int row = r.top; row <= r.bottom; row++)
		for (int col = r.left; col <= r.right; col++)
			snap.validationBefore.push_back(fDoc->GetValidation(cell(col, row)));
	return snap;
}

SheetView::UndoSnapshot SheetView::CaptureCondFormatSnapshot() const
{
	UndoSnapshot snap;
	snap.isCondFormatSnapshot = true;
	snap.condFormatBefore = fDoc->GetConditionalFormatRules();
	return snap;
}

SheetView::UndoSnapshot SheetView::CaptureMergeSnapshot() const
{
	UndoSnapshot snap;
	snap.isMergeSnapshot = true;
	snap.mergedRangesBefore = fDoc->GetMergedRanges();
	return snap;
}

void SheetView::ApplySnapshot(const UndoSnapshot& snap)
{
	// Istantanea di un'immagine incorporata (vedi SaveImageUndoState),
	// non di celle: riscrive solo offsetX/Y/width/height dell'immagine
	// all'indice catturato, niente a che fare con fDoc sotto.
	if (snap.imageIndex >= 0)
	{
		if (fImages && snap.imageIndex < (int)fImages->size())
		{
			EmbeddedImage& img = (*fImages)[snap.imageIndex];
			img.offsetX = snap.imageOffsetX;
			img.offsetY = snap.imageOffsetY;
			img.width = snap.imageWidth;
			img.height = snap.imageHeight;
		}
		return;
	}

	// Istantanea di un grafico incorporato (vedi SaveChartUndoState):
	// riscrive solo il frame del grafico all'indice catturato, stesso
	// principio della sezione immagini sopra.
	if (snap.chartIndex >= 0)
	{
		if (fCharts && snap.chartIndex < (int)fCharts->size())
			(*fCharts)[snap.chartIndex].frame = snap.chartFrameBefore;
		return;
	}

	// Istantanea di uno slicer (vedi SaveSlicerUndoState): stesso
	// principio esatto della sezione grafici sopra (Tier 4).
	if (snap.slicerIndex >= 0)
	{
		if (fSlicers && snap.slicerIndex < (int)fSlicers->size())
			(*fSlicers)[snap.slicerIndex].frame = snap.slicerFrameBefore;
		return;
	}

	// Istantanea di convalida dati: ripristina la regola di OGNI cella
	// dell'intervallo catturato (vedi CaptureValidationSnapshot sopra),
	// niente testo/stile/formattazione condizionale.
	if (snap.isValidationSnapshot)
	{
		size_t i = 0;
		for (int row = snap.validationRange.top; row <= snap.validationRange.bottom; row++)
			for (int col = snap.validationRange.left; col <= snap.validationRange.right; col++)
				fDoc->SetValidation(cell(col, row), snap.validationBefore[i++]);
		return;
	}

	// Istantanea di formattazione condizionale: ripristina l'intero
	// elenco di regole del documento in un solo colpo.
	if (snap.isCondFormatSnapshot)
	{
		fDoc->SetConditionalFormatRules(snap.condFormatBefore);
		return;
	}

	// Istantanea di celle unite/divise: stesso principio esatto di
	// isCondFormatSnapshot sopra, ma su fMergedRanges -- nessun modo di
	// "aggiornare" un elenco esistente, va sostituito per intero.
	if (snap.isAutoFilterSnapshot)
	{
		fHasAutoFilter = snap.afHasBefore;
		fAutoFilterRange = snap.afRangeBefore;
		fFilterHiddenValues = snap.afHiddenBefore;
		fFilterCondState = snap.afCondBefore;
		fAutoFilterSortCol = snap.afSortColBefore;
		fAutoFilterSortAsc = snap.afSortAscBefore;
		fRowHidden = snap.afRowHiddenBefore;
		RebuildRowOffsets(); UpdateCanvasSize(); FixupScrollBars();
		if (fColHeaderView) fColHeaderView->Invalidate();
		if (fRowHeaderView) fRowHeaderView->Invalidate();
		return;
	}
	if (snap.isGroupSnapshot)
	{
		fRowGroups = snap.rowGroupsBefore; fColGroups = snap.colGroupsBefore;
		fRowHidden = snap.rowHiddenBefore; fColHidden = snap.colHiddenBefore;
		RebuildColumnOffsets(); RebuildRowOffsets(); UpdateCanvasSize(); FixupScrollBars();
		if (fColHeaderView) fColHeaderView->Invalidate();
		if (fRowHeaderView) fRowHeaderView->Invalidate();
		return;
	}
	if (snap.isMergeSnapshot)
	{
		fDoc->ClearMergedRanges();
		for (size_t i = 0; i < snap.mergedRangesBefore.size(); i++)
			fDoc->AddMergedRange(snap.mergedRangesBefore[i]);
		RecalculateWrappedRowHeights();
		return;
	}

	// Svuota prima tutto cio' che esiste ORA nell'intervallo (non solo
	// le celle catturate): una cella vuota al momento della cattura ma
	// scritta nel frattempo deve tornare vuota, non restare com'e'.
	{
		range r = snap.r;
		CCellIterator iter(fDoc, &r);
		cell c;
		while (iter.NextExisting(c))
			fDoc->DisposeCell(c);
	}

	for (size_t i = 0; i < snap.cells.size(); i++)
	{
		const cell& c = snap.cells[i].c;
		if (snap.cells[i].hasFormula)
		{
			try { TryToParseString(snap.cells[i].text.c_str(), c, fDoc, true); } catch (...) {}
		}
		else if (snap.cells[i].val.fType != eNoData)
		{
			fDoc->NewCell(c, snap.cells[i].val, NULL);
		}
		// Lo stile va riapplicato SEMPRE, non solo se il testo non era
		// vuoto: una cella puo' essere formattata (es. sfondo colorato)
		// senza contenere nulla. SetCellStyle prende CellStyle& non
		// const, da qui la copia locale -- e' comunque un no-op se lo
		// stile catturato era quello predefinito e la cella non esiste
		// piu' (vedi CContainer::SetCellStyleNr).
		CellStyle style = snap.cells[i].style;
		fDoc->SetCellStyle(c, style);
	}

	if (!snap.colWidthsBefore.empty() && snap.colWidthsBefore.size() == fColWidths.size()) {
		fColWidths = snap.colWidthsBefore; RebuildColumnOffsets();
		if (fColHeaderView) fColHeaderView->Invalidate();
	}
	if (!snap.rowHeightsBefore.empty() && snap.rowHeightsBefore.size() == fRowHeights.size()) {
		fRowHeights = snap.rowHeightsBefore; RebuildRowOffsets();
		if (fRowHeaderView) fRowHeaderView->Invalidate();
	}
	RecalculateOwningWorkbook(snap.r);
}

void SheetView::SaveUndoState(range affected)
{
	if (!fDoc)
		return;

	fUndoStack.push_back(CaptureSnapshot(affected));
	// Una nuova modifica rende irraggiungibile la storia dei "ripeti"
	// precedenti (come in Excel/LibreOffice Calc: annullare, poi
	// modificare qualcosa di diverso, invalida il "ripeti" rimasto).
	if (fSavedUndoDepth > (int)fUndoStack.size()) fSavedUndoDepth = -1;
	fRedoStack.clear();
}

void SheetView::SaveUndoState(cell affected)
{
	SaveUndoState(range(affected.h, affected.v, affected.h, affected.v));
}

void SheetView::SaveValidationUndoState(range affected)
{
	if (!fDoc)
		return;

	fUndoStack.push_back(CaptureValidationSnapshot(affected));
	if (fSavedUndoDepth > (int)fUndoStack.size()) fSavedUndoDepth = -1;
	fRedoStack.clear();
}

void SheetView::SaveCondFormatUndoState()
{
	if (!fDoc)
		return;

	fUndoStack.push_back(CaptureCondFormatSnapshot());
	if (fSavedUndoDepth > (int)fUndoStack.size()) fSavedUndoDepth = -1;
	fRedoStack.clear();
}

void SheetView::SaveMergeUndoState()
{
	if (!fDoc)
		return;

	fUndoStack.push_back(CaptureMergeSnapshot());
	if (fSavedUndoDepth > (int)fUndoStack.size()) fSavedUndoDepth = -1;
	fRedoStack.clear();
}

static std::map<std::pair<CContainer*, uint32>, SparklineDef> sSparklines;

static std::map<uint32, SparklineDef> CaptureDocSparklines(CContainer* doc) {
	std::map<uint32, SparklineDef> out;
	for (auto& kv : sSparklines) if (kv.first.first == doc) out[kv.first.second] = kv.second;
	return out;
}
static void RestoreDocSparklines(CContainer* doc, const std::map<uint32, SparklineDef>& snap) {
	for (auto it = sSparklines.begin(); it != sSparklines.end(); ) {
		if (it->first.first == doc) it = sSparklines.erase(it); else ++it;
	}
	for (auto& kv : snap) sSparklines[std::make_pair(doc, kv.first)] = kv.second;
}

void SheetView::Undo()
{
	if (fUndoStack.empty() || !fDoc)
		return;

	UndoSnapshot toRestore = fUndoStack.back();
	fUndoStack.pop_back();

	// Istantanea di un'immagine incorporata: stesso scambio simmetrico
	// del ramo di celle sotto (cattura lo stato attuale per il "ripeti"
	// PRIMA di applicare quello vecchio), ma senza selezione di celle
	// ne' CellRect, che non hanno senso qui.
	if (toRestore.imageIndex >= 0)
	{
		fRedoStack.push_back(CaptureImageSnapshot(toRestore.imageIndex));
		ApplySnapshot(toRestore);
		Invalidate();
		NotifyDocumentChanged();
		return;
	}

	// Istantanea di un grafico incorporato: stesso scambio simmetrico
	// del ramo immagini sopra.
	if (toRestore.chartIndex >= 0)
	{
		fRedoStack.push_back(CaptureChartSnapshot(toRestore.chartIndex));
		ApplySnapshot(toRestore);
		Invalidate();
		NotifyDocumentChanged();
		return;
	}

	// Istantanea di uno slicer: stesso scambio simmetrico dei rami sopra
	// (Tier 4).
	if (toRestore.slicerIndex >= 0)
	{
		fRedoStack.push_back(CaptureSlicerSnapshot(toRestore.slicerIndex));
		ApplySnapshot(toRestore);
		Invalidate();
		NotifyDocumentChanged();
		return;
	}

	// Cancellazione di un'immagine incorporata (DeleteSelectedImage):
	// a differenza del ramo gemello sopra (imageIndex, per un'immagine
	// che esiste ancora), qui l'immagine e' stata RIMOSSA dal vettore
	// -- annullare la reinserisce alla sua posizione originale
	// (deletedImageIndex), dati PNG compresi. Il "ripeti" non ha
	// bisogno di altro che l'indice: ricancellarla catturera' da sola
	// i dati completi al momento di quel ricancellamento (vedi il ramo
	// equivalente in Redo() sotto), esattamente come la cancellazione
	// originale.
	if (toRestore.isImageDeleteSnapshot)
	{
		if (fImages && toRestore.deletedImageIndex >= 0
			&& toRestore.deletedImageIndex <= (int)fImages->size())
		{
			fImages->insert(fImages->begin() + toRestore.deletedImageIndex, toRestore.deletedImage);
			fSelectedImageIndex = toRestore.deletedImageIndex;
		}
		UndoSnapshot forRedo;
		forRedo.isImageDeleteSnapshot = true;
		forRedo.deletedImageIndex = toRestore.deletedImageIndex;
		fRedoStack.push_back(forRedo);
		Invalidate();
		NotifyDocumentChanged();
		return;
	}

	// Cancellazione di un grafico incorporato (DeleteSelectedChart):
	// stesso principio esatto del ramo immagine sopra.
	if (toRestore.isChartDeleteSnapshot)
	{
		if (fCharts && toRestore.deletedChartIndex >= 0
			&& toRestore.deletedChartIndex <= (int)fCharts->size())
		{
			fCharts->insert(fCharts->begin() + toRestore.deletedChartIndex, toRestore.deletedChart);
			fSelectedChartIndex = toRestore.deletedChartIndex;
		}
		UndoSnapshot forRedo;
		forRedo.isChartDeleteSnapshot = true;
		forRedo.deletedChartIndex = toRestore.deletedChartIndex;
		fRedoStack.push_back(forRedo);
		Invalidate();
		NotifyDocumentChanged();
		return;
	}

	// Modifica di un grafico gia' incorporato (MainWindow::
	// HandleChartUpdate): stesso scambio simmetrico del ramo chartIndex
	// (frame) sopra, ma sovrascrive l'INTERO ChartObject invece del solo
	// frame.
	if (toRestore.isChartEditSnapshot)
	{
		fRedoStack.push_back(CaptureChartEditSnapshot(toRestore.editedChartIndex));
		if (fCharts && toRestore.editedChartIndex >= 0
			&& toRestore.editedChartIndex < (int)fCharts->size())
		{
			(*fCharts)[toRestore.editedChartIndex] = toRestore.chartBefore;
			fSelectedChartIndex = toRestore.editedChartIndex;
		}
		Invalidate();
		NotifyDocumentChanged();
		return;
	}

	// Cancellazione di uno slicer (DeleteSelectedSlicer): stesso
	// principio esatto del ramo grafico sopra (Tier 4).
	if (toRestore.isSlicerDeleteSnapshot)
	{
		if (fSlicers && toRestore.deletedSlicerIndex >= 0
			&& toRestore.deletedSlicerIndex <= (int)fSlicers->size())
		{
			fSlicers->insert(fSlicers->begin() + toRestore.deletedSlicerIndex, toRestore.deletedSlicer);
			fSelectedSlicerIndex = toRestore.deletedSlicerIndex;
		}
		UndoSnapshot forRedo;
		forRedo.isSlicerDeleteSnapshot = true;
		forRedo.deletedSlicerIndex = toRestore.deletedSlicerIndex;
		fRedoStack.push_back(forRedo);
		Invalidate();
		NotifyDocumentChanged();
		return;
	}

	// Convalida dati/formattazione condizionale: stesso scambio
	// simmetrico, ne' selezione di celle ne' CellRect (la convalida
	// non cambia il contenuto visibile della cella, la formattazione
	// condizionale si ridisegna da sola a ogni Draw()).
	if (toRestore.isValidationSnapshot)
	{
		fRedoStack.push_back(CaptureValidationSnapshot(toRestore.validationRange));
		ApplySnapshot(toRestore);
		Invalidate();
		NotifyDocumentChanged();
		return;
	}
	if (toRestore.isCondFormatSnapshot)
	{
		fRedoStack.push_back(CaptureCondFormatSnapshot());
		ApplySnapshot(toRestore);
		Invalidate();
		NotifyDocumentChanged();
		return;
	}
	// Celle unite/divise: stesso scambio simmetrico dei due rami sopra.
	if (toRestore.isAutoFilterSnapshot)
	{
		UndoSnapshot cur; cur.isAutoFilterSnapshot = true;
		cur.afHasBefore = fHasAutoFilter; cur.afRangeBefore = fAutoFilterRange;
		cur.afHiddenBefore = fFilterHiddenValues; cur.afCondBefore = fFilterCondState;
		cur.afSortColBefore = fAutoFilterSortCol; cur.afSortAscBefore = fAutoFilterSortAsc;
		cur.afRowHiddenBefore = fRowHidden;
		fRedoStack.push_back(cur);
		ApplySnapshot(toRestore);
		Invalidate(); NotifyDocumentChanged();
		return;
	}
	if (toRestore.isAutoFilterSnapshot)
	{
		UndoSnapshot cur; cur.isAutoFilterSnapshot = true;
		cur.afHasBefore = fHasAutoFilter; cur.afRangeBefore = fAutoFilterRange;
		cur.afHiddenBefore = fFilterHiddenValues; cur.afCondBefore = fFilterCondState;
		cur.afSortColBefore = fAutoFilterSortCol; cur.afSortAscBefore = fAutoFilterSortAsc;
		cur.afRowHiddenBefore = fRowHidden;
		fUndoStack.push_back(cur);
		ApplySnapshot(toRestore);
		Invalidate(); NotifyDocumentChanged();
		return;
	}
	if (toRestore.isSparklineSnapshot)
	{
		UndoSnapshot cur; cur.isSparklineSnapshot = true; cur.sparklinesBefore = CaptureDocSparklines(fDoc);
		fRedoStack.push_back(cur);
		RestoreDocSparklines(fDoc, toRestore.sparklinesBefore);
		Invalidate(); NotifyDocumentChanged();
		return;
	}
	if (toRestore.isGroupSnapshot)
	{
		UndoSnapshot cur; cur.isGroupSnapshot = true;
		cur.rowGroupsBefore = fRowGroups; cur.colGroupsBefore = fColGroups;
		cur.rowHiddenBefore = fRowHidden; cur.colHiddenBefore = fColHidden;
		fRedoStack.push_back(cur);
		ApplySnapshot(toRestore);
		Invalidate(); NotifyDocumentChanged();
		return;
	}
	if (toRestore.isMergeSnapshot)
	{
		fRedoStack.push_back(CaptureMergeSnapshot());
		ApplySnapshot(toRestore);
		Invalidate();
		NotifyDocumentChanged();
		return;
	}

	fRedoStack.push_back(CaptureSnapshot(toRestore.r));
	ApplySnapshot(toRestore);

	SetSelection(toRestore.selBefore);
	ExtendSelection(toRestore.anchorBefore);
	ScrollTo(toRestore.scrollBefore);
	Invalidate(CellRect(toRestore.r.TopLeft()) | CellRect(toRestore.r.BotRight()));
	NotifySelectionChanged();
	NotifyDocumentChanged();
}

void SheetView::Redo()
{
	if (fRedoStack.empty() || !fDoc)
		return;

	UndoSnapshot toRestore = fRedoStack.back();
	fRedoStack.pop_back();

	// Vedi il commento nel ramo equivalente di Undo() sopra.
	if (toRestore.imageIndex >= 0)
	{
		fUndoStack.push_back(CaptureImageSnapshot(toRestore.imageIndex));
		ApplySnapshot(toRestore);
		Invalidate();
		NotifyDocumentChanged();
		return;
	}
	// Vedi il commento nel ramo equivalente di Undo() sopra.
	if (toRestore.chartIndex >= 0)
	{
		fUndoStack.push_back(CaptureChartSnapshot(toRestore.chartIndex));
		ApplySnapshot(toRestore);
		Invalidate();
		NotifyDocumentChanged();
		return;
	}
	// Vedi il commento nel ramo equivalente di Undo() sopra (Tier 4).
	if (toRestore.slicerIndex >= 0)
	{
		fUndoStack.push_back(CaptureSlicerSnapshot(toRestore.slicerIndex));
		ApplySnapshot(toRestore);
		Invalidate();
		NotifyDocumentChanged();
		return;
	}
	// Vedi il commento nel ramo equivalente di Undo() sopra: qui
	// l'immagine e' stata REINSERITA da quell'Undo, quindi ricancellarla
	// e' identica alla cancellazione originale -- si cattura di nuovo
	// tutto il contenuto (CaptureImageDeleteSnapshot) prima di
	// rimuoverla, cosi' un Undo successivo funziona come sempre.
	if (toRestore.isImageDeleteSnapshot)
	{
		int idx = toRestore.deletedImageIndex;
		if (fImages && idx >= 0 && idx < (int)fImages->size())
		{
			fUndoStack.push_back(CaptureImageDeleteSnapshot(idx));
			fImages->erase(fImages->begin() + idx);
		}
		fSelectedImageIndex = -1;
		Invalidate();
		NotifyDocumentChanged();
		return;
	}
	// Vedi il commento nel ramo equivalente di Undo() sopra, stesso
	// principio del ramo immagine appena sopra ma per un grafico.
	if (toRestore.isChartDeleteSnapshot)
	{
		int idx = toRestore.deletedChartIndex;
		if (fCharts && idx >= 0 && idx < (int)fCharts->size())
		{
			fUndoStack.push_back(CaptureChartDeleteSnapshot(idx));
			fCharts->erase(fCharts->begin() + idx);
		}
		fSelectedChartIndex = -1;
		Invalidate();
		NotifyDocumentChanged();
		return;
	}
	// Vedi il commento nel ramo equivalente di Undo() sopra.
	if (toRestore.isChartEditSnapshot)
	{
		fUndoStack.push_back(CaptureChartEditSnapshot(toRestore.editedChartIndex));
		if (fCharts && toRestore.editedChartIndex >= 0
			&& toRestore.editedChartIndex < (int)fCharts->size())
		{
			(*fCharts)[toRestore.editedChartIndex] = toRestore.chartBefore;
			fSelectedChartIndex = toRestore.editedChartIndex;
		}
		Invalidate();
		NotifyDocumentChanged();
		return;
	}
	// Vedi il commento nel ramo equivalente di Undo() sopra, stesso
	// principio del ramo grafico appena sopra ma per uno slicer (Tier 4).
	if (toRestore.isSlicerDeleteSnapshot)
	{
		int idx = toRestore.deletedSlicerIndex;
		if (fSlicers && idx >= 0 && idx < (int)fSlicers->size())
		{
			fUndoStack.push_back(CaptureSlicerDeleteSnapshot(idx));
			fSlicers->erase(fSlicers->begin() + idx);
		}
		fSelectedSlicerIndex = -1;
		Invalidate();
		NotifyDocumentChanged();
		return;
	}
	if (toRestore.isValidationSnapshot)
	{
		fUndoStack.push_back(CaptureValidationSnapshot(toRestore.validationRange));
		ApplySnapshot(toRestore);
		Invalidate();
		NotifyDocumentChanged();
		return;
	}
	if (toRestore.isCondFormatSnapshot)
	{
		fUndoStack.push_back(CaptureCondFormatSnapshot());
		ApplySnapshot(toRestore);
		Invalidate();
		NotifyDocumentChanged();
		return;
	}
	// Celle unite/divise: vedi il commento nel ramo equivalente di Undo() sopra.
	if (toRestore.isSparklineSnapshot)
	{
		UndoSnapshot cur; cur.isSparklineSnapshot = true; cur.sparklinesBefore = CaptureDocSparklines(fDoc);
		fUndoStack.push_back(cur);
		RestoreDocSparklines(fDoc, toRestore.sparklinesBefore);
		Invalidate(); NotifyDocumentChanged();
		return;
	}
	if (toRestore.isGroupSnapshot)
	{
		UndoSnapshot cur; cur.isGroupSnapshot = true;
		cur.rowGroupsBefore = fRowGroups; cur.colGroupsBefore = fColGroups;
		cur.rowHiddenBefore = fRowHidden; cur.colHiddenBefore = fColHidden;
		fUndoStack.push_back(cur);
		ApplySnapshot(toRestore);
		Invalidate(); NotifyDocumentChanged();
		return;
	}
	if (toRestore.isMergeSnapshot)
	{
		fUndoStack.push_back(CaptureMergeSnapshot());
		ApplySnapshot(toRestore);
		Invalidate();
		NotifyDocumentChanged();
		return;
	}

	fUndoStack.push_back(CaptureSnapshot(toRestore.r));
	ApplySnapshot(toRestore);

	SetSelection(toRestore.selBefore);
	ExtendSelection(toRestore.anchorBefore);
	ScrollTo(toRestore.scrollBefore);
	Invalidate(CellRect(toRestore.r.TopLeft()) | CellRect(toRestore.r.BotRight()));
	NotifySelectionChanged();
	NotifyDocumentChanged();
}

void SheetView::SaveImageUndoState(int imageIndex, float beforeOffsetX, float beforeOffsetY,
	float beforeWidth, float beforeHeight)
{
	if (!fImages || imageIndex < 0 || imageIndex >= (int)fImages->size())
		return;

	// A differenza di SaveUndoState(range) sopra (chiamato PRIMA di
	// mutare, cattura da solo lo stato corrente), qui lo stato "prima"
	// e' gia' passato esplicitamente: MouseUp lo chiama a trascinamento
	// GIA' concluso (fDragImageStart*/fResizeImageStart* di MouseDown),
	// cosi' non serve un'istantanea intermedia a MouseDown -- che
	// pusherebbe un annulla anche per un semplice clic sull'immagine
	// senza nessuno spostamento reale (vedi il confronto in MouseUp).
	UndoSnapshot snap;
	snap.imageIndex = imageIndex;
	snap.imageOffsetX = beforeOffsetX;
	snap.imageOffsetY = beforeOffsetY;
	snap.imageWidth = beforeWidth;
	snap.imageHeight = beforeHeight;
	fUndoStack.push_back(snap);
	// Vedi il motivo nell'omonimo SaveUndoState(range) sopra.
	if (fSavedUndoDepth > (int)fUndoStack.size()) fSavedUndoDepth = -1;
	fRedoStack.clear();
}

void SheetView::SaveChartUndoState(int chartIndex, BRect beforeFrame)
{
	if (!fCharts || chartIndex < 0 || chartIndex >= (int)fCharts->size())
		return;

	// Stesso principio di SaveImageUndoState sopra: lo stato "prima" e'
	// gia' passato esplicitamente da MouseUp a trascinamento concluso.
	UndoSnapshot snap;
	snap.chartIndex = chartIndex;
	snap.chartFrameBefore = beforeFrame;
	fUndoStack.push_back(snap);
	if (fSavedUndoDepth > (int)fUndoStack.size()) fSavedUndoDepth = -1;
	fRedoStack.clear();
}

// Stesso principio di SaveChartUndoState sopra, ma per una modifica
// intervallo/tipo/titolo (MainWindow::HandleChartUpdate) invece di
// trascinamento/ridimensionamento: serve l'INTERO ChartObject com'era
// PRIMA, non solo il frame -- vedi UndoSnapshot::chartBefore.
void SheetView::SaveChartEditUndoState(int chartIndex, const ChartObject& before)
{
	if (!fCharts || chartIndex < 0 || chartIndex >= (int)fCharts->size())
		return;

	UndoSnapshot snap;
	snap.isChartEditSnapshot = true;
	snap.editedChartIndex = chartIndex;
	snap.chartBefore = before;
	fUndoStack.push_back(snap);
	if (fSavedUndoDepth > (int)fUndoStack.size()) fSavedUndoDepth = -1;
	fRedoStack.clear();
}

// Stesso principio esatto di SaveChartUndoState sopra (Tier 4, slicer).
void SheetView::SaveSlicerUndoState(int slicerIndex, BRect beforeFrame)
{
	if (!fSlicers || slicerIndex < 0 || slicerIndex >= (int)fSlicers->size())
		return;

	UndoSnapshot snap;
	snap.slicerIndex = slicerIndex;
	snap.slicerFrameBefore = beforeFrame;
	fUndoStack.push_back(snap);
	if (fSavedUndoDepth > (int)fUndoStack.size()) fSavedUndoDepth = -1;
	fRedoStack.clear();
}

BRect SheetView::CellRect(cell c) const
{
	int col = c.h;
	int row = c.v;
	if (col < 1) col = 1;
	if (col > kColCount) col = kColCount;
	if (row < 1) row = 1;
	if (row > kRowCount) row = kRowCount;

	float x = (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) + fColOffsets[col - 1];
	float y = (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) + fRowOffsets[row - 1];
	return BRect(x, y, x + roundf(fColWidths[col - 1] * fZoom), y + roundf(fRowHeights[row - 1] * fZoom));
}

cell SheetView::CellAt(BPoint where) const
{
	float x = where.x - (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth);
	float y = where.y - (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight);

	// Blocca riquadri: un punto che ricade nella banda congelata (ferma
	// sullo schermo, vedi Draw()/PinnedCellRect) va prima "riportato"
	// in spazio virtuale sottraendo l'offset di scroll corrente --
	// l'esatto inverso di come Draw() la disegna (xOrigin/yOrigin =
	// Bounds().left/.top). Senza questo, un clic sulla banda congelata
	// dopo aver scorso il foglio selezionerebbe la cella sbagliata
	// (quella che si troverebbe li' SENZA il blocco, non quella
	// davvero disegnata sotto il dito).
	if (fFrozenCols > 0)
	{
		float frozenW = fColOffsets[fFrozenCols];
		if (x >= Bounds().left && x < Bounds().left + frozenW)
			x -= Bounds().left;
	}
	if (fFrozenRows > 0)
	{
		float frozenH = fRowOffsets[fFrozenRows];
		if (y >= Bounds().top && y < Bounds().top + frozenH)
			y -= Bounds().top;
	}

	return cell(ColumnAtX(x), RowAtY(y));
}

BRect SheetView::ContentRect() const
{
	range bounds;
	if (fDoc)
		fDoc->GetBounds(bounds);

	// Foglio senza celle (o nessun documento): un solo rettangolo di
	// cella, non l'intero intervallo virtuale del motore.
	if (bounds.right < 1 || bounds.bottom < 1)
		return BRect(0, 0, (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) + kColWidth, (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) + kRowHeight);

	BRect botRight = CellRect(bounds.BotRight());
	return BRect(0, 0, botRight.right, botRight.bottom);
}

void SheetView::ColumnRowRangeForRect(BRect rect, int& firstCol, int& lastCol,
	int& firstRow, int& lastRow) const
{
	firstCol = ColumnAtX(rect.left);
	lastCol = ColumnAtX(rect.right);
	firstRow = RowAtY(rect.top);
	lastRow = RowAtY(rect.bottom);
}

void SheetView::ScrollToShowSelection()
{
	BRect r = CellRect(fSelection);

	// Bounds() riflette sempre la dimensione piena del Frame() (vedi
	// FullCanvasFrame()), non la porzione effettivamente visibile:
	// origine dello scroll da Bounds() (l'unica parte che ScrollBy
	// aggiorna davvero), dimensioni dalla vera area visibile del
	// genitore (la BScrollView).
	BRect b = Bounds();
	BRect viewportSize = Parent() ? Parent()->Bounds() : b;
	BRect visible(b.left, b.top, b.left + viewportSize.Width(),
		b.top + viewportSize.Height());

	// Blocca riquadri: una cella congelata e' sempre visibile, ferma
	// sullo schermo (vedi Draw()) -- non serve mai scorrere per
	// "raggiungerla", altrimenti selezionarla forzerebbe lo scroll a
	// tornare sempre in cima/a sinistra, vanificando il blocco. Per
	// una cella NON congelata, la banda occupata dalle celle congelate
	// va invece considerata come le intestazioni ((fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth)/
	// (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) sopra): senza sommarla, una cella appena rivelata
	// dallo scroll potrebbe restare parzialmente coperta dalla banda
	// bloccata.
	bool colFrozen = fFrozenCols > 0 && fSelection.h <= fFrozenCols;
	bool rowFrozen = fFrozenRows > 0 && fSelection.v <= fFrozenRows;
	float frozenW = fFrozenCols > 0 ? fColOffsets[fFrozenCols] : 0;
	float frozenH = fFrozenRows > 0 ? fRowOffsets[fFrozenRows] : 0;

	float dx = 0, dy = 0;
	if (!colFrozen)
	{
		if (r.left < visible.left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) + frozenW)
			dx = r.left - (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) - frozenW - visible.left;
		else if (r.right > visible.right)
			dx = r.right - visible.right;
	}

	if (!rowFrozen)
	{
		if (r.top < visible.top + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) + frozenH)
			dy = r.top - (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) - frozenH - visible.top;
		else if (r.bottom > visible.bottom)
			dy = r.bottom - visible.bottom;
	}

	if (dx != 0 || dy != 0)
		ScrollBy(dx, dy);
}

void SheetView::ScrollToShowRect(BRect r)
{
	// Stesso calcolo di visible in ScrollToShowSelection sopra (Bounds()
	// riflette l'intero Frame() virtuale, non l'area davvero visibile
	// nella BScrollView), senza pero' la logica di blocca-riquadri: un
	// rettangolo qualunque (qui, un'immagine incorporata) non ha un
	// concetto di riga/colonna congelata che lo contiene.
	BRect b = Bounds();
	BRect viewportSize = Parent() ? Parent()->Bounds() : b;
	BRect visible(b.left, b.top, b.left + viewportSize.Width(),
		b.top + viewportSize.Height());

	float dx = 0, dy = 0;
	if (r.left < visible.left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth))
		dx = r.left - (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) - visible.left;
	else if (r.right > visible.right)
		dx = r.right - visible.right;

	if (r.top < visible.top + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight))
		dy = r.top - (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) - visible.top;
	else if (r.bottom > visible.bottom)
		dy = r.bottom - visible.bottom;

	if (dx != 0 || dy != 0)
		ScrollBy(dx, dy);
}

// Converte un numero di colonna 1-based in nome stile foglio di
// calcolo (1->A, 26->Z, 27->AA, ...).
static void ColumnName(int col, char* out)
{
	char buf[8];
	int n = 0;
	while (col > 0)
	{
		int rem = (col - 1) % 26;
		buf[n++] = 'A' + rem;
		col = (col - 1) / 26;
	}
	for (int i = 0; i < n; i++)
		out[i] = buf[n - 1 - i];
	out[n] = 0;
}

// Bianco/nero, gli stessi valori del costruttore predefinito di
// CellStyle (CellStyle.cpp): confrontarli qui invece di costruire un
// CellStyle solo per questo evita l'overhead per ogni cella visibile,
// il caso comune (la stragrande maggioranza delle celle non ha un
// colore personalizzato).
static bool IsDefaultBg(rgb_color c)
{
	return c.red == 255 && c.green == 255 && c.blue == 255;
}

// Testo a capo (Fase 12): a-capo semplice per parola (spazio come
// unico punto di rottura, nessuna sillabazione) -- il font attivo
// sulla view DEVE gia' essere quello giusto per la cella (chi chiama
// applica gFontSizeTable.SetFontID prima), StringWidth qui sotto
// dipende da quello. Una singola parola piu' larga di maxWidth resta
// comunque sulla propria riga (nessun taglio a meta' parola), per non
// rischiare un ciclo infinito o testo illeggibile.
static std::vector<BString> WrapTextLines(BView* view, const char* text, float maxWidth)
{
	std::vector<BString> lines;
	BString current;
	BString word;

	for (const char* p = text; ; p++)
	{
		if (*p == ' ' || *p == 0)
		{
			if (word.Length() > 0)
			{
				BString candidate = current;
				if (candidate.Length() > 0)
					candidate << " ";
				candidate << word;

				if (current.Length() > 0 && view->StringWidth(candidate.String()) > maxWidth)
				{
					lines.push_back(current);
					current = word;
				}
				else
					current = candidate;

				word = "";
			}
			if (*p == 0)
				break;
		}
		else
			word << *p;
	}

	if (current.Length() > 0)
		lines.push_back(current);
	if (lines.empty())
		lines.push_back(BString(text));

	return lines;
}

// Testo che trabocca (Fase 5, confronto diretto con Excel vero su una
// fattura reale: l'intestazione dello studio, piu' larga della
// propria colonna, veniva troncata al bordo di cella
// invece di espandersi visivamente sulle colonne vuote a destra, come
// mostra invece Excel). Cammina cella per cella nella riga di "c",
// nella direzione dettata dall'allineamento, finche' il testo ci
// entra o si incontra una cella non vuota o gia' unita (che blocca
// l'espansione, esattamente come in Excel) o il bordo del foglio
// (kColCount, vedi Constants.h). "r" arriva gia' nelle coordinate
// NON scontate di CellRect (l'offset di Blocca riquadri va applicato
// dopo da chi chiama, come per il rettangolo delle celle unite poco
// sopra). Non chiamata per celle unite (hanno gia' il proprio
// rettangolo) ne' per il testo a capo (va gia' a capo dentro la
// colonna, non deve traboccare).
BRect SheetView::ExpandOverflowRect(BRect r, cell c, char alignment, float textWidth) const
{
	if (!fDoc || textWidth <= r.Width() - 6)
		return r;

	if (alignment == eAlignRight)
	{
		int col = c.h;
		while (r.Width() < textWidth + 6 && col > 1)
		{
			cell neighbor(col - 1, c.v);
			range dummy;
			char nbText[4096];
			fDoc->GetCellResult(neighbor, nbText, sizeof(nbText), true);
			if (nbText[0] != 0 || fDoc->GetMergedRange(neighbor, &dummy))
				break;
			col--;
			r.left = CellRect(neighbor).left;
		}
	}
	else if (alignment == eAlignCenter)
	{
		int leftCol = c.h, rightCol = c.h;
		bool leftBlocked = false, rightBlocked = false;
		while (r.Width() < textWidth + 6 && (!leftBlocked || !rightBlocked))
		{
			if (!rightBlocked)
			{
				if (rightCol >= kColCount)
					rightBlocked = true;
				else
				{
					cell neighbor(rightCol + 1, c.v);
					range dummy;
					char nbText[4096];
					fDoc->GetCellResult(neighbor, nbText, sizeof(nbText), true);
					if (nbText[0] != 0 || fDoc->GetMergedRange(neighbor, &dummy))
						rightBlocked = true;
					else
					{
						rightCol++;
						r.right = CellRect(neighbor).right;
					}
				}
			}
			if (r.Width() >= textWidth + 6)
				break;
			if (!leftBlocked)
			{
				if (leftCol <= 1)
					leftBlocked = true;
				else
				{
					cell neighbor(leftCol - 1, c.v);
					range dummy;
					char nbText[4096];
					fDoc->GetCellResult(neighbor, nbText, sizeof(nbText), true);
					if (nbText[0] != 0 || fDoc->GetMergedRange(neighbor, &dummy))
						leftBlocked = true;
					else
					{
						leftCol--;
						r.left = CellRect(neighbor).left;
					}
				}
			}
		}
	}
	else // eAlignGeneral/eAlignLeft: il testo si allinea a sinistra e
	     // trabocca verso destra, lo stesso comportamento di Excel per
	     // il testo (a differenza dei numeri, sempre allineati a
	     // destra e mai traboccanti in Excel -- qui non e' un problema
	     // pratico dato che i numeri di solito entrano nella colonna).
	{
		int col = c.h;
		while (r.Width() < textWidth + 6 && col < kColCount)
		{
			cell neighbor(col + 1, c.v);
			range dummy;
			char nbText[4096];
			fDoc->GetCellResult(neighbor, nbText, sizeof(nbText), true);
			if (nbText[0] != 0 || fDoc->GetMergedRange(neighbor, &dummy))
				break;
			col++;
			r.right = CellRect(neighbor).right;
		}
	}

	return r;
}

// Testo effettivo che verra' disegnato per una cella (stringa vuota se
// la cella non ha contenuto): il testo grezzo del motore
// (CFormatter/eGeneral) con sopra una riformattazione locale-aware
// (separatore delle migliaia, punto o virgola decimale secondo le
// preferenze di sistema) tramite il Locale Kit, per un valore
// puramente numerico. Rispetta il formato scelto per la cella (menu
// Formato o import): valuta e percentuale usano le formattazioni
// dedicate del Locale Kit, gli altri (incluso il generico) usano il
// raggruppamento numerico semplice. La riformattazione sotto sostituisce
// SEMPRE il testo gia' calcolato dal motore per un valore numerico
// puro, tranne per un formato come "00000" (riempimento di zeri a
// sinistra, vedi CFormatter::eZeroPad in Formatter.h) che ha gia' un
// testo ESATTO da CFormatter -- sostituirlo scarterebbe gli zeri
// iniziali, bug reale scoperto confrontando visivamente con Excel vero
// l'importazione di una fattura reale ("Preavviso N. 00073" mostrato
// come "73"). "& 0x000F" isola il tipo di formato dai bit di
// cifre/virgole impacchettati insieme (vedi CFormatter::FormatID): un
// confronto diretto con l'enum funziona solo per un formato senza
// cifre decimali ne' separatore delle migliaia (rarissimo in pratica)
// -- un formato valuta/percentuale REALE (es. "€ ###,###.00", 2 cifre
// e virgola) impacchetta quei bit sopra l'enum e non risulta mai
// uguale a eCurrency/ePercent cosi' com'e', altro bug reale scoperto
// allo stesso modo: ogni importo in valuta ("€ 450,00") si rendeva
// come un numero puro senza simbolo ne' decimali ("450"). Pubblico
// apposta per essere testabile direttamente, stesso principio di
// CellRect/ExpandOverflowRect sopra.
BString SheetView::FormattedCellText(cell c)
{
	if (!fDoc)
		return BString();

	char text[4096];

	// "Mostra formule" (Ctrl+`, Formula auditing views): mostra il
	// testo grezzo della formula invece del suo valore calcolato,
	// ignorando la formattazione numerica sotto -- stesso comportamento
	// di Excel, che nella vista formule ignora il formato della cella.
	// GetCellFormula non antepone mai "=" (stesso idioma gia' usato in
	// StartEditing poco sotto in questo file).
	if (fShowFormulas && fDoc->GetCellFormula(c) != NULL)
	{
		fDoc->GetCellFormula(c, text, sizeof(text), false);
		BString formulaText("=");
		formulaText << text;
		return formulaText;
	}

	fDoc->GetCellResult(c, text, sizeof(text), true);
	if (text[0] == 0)
		return BString();

	CellStyle cs;
	fDoc->GetCellStyle(c, cs);

	Value val;
	if (fDoc->GetValue(c, val) && val.fType == eNumData && !val.IsNan()
		&& (cs.fFormat & 0x000F) != eZeroPad)
	{
		int formatKind = cs.fFormat & 0x000F;
		BString formatted;
		status_t fmtErr;
		// A fresh, local BNumberFormat per call (instead of the old shared
		// fNumberFormat member) so a precision override set for one cell can
		// never leak into the next cell's formatting -- SetPrecision has no
		// "reset to default" counterpart, so a shared instance would keep
		// whatever precision the last-formatted currency/percent cell asked
		// for. CFormatter(int) unpacks the decimal-place count the
		// engine/XLSX translator already computed for this cell (see
		// CFormatter::FormatID packing fDigits into cs.fFormat above bit 4).
		// BNumberFormat's own default precision for percent is 0, so without
		// this call a real "0.0%" format silently lost its forced decimal,
		// showing "25%" instead of "25.0%" -- found comparing against real
		// Excel. Only override when a decimal count was actually packed in:
		// a "clean" eCurrency/ePercent applied straight from the enum (no
		// digits packed, e.g. from the Format menu) keeps BNumberFormat's own
		// locale default instead of being forced to zero decimals.
		BNumberFormat numberFormat;
		CFormatter cf(cs.fFormat);
		int digs = cf.Digits();
		bool commas = cf.Commas();
		if (formatKind == eCurrency) {
			numberFormat.SetPrecision(digs > 0 ? digs : 2);
			fmtErr = numberFormat.FormatMonetary(formatted, (double)val);
		} else if (formatKind == ePercent) {
			numberFormat.SetPrecision(digs);
			fmtErr = numberFormat.FormatPercent(formatted, (double)val);
		} else if (formatKind == eFixed) {
			if (commas) {
				numberFormat.SetPrecision(digs);
				fmtErr = numberFormat.Format(formatted, (double)val);
			} else {
				char numBuf[128];
				snprintf(numBuf, sizeof(numBuf), "%.*f", digs, (double)val);
				formatted = numBuf;
				if (gDecimalPoint != '.') formatted.ReplaceAll('.', gDecimalPoint);
				fmtErr = B_OK;
			}
		} else {
			fmtErr = numberFormat.Format(formatted, (double)val);
		}
		if (fmtErr == B_OK && formatted.Length() > 0)
			return formatted;
	}

	return BString(text);
}

// Vedi il commento sui due punti di chiamata in Draw() (cella normale
// e cella unita): SetPenSize riportato a 1 alla fine, non solo fra un
// lato e l'altro -- il resto di Draw() (griglia, selezione, ecc.)
// disegnato dopo si aspetta lo spessore di penna predefinito.
void SheetView::DrawBorderSides(const CellStyle& cs, BRect r)
{
	if (!cs.fTBorderColor && !cs.fLBorderColor
		&& !cs.fBBorderColor && !cs.fRBorderColor)
		return;

	SetHighColor(cs.fBorderColor);
	if (cs.fTBorderColor)
	{
		SetPenSize(cs.fTBorderColor);
		StrokeLine(r.LeftTop(), r.RightTop());
	}
	if (cs.fBBorderColor)
	{
		SetPenSize(cs.fBBorderColor);
		StrokeLine(r.LeftBottom(), r.RightBottom());
	}
	if (cs.fLBorderColor)
	{
		SetPenSize(cs.fLBorderColor);
		StrokeLine(r.LeftTop(), r.LeftBottom());
	}
	if (cs.fRBorderColor)
	{
		SetPenSize(cs.fRBorderColor);
		StrokeLine(r.RightTop(), r.RightBottom());
	}
	SetPenSize(1);
}

void SheetView::DrawTraceArrow(BPoint from, BPoint to)
{
	// Blu distinto da quello della selezione/maniglia di riempimento
	// (30, 100, 200): questo e' uno strumento di sola lettura sovrapposto
	// al foglio, non deve sembrare parte della selezione stessa.
	SetHighColor(40, 90, 190);
	StrokeLine(from, to);

	// Punta a freccia: due segmenti corti che partono da "to" inclinati
	// rispetto alla direzione della linea, lunghezza fissa in pixel
	// (non proporzionale alla distanza, che varierebbe troppo da un
	// riferimento vicino a uno lontano).
	BPoint dir = to - from;
	float len = sqrtf(dir.x * dir.x + dir.y * dir.y);
	if (len < 0.001f)
		return;
	dir.x /= len;
	dir.y /= len;

	const float kHeadLen = 8;
	const float kHeadSpread = 0.5f; // seno dell'angolo di apertura

	BPoint back(to.x - dir.x * kHeadLen, to.y - dir.y * kHeadLen);
	BPoint normal(-dir.y, dir.x);

	BPoint wing1(back.x + normal.x * kHeadLen * kHeadSpread,
		back.y + normal.y * kHeadLen * kHeadSpread);
	BPoint wing2(back.x - normal.x * kHeadLen * kHeadSpread,
		back.y - normal.y * kHeadLen * kHeadSpread);

	StrokeLine(to, wing1);
	StrokeLine(to, wing2);
}

// Colore di un'icona di un icon set (Tier 3, Fase C): sfuma dal rosso
// (indice 0, il livello piu' basso) al verde (l'ultimo indice) --
// stesso principio "un solo aspetto per qualunque stile" gia'
// dichiarato sul commento di eCondIconSet in Container.h, invece delle
// forme vere di Excel (frecce/bandiere/valutazioni). iconCount <= 1
// non dovrebbe mai arrivare qui (EvaluateIconSetFormatting scarta le
// regole con meno di 2 soglie), ma un ripiego a "rosso" evita comunque
// una divisione per zero.
static rgb_color IconColorForTier(int iconIndex, int iconCount)
{
	if (iconCount <= 1)
	{
		rgb_color red = { 200, 60, 60, 255 };
		return red;
	}
	double t = (double)iconIndex / (double)(iconCount - 1);
	rgb_color lo = { 200, 60, 60, 255 };   // rosso
	rgb_color mid = { 230, 180, 40, 255 }; // giallo/arancio
	rgb_color hi = { 60, 170, 80, 255 };   // verde
	rgb_color a, b;
	double localT;
	if (t < 0.5)
	{
		a = lo; b = mid;
		localT = t / 0.5;
	}
	else
	{
		a = mid; b = hi;
		localT = (t - 0.5) / 0.5;
	}
	rgb_color result;
	result.red = (uint8)(a.red + localT * ((double)b.red - (double)a.red));
	result.green = (uint8)(a.green + localT * ((double)b.green - (double)a.green));
	result.blue = (uint8)(a.blue + localT * ((double)b.blue - (double)a.blue));
	result.alpha = 255;
	return result;
}

// Vedi il commento su fFrozenRows/fFrozenCols in SheetView.h: disegna
// sfondo, griglia e testo per un blocco di celle [firstCol,lastCol] x
// [firstRow,lastRow], spostato di (xOrigin, yOrigin) -- (0,0) per il
// riquadro scorrevole normale (comportamento identico a prima di
// Blocca riquadri), (Bounds().left, 0)/(0, Bounds().top) per una
// banda congelata. clipRect e' gia' in coordinate sullo schermo
// (comprensive dell'origine): limita sia il disegno sia cosa
// StrokeLine/DrawString toccano fuori dal blocco.

void SheetView::SaveSparklineUndoState() {
	if (!fDoc) return;
	UndoSnapshot snap; snap.isSparklineSnapshot = true; snap.sparklinesBefore = CaptureDocSparklines(fDoc);
	fUndoStack.push_back(snap);
	if (fSavedUndoDepth > (int)fUndoStack.size()) fSavedUndoDepth = -1;
	fRedoStack.clear();
}

void SheetView::SetSparkline(cell dest, const SparklineDef& def) {
	if (!fDoc) return;
	sSparklines[std::make_pair(fDoc, ((uint32)dest.v << 16) | (uint16)dest.h)] = def;
	Invalidate(CellRect(dest));
}

std::vector<AscdSparkline> SheetView::ExportSparklines() const {
	std::vector<AscdSparkline> out;
	for (auto& kv : sSparklines) {
		if (kv.first.first != fDoc) continue;
		AscdSparkline sk; sk.dest.Set((int)(kv.first.second & 0xFFFF), (int)(kv.first.second >> 16));
		sk.dataRange = kv.second.dataRange; sk.type = kv.second.type; sk.color = kv.second.color; sk.showMarkers = kv.second.showMarkers;
		out.push_back(sk);
	}
	return out;
}
void SheetView::ImportSparklines(const std::vector<AscdSparkline>& list) {
	for (auto it = sSparklines.begin(); it != sSparklines.end(); ) {
		if (it->first.first == fDoc) it = sSparklines.erase(it); else ++it;
	}
	for (size_t i = 0; i < list.size(); i++) {
		SparklineDef sd; sd.dataRange = list[i].dataRange; sd.type = list[i].type; sd.color = list[i].color; sd.showMarkers = list[i].showMarkers;
		sSparklines[std::make_pair(fDoc, ((uint32)list[i].dest.v << 16) | (uint16)list[i].dest.h)] = sd;
	}
	Invalidate();
}

void SheetView::ClearSparklinesInRange(range r) {
	if (!fDoc) return;
	for (int row = r.top; row <= r.bottom; row++)
		for (int col = r.left; col <= r.right; col++)
			sSparklines.erase(std::make_pair(fDoc, ((uint32)row << 16) | (uint16)col));
}

static void DrawCellSparkline(BView* v, CContainer* doc, BRect cellR, const SparklineDef& sp) {
	if (!doc) return;
	std::vector<double> vals;
	for (int r = sp.dataRange.top; r <= sp.dataRange.bottom; r++) {
		for (int c = sp.dataRange.left; c <= sp.dataRange.right; c++) {
			Value val; doc->GetValue(cell(c, r), val);
			if (val.fType == eNumData && !val.IsNan()) vals.push_back((double)val);
		}
	}
	if (vals.empty()) return;
	BRect box = cellR.InsetByCopy(4.0f, 3.0f);
	if (box.Width() < 6.0f || box.Height() < 4.0f) return;
	double lo = vals[0], hi = vals[0]; size_t minIdx = 0, maxIdx = 0;
	for (size_t i = 1; i < vals.size(); i++) {
		if (vals[i] < lo) { lo = vals[i]; minIdx = i; }
		if (vals[i] > hi) { hi = vals[i]; maxIdx = i; }
	}
	size_t n = vals.size();
	if (sp.type == 1) { // Kolumnowy
		double rLo = std::min(0.0, lo), rHi = std::max(0.0, hi);
		if (rHi == rLo) rHi = rLo + 1.0;
		float zeroY = box.bottom - box.Height() * (float)((0.0 - rLo) / (rHi - rLo));
		float step = box.Width() / (float)n, bw = std::max(1.5f, step - 1.5f);
		v->SetHighColor(sp.color);
		for (size_t i = 0; i < n; i++) {
			float y = box.bottom - box.Height() * (float)((vals[i] - rLo) / (rHi - rLo));
			float x0 = box.left + i * step + (step - bw) * 0.5f;
			v->FillRect(BRect(x0, std::min(y, zeroY), x0 + bw, std::max(y, zeroY)));
		}
	} else if (sp.type == 2) { // Zysk / Strata
		float midY = (box.top + box.bottom) * 0.5f;
		float step = box.Width() / (float)n, bw = std::max(1.5f, step - 1.5f);
		for (size_t i = 0; i < n; i++) {
			if (fabs(vals[i]) < 1e-12) continue;
			float x0 = box.left + i * step + (step - bw) * 0.5f;
			v->SetHighColor(vals[i] > 0 ? rgb_color{35, 160, 85, 255} : rgb_color{215, 55, 55, 255});
			v->FillRect(vals[i] > 0 ? BRect(x0, box.top + 1.0f, x0 + bw, midY - 0.5f) : BRect(x0, midY + 0.5f, x0 + bw, box.bottom - 1.0f));
		}
	} else { // Liniowy
		if (hi == lo) { lo -= 1.0; hi += 1.0; }
		std::vector<BPoint> pts(n);
		for (size_t i = 0; i < n; i++) {
			float x = (n == 1) ? (box.left + box.Width() * 0.5f) : (box.left + box.Width() * (float)i / (float)(n - 1));
			float y = box.bottom - box.Height() * (float)((vals[i] - lo) / (hi - lo));
			pts[i].Set(x, y);
		}
		v->SetHighColor(sp.color); v->SetPenSize(1.5f);
		for (size_t i = 1; i < n; i++) v->StrokeLine(pts[i - 1], pts[i]);
		v->SetPenSize(1.0f);
		if (sp.showMarkers && n > 1) {
			float xMin = roundf(pts[minIdx].x), yMin = roundf(pts[minIdx].y);
			float xMax = roundf(pts[maxIdx].x), yMax = roundf(pts[maxIdx].y);
			v->SetHighColor(215, 45, 45); v->FillRect(BRect(xMin - 2, yMin - 2, xMin + 2, yMin + 2));
			v->SetHighColor(30, 165, 80); v->FillRect(BRect(xMax - 2, yMax - 2, xMax + 2, yMax + 2));
		}
	}
}

void SheetView::DrawCellBand(BRect clipRect, int firstCol, int lastCol,
	int firstRow, int lastRow, float xOrigin, float yOrigin)
{
	if (firstCol > lastCol || firstRow > lastRow)
		return;

	BRegion clip(clipRect);
	ConstrainClippingRegion(&clip);
	if (xOrigin != 0 || yOrigin != 0) {
		SetHighColor(255, 255, 255);
		FillRect(clipRect);
	}

	// Sfondo colorato per cella (letto dal file importato o impostato
	// a mano -- vedi CellStyle::fLowColor), disegnato PRIMA delle righe
	// della griglia cosi' restano visibili sopra, come in Excel/
	// LibreOffice Calc invece di sparire sotto un blocco di colore.
	if (fDoc)
	{
		for (int row = firstRow; row <= lastRow; row++)
		{
			// Riga nascosta (AutoFilter o "hidden" da XLSX): non
			// disegna NULLA, esattamente come Excel -- vedi il
			// commento sul ciclo del testo piu' sotto per il motivo
			// (bug reale: senza questo salto il testo di una riga
			// nascosta restava comunque disegnato, sovrapposto alla
			// riga visibile successiva che ne aveva preso il posto).
			if (fRowHidden[row - 1])
				continue;
			for (int col = firstCol; col <= lastCol; col++)
			{
				if (fColHidden[col - 1]) continue;
				cell c(col, row);
				CellStyle cs;
				fDoc->GetCellStyle(c, cs);
				// La formattazione condizionale viva (vedi Draw()) ha
				// SEMPRE la precedenza sul colore statico quando scatta,
				// come il vero Excel -- non solo quando manca un colore
				// esplicito: e' un livello visivo in piu' sopra lo
				// sfondo normale, mai una scrittura permanente in
				// CellStyle.
				std::map<cell, rgb_color>::const_iterator cf = fCondFormatColors.find(c);
				rgb_color bg = (cf != fCondFormatColors.end()) ? cf->second : cs.fLowColor;
				if (!IsDefaultBg(bg))
				{
					SetHighColor(bg);
					FillRect(CellRect(c).OffsetByCopy(xOrigin, yOrigin));
				}

				// Barra dei dati (Tier 3, Fase B): disegnata SOPRA lo
				// sfondo appena riempito (piatto o assente), riempendo
				// solo una frazione della larghezza della cella dal
				// bordo sinistro -- il testo, disegnato in un ciclo
				// separato piu' sotto, resta leggibile sopra la barra
				// esattamente come sopra un colore di sfondo normale.
				std::map<cell, DataBarInfo>::const_iterator db = fCondFormatDataBars.find(c);
				if (db != fCondFormatDataBars.end())
				{
					BRect full = CellRect(c).OffsetByCopy(xOrigin, yOrigin);
					BRect bar = full;
					bar.right = bar.left + full.Width() * db->second.fraction;
					if (bar.right >= bar.left)
					{
						SetHighColor(db->second.color);
						FillRect(bar);
					}
				}

				// Icon set (Tier 3, Fase C): un cerchio colorato
				// nell'angolo in alto a DESTRA della cella, sopra lo
				// sfondo/barra appena disegnati. Non a sinistra (dove
				// sta la barra dei dati sopra): a differenza di Excel,
				// dove i numeri sono allineati a destra per default,
				// eAlignGeneral in questo motore resta SEMPRE a
				// sinistra (vedi il commento sull'allineamento piu'
				// sotto in questa stessa funzione) -- un'icona a
				// sinistra finiva quindi sistematicamente coperta dal
				// testo stesso, disegnato in un ciclo successivo sopra
				// questo. Bug reale trovato dal test a livello di
				// pixel qui sotto (icona attesa verde, pixel campionato
				// nero: la cifra del numero, non il cerchio).
				std::map<cell, IconSetInfo>::const_iterator ic = fCondFormatIcons.find(c);
				if (ic != fCondFormatIcons.end())
				{
					BRect full = CellRect(c).OffsetByCopy(xOrigin, yOrigin);
					const float kIconSize = 12;
					BRect iconRect(full.right - 2 - kIconSize, full.top + 2,
						full.right - 2, full.top + 2 + kIconSize);
					SetHighColor(IconColorForTier(ic->second.iconIndex, ic->second.iconCount));
					FillEllipse(iconRect);
				}
				auto spIt = sSparklines.find(std::make_pair(fDoc, ((uint32)row << 16) | (uint16)col));
				if (spIt != sSparklines.end()) {
					BRect spR = CellRect(c).OffsetByCopy(xOrigin, yOrigin);
					BRegion spClip(spR);
					ConstrainClippingRegion(&spClip);
					DrawCellSparkline(this, fDoc, spR, spIt->second);
					ConstrainClippingRegion(&clip);
				}
			}
		}
	}

	if (PrintGridEffective())
	{
		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_COMPOSITE);
		SetHighColor(0, 0, 0, 34);
		for (int col = firstCol; col <= lastCol; col++)
			if (!fColHidden[col - 1]) StrokeLine(BPoint(xOrigin + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) + fColOffsets[col - 1], clipRect.top),
				BPoint(xOrigin + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) + fColOffsets[col - 1], clipRect.bottom));
		for (int row = firstRow; row <= lastRow; row++)
		{
			if (fRowHidden[row - 1])
				continue;
			StrokeLine(BPoint(clipRect.left, yOrigin + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) + fRowOffsets[row - 1]),
				BPoint(clipRect.right, yOrigin + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) + fRowOffsets[row - 1]));
		}
		SetDrawingMode(B_OP_COPY);
	}

	// Bordi di cella (Fase 11/13): un lato alla volta, un byte di
	// SPESSORE ciascuno (CellStyle::fTBorderColor/fLBorderColor/
	// fBBorderColor/fRBorderColor -- 0 = nessun bordo, 1/2/3 = sottile/
	// medio/spesso, vedi il commento in CellStyle.h) piu' un colore
	// condiviso da tutti i lati (CellStyle::fBorderColor, predefinito
	// nero -- stesso aspetto della Fase 11 per chi non lo cambia mai).
	// Ciclo a parte, non dentro quello del testo sotto: una cella vuota
	// puo' comunque avere un bordo (lo stesso motivo per cui lo sfondo
	// colorato, sopra, non salta le celle senza contenuto). Disegnato
	// DOPO la griglia sottile (sopra) cosi' un bordo si distingue
	// sempre da un confine di griglia qualunque, PRIMA del testo
	// (sotto) cosi' un bordo non copre mai un carattere che vi si
	// sovrapponesse per un pixel.
	if (fDoc)
	{
		for (int row = firstRow; row <= lastRow; row++)
		{
			if (fRowHidden[row - 1])
				continue;
			for (int col = firstCol; col <= lastCol; col++)
			{
				if (fColHidden[col - 1]) continue;
				cell c(col, row);
				CellStyle cs;
				fDoc->GetCellStyle(c, cs);
				if (!cs.fTBorderColor && !cs.fLBorderColor
					&& !cs.fBBorderColor && !cs.fRBorderColor)
					continue;

				BRect r = CellRect(c).OffsetByCopy(xOrigin, yOrigin);
				DrawBorderSides(cs, r);
			}
		}
	}

	// Celle unite (Fase 12): riempie l'intero rettangolo unito con lo
	// sfondo della cella in alto a sinistra (che "possiede" il
	// contenuto e lo stile, vedi CContainer::GetMergedRange) --
	// cancella cosi' sia le linee di griglia sia gli eventuali bordi
	// di cella (Fase 11) gia' tracciati sopra all'INTERNO
	// dell'intervallo, poi ridisegna solo il contorno ESTERNO: griglia
	// sottile se fShowGrid, o il bordo nero pieno se la cella in alto
	// a sinistra ne ha uno esplicito su quel lato (stesso significato
	// booleano per lato di Fase 11). Piu' semplice che modificare i
	// cicli sopra per saltare selettivamente le linee interne di un
	// rettangolo di forma qualunque.
	if (fDoc)
	{
		const std::vector<range>& merged = fDoc->GetMergedRanges();
		for (size_t i = 0; i < merged.size(); i++)
		{
			const range& m = merged[i];
			if (m.right < firstCol || m.left > lastCol
				|| m.bottom < firstRow || m.top > lastRow)
				continue;

			cell topLeft(m.left, m.top);
			CellStyle cs;
			fDoc->GetCellStyle(topLeft, cs);

			BRect full = CellRect(topLeft);
			full = full | CellRect(cell(m.right, m.bottom));
			full.OffsetBy(xOrigin, yOrigin);

			// Stessa precedenza della formattazione condizionale viva
			// spiegata sopra, per la cella in alto a sinistra che
			// "possiede" lo stile dell'intero intervallo unito.
			std::map<cell, rgb_color>::const_iterator cf = fCondFormatColors.find(topLeft);
			SetHighColor(cf != fCondFormatColors.end() ? cf->second : cs.fLowColor);
			FillRect(full);

			// Barra dei dati sull'intera cella unita, stesso principio
			// del ciclo per cella singola sopra.
			std::map<cell, DataBarInfo>::const_iterator db = fCondFormatDataBars.find(topLeft);
			if (db != fCondFormatDataBars.end())
			{
				BRect bar = full;
				bar.right = bar.left + full.Width() * db->second.fraction;
				if (bar.right >= bar.left)
				{
					SetHighColor(db->second.color);
					FillRect(bar);
				}
			}

			// Icon set sull'intera cella unita, stesso principio (e
			// stesso angolo in alto a DESTRA, vedi il commento la')
			// del ciclo per cella singola sopra.
			std::map<cell, IconSetInfo>::const_iterator ic = fCondFormatIcons.find(topLeft);
			if (ic != fCondFormatIcons.end())
			{
				const float kIconSize = 12;
				BRect iconRect(full.right - 2 - kIconSize, full.top + 2,
					full.right - 2, full.top + 2 + kIconSize);
				SetHighColor(IconColorForTier(ic->second.iconIndex, ic->second.iconCount));
				FillEllipse(iconRect);
			}

			if (PrintGridEffective())
			{
				SetHighColor(220, 220, 220);
				StrokeRect(full);
			}

			DrawBorderSides(cs, full);
		}
	}

	if (fDoc)
	{
		for (int row = firstRow; row <= lastRow; row++)
		{
			// Riga nascosta: DrawString non e' vincolato all'altezza
			// del rettangolo della cella come FillRect/StrokeLine sopra
			// -- disegna comunque al punto richiesto anche se quel
			// rettangolo e' ormai alto zero pixel (collassato da
			// RebuildRowOffsets), finendo sovrapposto al testo della
			// riga visibile successiva, che ne ha preso il posto. Bug
			// reale, non solo teorico: scoperto su un file reale con
			// righe nascoste, dove il testo di molte righe consecutive
			// appariva illeggibile, ammassato su poche righe visibili.
			if (fRowHidden[row - 1])
				continue;
			for (int col = firstCol; col <= lastCol; col++)
			{
				if (fColHidden[col - 1]) continue;
				cell c(col, row);

				// Celle unite: solo la cella in alto a sinistra
				// disegna il proprio contenuto (le altre, anche se
				// non vuote, restano nascoste sotto -- stesso
				// comportamento di Excel), ma con un rettangolo esteso
				// a tutto l'intervallo unito per allineamento/a capo.
				range mergedRange;
				bool isMerged = fDoc->GetMergedRange(c, &mergedRange);
				if (isMerged && (mergedRange.top != row || mergedRange.left != col))
					continue;

				// Ripristina il ritaglio all'intera banda prima di
				// disegnare le decorazioni di QUESTA cella: il testo
				// della cella PRECEDENTE (poco sotto, stesso ciclo)
				// restringe il ritaglio al proprio rettangolo con
				// ConstrainClippingRegion(&textClip) e non lo allarga
				// mai indietro -- senza questo ripristino qui,
				// l'indicatore di commento/la freccia di convalida di
				// OGNI cella tranne la primissima elaborata restava
				// tagliato via, invisibile, perche' il rettangolo
				// ristretto della cella precedente quasi mai si
				// sovrappone all'angolo della cella corrente. Bug reale
				// scoperto confrontando un vero file XLSX con la vera
				// Excel: i tre commenti del file (D3/H3/I3) esistevano
				// tutti correttamente nel documento importato, ma solo
				// il primo disegnato aveva ancora il ritaglio intero
				// -- stessa causa di fondo gia' documentata per la
				// freccia di AutoFilter piu' sotto (ConstrainClippingRegion(NULL)
				// dopo l'intero ciclo), ma quel fix copriva solo l'USCITA
				// dal ciclo, non ogni singola iterazione al suo interno.
				ConstrainClippingRegion(&clip);

				// Indicatore di commento (Fase 13): piccolo triangolo
				// rosso nell'angolo in alto a destra, come
				// Excel/LibreOffice Calc -- disegnato PRIMA di
				// "continue" per una cella senza testo, perche' una
				// cella puo' avere un commento senza avere nessun
				// altro contenuto (il "continue" sotto e' solo per il
				// resto del disegno, testo compreso).
				if (fDoc->HasComment(c))
				{
					BRect cr = CellRect(c);
					cr.OffsetBy(xOrigin, yOrigin);
					SetHighColor(200, 40, 40);
					BPoint p1(cr.right - 6, cr.top + 1);
					BPoint p2(cr.right, cr.top + 1);
					BPoint p3(cr.right, cr.top + 7);
					FillTriangle(p1, p2, p3);
				}

				// Freccia a discesa della convalida dati (Fase 13): solo
				// per eListValidation (un intervallo numerico non ha
				// nessun elenco da mostrare) -- stesso motivo del
				// commento sopra, disegnata PRIMA di "continue" per una
				// cella senza testo.
				if (fDoc->GetValidation(c).type == eListValidation)
				{
					BRect ar = ValidationArrowRect(c);
					ar.OffsetBy(xOrigin, yOrigin);
					SetHighColor(90, 90, 90);
					BPoint p1(ar.left, ar.top + 2);
					BPoint p2(ar.right, ar.top + 2);
					BPoint p3((ar.left + ar.right) / 2, ar.bottom - 2);
					FillTriangle(p1, p2, p3);
				}

				BString cellTextStr = FormattedCellText(c);
				if (cellTextStr.Length() == 0)
					continue;
				char text[4096];
				strlcpy(text, cellTextStr.String(), sizeof(text));

				CellStyle cs;
				fDoc->GetCellStyle(c, cs);

				// Il colore passato a SetLowColor deve combaciare con
				// quello davvero disegnato sotto (sopra): DrawString lo
				// usa per l'antialiasing dei glifi, un valore sbagliato
				// lascerebbe un alone bianco intorno al testo su una
				// cella colorata. cs.fLowColor e' gia' bianco puro
				// (255,255,255) per una cella senza colore personalizzato
				// (il valore predefinito di CellStyle), quindi si puo'
				// usare direttamente senza distinguere i due casi.
				SetHighColor(cs.fHighColor);
				SetLowColor(cs.fLowColor);

				// Collegamenti ipertestuali (Fase 13): blu e
				// sottolineato, come Excel/LibreOffice Calc -- solo per
				// il disegno di questa cella, non tocca cs.fHighColor/
				// cs.fUnderline realmente memorizzati (un collegamento
				// rimosso in seguito deve poter tornare all'aspetto
				// originale della cella).
				bool isHyperlink = fDoc->HasHyperlink(c);
				if (isHyperlink) SetHighColor(20, 80, 200);
				else if (strcmp(text, "#BŁĄD!") == 0 || text[0] == '#') SetHighColor(200, 30, 30);

				// Grassetto/Corsivo (Fase 7): CellStyle::fFont e' un
				// indice in gFontSizeTable (mai un flag diretto), quindi
				// va applicato alla vista prima di disegnare -- e prima
				// di misurare la stringa qui sotto, dato che Allinea al
				// centro/a destra ne ha bisogno per calcolare la
				// posizione e un font diverso cambia la larghezza del
				// testo.
				gFontSizeTable.SetFontID(this, cs.fFont);
				if (fabs(fZoom - 1.0f) >= 0.005f) {
					BFont zf; GetFont(&zf); zf.SetSize(std::max(5.0f, zf.Size() * fZoom)); SetFont(&zf);
				}

				// Celle unite: il rettangolo del testo copre l'intero
				// intervallo (non solo la cella in alto a sinistra),
				// cosi' l'allineamento/a capo/clip usano la larghezza
				// vera visibile sullo schermo. Altrimenti (cella
				// singola, non a capo automatico) il rettangolo puo'
				// espandersi sulle colonne vuote vicine se il testo
				// trabocca (vedi ExpandOverflowRect sopra).
				BRect r;
				if (isMerged)
				{
					r = CellRect(cell(mergedRange.left, mergedRange.top))
						| CellRect(cell(mergedRange.right, mergedRange.bottom));
				}
				else
				{
					r = CellRect(c);
					if (!cs.fWrapText)
						r = ExpandOverflowRect(r, c, cs.fAlignment, StringWidth(text));
				}
				r.OffsetBy(xOrigin, yOrigin);

				// Allineamento (Fase 7): il generico (eAlignGeneral, il
				// valore predefinito di CellStyle su ogni cella mai
				// toccata dal menu Formato) resta sempre a sinistra,
				// comportamento invariato -- solo le celle che l'utente
				// ha esplicitamente allineato cambiano posizione.
				BRegion textClip(r);
				ConstrainClippingRegion(&textClip);

				// Testo a capo (Fase 12): una riga sola (comportamento
				// invariato) o piu' righe impilate dall'alto della
				// cella, ciascuna alta kRowHeight -- stessa unita' usata
				// da RecalculateWrappedRowHeights per far crescere la
				// riga, altrimenti disegno e layout andrebbero fuori
				// sincrono (righe tagliate o spazio vuoto in eccesso).
				std::vector<BString> lines;
				if (cs.fWrapText)
					lines = WrapTextLines(this, text, r.Width() - 6);
				else
					lines.push_back(BString(text));

				// Real line height for this cell's font. The vertical
				// alignment code already needed this, but kept
				// advancing each line by the FIXED kRowHeight -- correct
				// for the default font (~kRowHeight itself), wrong for
				// any cell with a larger explicit font: a 28pt title
				// (real case, agile-kanban-board.xlsx, Vertex42) had its
				// baseline placed only kRowHeight-5=15px from the top of
				// the cell, clipping the top of its ascenders (which at
				// 28pt take up roughly 25-28px) against the cell's clip
				// region -- visually it looked smaller than it really
				// was, not just mispositioned. Never smaller than
				// kRowHeight, so spacing for the vast majority of cells
				// (already within the default font size) stays exactly
				// as every existing test already verifies.
				font_height fh;
				GetFontHeight(&fh);
				float lineHeight = fh.ascent + fh.descent + fh.leading;
				if (lineHeight < kRowHeight)
					lineHeight = kRowHeight;

				for (size_t li = 0; li < lines.size(); li++)
				{
					const char* lineText = lines[li].String();
					float textX = r.left + 3;
					// Allineamento verticale: il blocco di testo (una o piu' righe
					// da a-capo automatico) parte dall'alto per difetto (eVAlignTop,
					// il comportamento di sempre), dal centro del rettangolo per
					// eVAlignMiddle o dal basso per eVAlignBottom -- visibile solo
					// quando la riga e piu' alta del blocco (righe alte, celle unite
					// alte, testo corto). Mai negativo: se il blocco deborda, si
					// disegna dall'alto come prima.
					float blockHeight = (float)lines.size() * lineHeight;
					float yOffset = 0;
					if (cs.fVerticalAlignment == eVAlignMiddle)
						yOffset = (r.Height() - blockHeight) / 2.0f;
					else if (cs.fVerticalAlignment == eVAlignBottom)
						yOffset = r.Height() - blockHeight;
					if (yOffset < 0)
						yOffset = 0;

					if (cs.fAlignment == eAlignCenter || cs.fAlignment == eAlignRight)
					{
						float textWidth = StringWidth(lineText);
						if (cs.fAlignment == eAlignCenter)
							textX = r.left + (r.Width() - textWidth) / 2.0f;
						else
							textX = r.right - textWidth - 3;
					}

					BPoint pos(textX, r.top + yOffset + lineHeight * (li + 1) - 5);
					DrawString(lineText, pos);

					// Sottolineato (Fase 12): BFont non ha un
					// attributo sottolineato nativo (vedi il
					// commento su CellStyle::fUnderline in
					// CellStyle.h), disegnata qui a mano come una
					// linea sotto ogni riga -- stesso colore del
					// testo (fHighColor, gia' impostato sopra con
					// SetHighColor), non l'intera larghezza della
					// cella come i bordi in DrawCellBand, solo la
					// larghezza del testo davvero disegnato su
					// quella riga.
					if ((cs.fUnderline || isHyperlink) && lineText[0] != 0)
					{
						float textWidth = StringWidth(lineText);
						float y = pos.y + 2;
						StrokeLine(BPoint(pos.x, y), BPoint(pos.x + textWidth, y));
					}
				}
			}
		}

		// Ripristina il font predefinito: senza, l'ULTIMO font applicato
		// sopra (magari in grassetto/corsivo per l'ultima cella disegnata)
		// resterebbe attivo per qualunque altra cosa disegnata dopo in
		// Draw() -- le intestazioni di riga/colonna, che usano DrawString
		// a loro volta ma non devono mai ereditare il font di una cella.
		SetFont(be_plain_font);

		// Bug reale scoperto scrivendo l'AutoFilter sotto (la freccia a
		// discesa non compariva MAI, ne' su una vera finestra ne' su una
		// bitmap offscreen, pur essendo il codice che la disegna
		// geometricamente corretto e sicuramente raggiunto -- verificato
		// con FillRect() al posto di FillTriangle() e persino con un
		// rettangolo enorme a copertura di quasi tutta la vista, sempre
		// senza alcun effetto visibile). Causa: il ciclo del testo sopra
		// restringe il ritaglio a "textClip" (il solo rettangolo della
		// cella corrente, riga per riga) a ogni cella non vuota, ma non
		// lo ripristinava mai fra un'iterazione e l'altra ne' all'uscita
		// dal ciclo -- restava quindi attivo il ritaglio dell'ULTIMA
		// cella non vuota disegnata, invisibile finche' nessun codice
		// disegnava piu' nulla dopo quel ciclo in questa funzione (mai
		// successo prima d'ora: la freccia sotto e' il primo caso).
		// Senza questo ripristino esplicito, qualunque cosa disegnata più
		// sotto (non solo la freccia) sarebbe rimasta invisibile fuori da
		// quel piccolo rettangolo residuo.
		ConstrainClippingRegion(NULL);
	}

	// AutoFilter (import XLSX <autoFilter ref="...">): una piccola
	// freccia a discesa nell'angolo in basso a destra di ogni cella di
	// intestazione nell'intervallo di colonne del filtro -- disegnata
	// SOLO quando la riga di intestazione (fAutoFilterRange.top) cade
	// dentro la banda corrente, esattamente come Excel la mostra solo
	// li', non su ogni riga sottostante. MouseDown sotto riconosce un
	// clic su quest'area con lo stesso rettangolo.
	if (fHasAutoFilter && fDoc
		&& fAutoFilterRange.top >= firstRow && fAutoFilterRange.top <= lastRow)
	{
		int col1 = std::max(firstCol, (int)fAutoFilterRange.left);
		int col2 = std::min(lastCol, (int)fAutoFilterRange.right);
		for (int col = col1; col <= col2; col++)
		{
			bool colFiltered = (fFilterHiddenValues.count(col) > 0 && !fFilterHiddenValues.at(col).empty()) || (fAutoFilterSortCol == col);
			BRect r = AutoFilterArrowRect(col).OffsetByCopy(xOrigin, yOrigin);
			BRect btn = r.InsetByCopy(-2.0f, -2.0f);
			SetHighColor(colFiltered ? rgb_color{225, 238, 255, 255} : rgb_color{242, 244, 248, 255});
			FillRect(btn);
			SetHighColor(colFiltered ? rgb_color{45, 115, 215, 255} : rgb_color{185, 192, 204, 255});
			StrokeRect(btn);
			SetHighColor(colFiltered ? rgb_color{20, 100, 220, 255} : rgb_color{70, 75, 85, 255});
			FillTriangle(BPoint(r.left, r.top), BPoint(r.right, r.top),
				BPoint((r.left + r.right) / 2, r.bottom));
		}
	}

	ConstrainClippingRegion(NULL);
}

BRect SheetView::PinnedCellRect(cell c) const
{
	BRect r = CellRect(c);
	if (fFrozenCols > 0 && c.h <= fFrozenCols)
		r.OffsetBy(Bounds().left, 0);
	if (fFrozenRows > 0 && c.v <= fFrozenRows)
		r.OffsetBy(0, Bounds().top);
	return r;
}

// Rettangolo della cella attiva, esteso a tutto l'intervallo se "c" e'
// l'angolo di una cella unita -- un solo posto per la formula, usato
// sia da Draw() per disegnare il riquadro di selezione sia da
// SetSelection/ExtendSelection per invalidare la zona giusta quando la
// selezione si sposta. Prima di questo metodo condiviso, l'invalidazione
// usava sempre PinnedCellRect grezzo (una sola cella) anche quando
// Draw() disegnava un riquadro esteso all'intervallo unito: spostando
// la selezione via da una cella unita, la parte del vecchio riquadro
// fuori dalla zona invalidata (larga una sola cella) non veniva mai
// ridisegnata, lasciando un "fantasma" del riquadro blu sullo schermo
// -- bug reale segnalato dall'utente subito dopo il fix del clic sulle
// celle unite.
BRect SheetView::ActiveCellRect(cell c) const
{
	BRect r = PinnedCellRect(c);
	if (fDoc)
	{
		range mergedRange;
		if (fDoc->GetMergedRange(c, &mergedRange))
		{
			r = PinnedCellRect(cell(mergedRange.left, mergedRange.top))
				| PinnedCellRect(cell(mergedRange.right, mergedRange.bottom));
		}
	}
	return r;
}

BRect SheetView::ImageFrame(const EmbeddedImage& img) const
{
	BRect anchorRect = CellRect(img.anchor);
	return BRect(anchorRect.left + img.offsetX, anchorRect.top + img.offsetY,
		anchorRect.left + img.offsetX + img.width - 1,
		anchorRect.top + img.offsetY + img.height - 1);
}

// Piccolo quadrato nell'angolo in basso a destra di ImageFrame, stesso
// principio di AutoFilterArrowRect: un solo posto per la formula usata
// sia da Draw() per disegnarla sia da MouseDown per riconoscere il clic.
BRect SheetView::ImageResizeHandle(const EmbeddedImage& img) const
{
	BRect frame = ImageFrame(img);
	const float kHandleSize = 8;
	return BRect(frame.right - kHandleSize, frame.bottom - kHandleSize,
		frame.right, frame.bottom);
}

// Stesso principio esatto di ImageResizeHandle sopra, ma su
// ChartObject::frame (gia' un BRect assoluto, non ancora+scarto come
// le immagini) invece di ImageFrame.
BRect SheetView::ChartResizeHandle(const ChartObject& obj) const
{
	const float kHandleSize = 8;
	return BRect(obj.frame.right - kHandleSize, obj.frame.bottom - kHandleSize,
		obj.frame.right, obj.frame.bottom);
}

// Stesso principio esatto di ChartResizeHandle sopra (Tier 4, slicer).
BRect SheetView::SlicerResizeHandle(const SlicerObject& obj) const
{
	const float kHandleSize = 8;
	return BRect(obj.frame.right - kHandleSize, obj.frame.bottom - kHandleSize,
		obj.frame.right, obj.frame.bottom);
}

// Striscia superiore del riquadro, altezza fissa: afferrarla trascina
// l'intero slicer (vedi MouseDown), il corpo sotto e' tutto pulsanti.
BRect SheetView::SlicerTitleBarRect(const SlicerObject& obj) const
{
	const float kTitleHeight = 22;
	return BRect(obj.frame.left, obj.frame.top,
		obj.frame.right, obj.frame.top + kTitleHeight);
}

// Un rettangolo per ogni valore distinto della colonna filtrata,
// impilati verticalmente sotto SlicerTitleBarRect -- vedi il commento
// piu' lungo nella dichiarazione in SheetView.h.
void SheetView::SlicerButtonRects(const SlicerObject& obj, std::vector<BRect>* outRects,
	std::vector<BString>* outValues) const
{
	outRects->clear();
	outValues->clear();

	std::vector<BString> values = UniqueColumnValues(obj.columnIndex);
	const float kButtonHeight = 20;
	float top = SlicerTitleBarRect(obj).bottom;
	for (size_t i = 0; i < values.size(); i++)
	{
		BRect r(obj.frame.left, top, obj.frame.right, top + kButtonHeight);
		outRects->push_back(r);
		outValues->push_back(values[i]);
		top += kButtonHeight;
	}
}

// Stesso principio esatto di ImageResizeHandle/ChartResizeHandle sopra,
// ma sull'angolo in basso a destra della selezione corrente (lo stesso
// "selOuter" gia' calcolato da Draw() per il riquadro blu di selezione,
// vedi SelectionRange/PinnedCellRect).
bool SheetView::SelectionBorderContains(BPoint where) const
{
	range selRange = SelectionRange();
	if (selRange.right > fFrozenCols && selRange.bottom > fFrozenRows) {
		selRange.left = (short)std::max((int)selRange.left, fFrozenCols + 1);
		selRange.top = (short)std::max((int)selRange.top, fFrozenRows + 1);
	}
	BRect r = PinnedCellRect(selRange.TopLeft()) | PinnedCellRect(selRange.BotRight());
	if (selRange.left == selRange.right && selRange.top == selRange.bottom)
		r = ActiveCellRect(fSelection);
	if (FillHandleRect().Contains(where))
		return false;
	BRect outer = r.InsetByCopy(-3.0f, -3.0f);
	BRect inner = r.InsetByCopy(3.0f, 3.0f);
	return outer.Contains(where) && !inner.Contains(where);
}

BRect SheetView::FillHandleRect() const
{
	range selRange = SelectionRange();
	if (selRange.right > fFrozenCols && selRange.bottom > fFrozenRows) {
		selRange.left = (short)std::max((int)selRange.left, fFrozenCols + 1);
		selRange.top = (short)std::max((int)selRange.top, fFrozenRows + 1);
	}
	BRect selOuter = PinnedCellRect(selRange.TopLeft()) | PinnedCellRect(selRange.BotRight());
	const float kHandleSize = 6;
	return BRect(selOuter.right - kHandleSize, selOuter.bottom - kHandleSize,
		selOuter.right, selOuter.bottom);
}

// Decodifica un blob PNG (o qualunque altro formato per cui esista un
// translator installato) in una BBitmap pronta per DrawBitmap -- di
// proprieta' del chiamante, che deve fare "delete". Nessuna cache:
// il file di gara reale che ha motivato questa fase ne ha una sola,
// piccola (vedi ROADMAP.md Fase 12), decodificarla a ogni ridisegno
// resta trascurabile.
BBitmap* DecodeImageBytes(const std::vector<uint8>& data)
{
	if (data.empty())
		return NULL;

	BMemoryIO memIO(&data[0], data.size());
	BBitmapStream stream;
	status_t err = BTranslatorRoster::Default()->Translate(&memIO, NULL, NULL,
		&stream, B_TRANSLATOR_BITMAP);
	if (err != B_OK)
		return NULL;

	BBitmap* bitmap = NULL;
	stream.DetachBitmap(&bitmap);
	return bitmap;
}

void SheetView::Draw(BRect updateRect)
{
	// Autocorrezione delle barre di scorrimento (vedi il commento su
	// fLastScrollBarViewport in SheetView.h): AttachedToWindow() e
	// FrameResized() da soli non garantiscono di girare DOPO che la
	// finestra ha raggiunto la sua dimensione finale (che nasce gia'
	// tale, senza un vero evento di ridimensionamento, vedi
	// MainWindow::MainWindow) -- Draw() invece scatta SEMPRE dopo,
	// mai prima, che l'area visibile sia quella vera.
	if (Parent())
	{
		BRect viewport = Parent()->Bounds();
		if (viewport != fLastScrollBarViewport)
		{
			fLastScrollBarViewport = viewport;
			FixupScrollBars();
		}
	}

	// Formattazione condizionale VIVA (Fase 13): valutata di nuovo a
	// ogni ridisegno, contro i valori CORRENTI delle celle -- non una
	// volta sola all'import come prima (vedi ROADMAP.md). Calcolata
	// UNA volta qui, non per ogni banda/cella: DrawCellBand puo' essere
	// chiamata piu' volte in un solo Draw() (riquadro scorrevole piu'
	// eventuali bande congelate), tutte devono vedere lo stesso
	// istante di calcolo.
	if (fDoc && !fDoc->GetConditionalFormatRules().empty()) {
		fCondFormatColors = fDoc->EvaluateConditionalFormatting();
		fCondFormatDataBars = fDoc->EvaluateDataBarFormatting();
		fCondFormatIcons = fDoc->EvaluateIconSetFormatting();
	} else {
		fCondFormatColors.clear();
		fCondFormatDataBars.clear();
		fCondFormatIcons.clear();
	}

	BRect dataClip = updateRect;
	if (!fSuppressPrintHeaders) {
		if (dataClip.left < Bounds().left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth)) dataClip.left = Bounds().left + (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth);
		if (dataClip.top < Bounds().top + fPrintTopInset + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight)) dataClip.top = Bounds().top + fPrintTopInset + (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight);
	}
	BRegion dataRegion(dataClip);
	ConstrainClippingRegion(&dataRegion);
	SetHighColor(255, 255, 255);
	FillRect(updateRect);

	// Riquadro scorrevole: sempre le colonne/righe DOPO quelle
	// congelate (fFrozenCols/fFrozenRows sono 0 quando Blocca riquadri
	// non e' attivo, quindi qui non cambia nulla rispetto a prima).
	int firstCol = std::max(fFrozenCols + 1, ColumnAtX(updateRect.left - (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth)));
	int lastCol = std::min((int)kColCount, ColumnAtX(updateRect.right - (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth)) + 1);
	int firstRow = std::max(fFrozenRows + 1, RowAtY(updateRect.top - (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight)));
	int lastRow = std::min((int)kRowCount, RowAtY(updateRect.bottom - (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight)) + 1);
	DrawCellBand(updateRect, firstCol, lastCol, firstRow, lastRow, 0, 0);
	ConstrainClippingRegion(&dataRegion);

	// Contorno delle formule spill (Fase 29, SEQUENCE): un riquadro
	// sottile grigio chiaro intorno all'intero intervallo che una
	// formula come "=SEQUENCE(3,1)" ha riempito, stessa convenzione
	// visiva di Excel -- distingue le celle "possedute" da una formula
	// altrove da un valore digitato a mano. Semplificazione dichiarata:
	// disegnato solo se la cella OWNER (l'angolo in alto a sinistra,
	// con la formula vera) e' nell'intervallo visibile in questo
	// passaggio -- scorrendo fino a vedere solo il MEZZO di uno spill
	// molto lungo senza il suo owner, il contorno non compare. Nessun
	// costo aggiuntivo di query: GetSpillRange su una cella che non e'
	// owner di nulla restituisce semplicemente un range non valido.
	if (fDoc)
	{
		SetHighColor(180, 180, 180);
		for (int row = firstRow; row <= lastRow; row++)
		{
			for (int col = firstCol; col <= lastCol; col++)
			{
				range spillRange = fDoc->GetSpillRange(cell(col, row));
				if (!spillRange.IsValid())
					continue;
				if (spillRange.left == spillRange.right && spillRange.top == spillRange.bottom)
					continue; // una sola cella: nessuno spill davvero visibile da segnare
				BRect spillRect = PinnedCellRect(spillRange.TopLeft())
					| PinnedCellRect(spillRange.BotRight());
				StrokeRect(spillRect);
			}
		}
	}

	// Traccia precedenti/dipendenti (Formula auditing views): frecce fra
	// la cella attiva e le celle in fPrecedentTargets/fDependentTargets,
	// ricalcolate da RefreshTraceArrows a ogni cambio di selezione (vedi
	// il commento li'). Celle fuori dall'area visibile non richiedono
	// nessun controllo: Haiku ritaglia StrokeLine da solo sulla regione
	// di clipping corrente della vista.
	if ((fShowPrecedents || fShowDependents) && fDoc)
	{
		BRect activeR = ActiveCellRect(fSelection);
		BPoint activeCenter((activeR.left + activeR.right) / 2, (activeR.top + activeR.bottom) / 2);
		SetPenSize(1);
		for (size_t i = 0; i < fPrecedentTargets.size(); i++)
		{
			BRect r = PinnedCellRect(fPrecedentTargets[i]);
			BPoint from((r.left + r.right) / 2, (r.top + r.bottom) / 2);
			DrawTraceArrow(from, activeCenter);
		}
		for (size_t i = 0; i < fDependentTargets.size(); i++)
		{
			BRect r = PinnedCellRect(fDependentTargets[i]);
			BPoint to((r.left + r.right) / 2, (r.top + r.bottom) / 2);
			DrawTraceArrow(activeCenter, to);
		}
	}

	BRect bounds = Bounds();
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
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_COMPOSITE);
		SetHighColor(80, 130, 220, 60);
		BRegion tint(selOuter);
		tint.Exclude(activeRect);
		FillRegion(&tint);
		SetDrawingMode(B_OP_COPY);
	}

	if (selOuter.left < 1.0f) selOuter.left = 1.0f;
	if (activeRect.left < 1.0f) activeRect.left = 1.0f;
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
	if (fShowPageBreaks && fPageBreakW > 20.0f && fPageBreakH > 20.0f)
	{
		float x0 = (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth);
		float y0 = (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight);
		SetHighColor(30, 110, 220);
		SetLowColor(255, 255, 255);
		SetPenSize(2.0f);
		for (float px = x0 + fPageBreakW; px <= updateRect.right + 2.0f; px += fPageBreakW)
			if (px >= updateRect.left - 2.0f)
				StrokeLine(BPoint(px, updateRect.top), BPoint(px, updateRect.bottom), B_MIXED_COLORS);
		for (float py = y0 + fPageBreakH; py <= updateRect.bottom + 2.0f; py += fPageBreakH)
			if (py >= updateRect.top - 2.0f)
				StrokeLine(BPoint(updateRect.left, py), BPoint(updateRect.right, py), B_MIXED_COLORS);
		SetPenSize(1.0f);
	}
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
	if (fDraggingRange && fDragTargetRange.IsValid())
	{
		BRect dstRect = PinnedCellRect(fDragTargetRange.TopLeft())
			| PinnedCellRect(fDragTargetRange.BotRight());
		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_COMPOSITE);
		SetHighColor(40, 165, 95, 45);
		FillRect(dstRect);
		SetDrawingMode(B_OP_COPY);
		SetHighColor(30, 145, 75);
		SetPenSize(2.0f);
		StrokeRect(dstRect);
		SetPenSize(1.0f);
	}
	if (fAutoFilling)
	{
		BRect previewRect = PinnedCellRect(fAutoFillPreviewRange.TopLeft())
			| PinnedCellRect(fAutoFillPreviewRange.BotRight());
		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_COMPOSITE);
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
			if (seriesCount > 0 && obj.type != ePieChart && obj.type != eDoughnutChart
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
						else if (obj.type == eRadarChart)
							DrawRadarChart(v, f, multi, obj.title);
						else if (obj.type == eStackedColumnChart)
							DrawStackedColumnChart(v, f, multi, obj.title);
						else if (obj.type == eStackedBarChart)
							DrawStackedBarChart(v, f, multi, obj.title);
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
	if (!fSuppressPrintHeaders && (!fColHeaderView || fPrintGridOverride))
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
	if (!IsFocus()) MakeFocus(true);
	if (MainWindow* mw = dynamic_cast<MainWindow*>(Window())) mw->SyncAutoFilterFromPane(this);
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

	if (fShowPageBreaks && fPageBreakW > 20.0f && fPageBreakH > 20.0f) {
		float x0 = (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth);
		float y0 = (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight);
		if (fabs(where.x - (x0 + fPageBreakW)) <= 5.0f) {
			fDragPageBreakAxis = 1; SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS); return;
		}
		if (fabs(where.y - (y0 + fPageBreakH)) <= 5.0f) {
			fDragPageBreakAxis = 2; SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS); return;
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
		fDragTargetRange = range(0, 0, -1, -1);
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

	if (clicks >= 2) {
		if (MainWindow* mw = dynamic_cast<MainWindow*>(Window()))
			if (mw->TryPivotDrillDown(c)) return;
		StartEditing(c);
	}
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
	if (fDragPageBreakAxis != 0) {
		int axis = fDragPageBreakAxis; fDragPageBreakAxis = 0;
		if (Window()) {
			BMessage m('pbsc');
			double pct = (axis == 1) ? (539.0 / std::max(40.0f, fPageBreakW) * 100.0) : (786.0 / std::max(24.0f, fPageBreakH) * 100.0);
			m.AddDouble("scalePercent", std::max(10.0, std::min(400.0, round(pct))));
			Window()->PostMessage(&m);
		}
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
	if (fDraggingRange)
	{
		fDraggingRange = false;
		range src = fDragSourceRange, dst = fDragTargetRange;
		fDragTargetRange = range(0, 0, -1, -1);
		bool copyMode = (modifiers() & (B_CONTROL_KEY | B_COMMAND_KEY)) != 0;
		if (fDoc && dst.IsValid() && (dst.left != src.left || dst.top != src.top)
			&& GuardProtectedEdit(dst) && (copyMode || GuardProtectedEdit(src)))
		{
			SaveUndoState(UnionRange(src, dst));
			int w = src.right - src.left + 1, h = src.bottom - src.top + 1;
			struct MovedCell { bool hasF; std::string form; Value val; CellStyle st; std::string link; };
			std::vector<MovedCell> buf(w * h);
			for (int r = 0; r < h; r++) {
				for (int c = 0; c < w; c++) {
					cell sc(src.left + c, src.top + r); MovedCell& m = buf[r * w + c];
					m.hasF = (fDoc->GetCellFormula(sc) != NULL);
					if (m.hasF) { char fb[4000]; fDoc->GetCellFormula(sc, fb, sizeof(fb), false); m.form = std::string("=") + fb; }
					else fDoc->GetValue(sc, m.val);
					fDoc->GetCellStyle(sc, m.st); m.link = fDoc->GetHyperlink(sc);
					if (!copyMode) fDoc->DisposeCell(sc);
				}
			}
			for (int r = 0; r < h; r++) {
				for (int c = 0; c < w; c++) {
					cell dc(dst.left + c, dst.top + r); MovedCell& m = buf[r * w + c];
					fDoc->DisposeCell(dc);
					if (m.hasF) { try { TryToParseString(m.form.c_str(), dc, fDoc, true); } catch (...) {} }
					else if (m.val.fType != eNoData) fDoc->NewCell(dc, m.val, NULL);
					fDoc->SetCellStyle(dc, m.st);
					if (!m.link.empty()) fDoc->SetHyperlink(dc, m.link);
				}
			}
			RecalculateOwningWorkbook(UnionRange(src, dst));
			SetSelection(dst.TopLeft()); ExtendSelection(dst.BotRight());
			NotifySelectionChanged(); NotifyDocumentChanged();
		}
		Invalidate();
	}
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

static std::map<std::pair<CContainer*, uint32>, BString> sFormulaSyntaxErrors;
static std::map<std::pair<CContainer*, uint32>, BString> sFormulaRawDrafts;

void SheetView::MouseMoved(BPoint where, uint32 code, const BMessage* dragMessage)
{
	if (fDragPageBreakAxis == 1) {
		float x0 = (fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth);
		int col = ColumnAtX(std::max(40.0f, where.x - x0));
		float leftO = fColOffsets[col - 1], rightO = fColOffsets[col];
		float snapped = (fabs((where.x - x0) - leftO) < fabs((where.x - x0) - rightO) && col > 1) ? leftO : rightO;
		if (snapped >= 40.0f && fabs(snapped - fPageBreakW) > 0.5f) { fPageBreakW = snapped; Invalidate(); }
		return;
	}
	if (fDragPageBreakAxis == 2) {
		float y0 = (fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight);
		int row = RowAtY(std::max(24.0f, where.y - y0));
		float topO = fRowOffsets[row - 1], botO = fRowOffsets[row];
		float snapped = (fabs((where.y - y0) - topO) < fabs((where.y - y0) - botO) && row > 1) ? topO : botO;
		if (snapped >= 24.0f && fabs(snapped - fPageBreakH) > 0.5f) { fPageBreakH = snapped; Invalidate(); }
		return;
	}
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
	if (fDraggingRange)
	{
		cell c = CellAt(where);
		int w = fDragSourceRange.right - fDragSourceRange.left;
		int h = fDragSourceRange.bottom - fDragSourceRange.top;
		int nl = std::max(1, std::min((int)kColCount - w, c.h - fDragGrabOffset.h));
		int nt = std::max(1, std::min((int)kRowCount - h, c.v - fDragGrabOffset.v));
		range next(nl, nt, nl + w, nt + h);
		if ((next.left != fDragSourceRange.left || next.top != fDragSourceRange.top)
			&& (next.left != fDragTargetRange.left || next.top != fDragTargetRange.top)) {
			fDragTargetRange = next;
			ScrollToShowRect(PinnedCellRect(next.TopLeft()) | PinnedCellRect(next.BotRight()));
			Invalidate();
		}
		return;
	}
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
		else if (fShowPageBreaks && fPageBreakW > 20.0f && fabs(where.x - ((fColHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderWidth) + fPageBreakW)) <= 5.0f)
			hoverCursor = 1;
		else if (fShowPageBreaks && fPageBreakH > 20.0f && fabs(where.y - ((fRowHeaderView && !fPrintGridOverride ? 0.0f : (float)kHeaderHeight) + fPageBreakH)) <= 5.0f)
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
			std::pair<CContainer*, uint32> ek(fDoc, ((uint32)hover.v << 16) | (uint16)hover.h);
			if (hover.h != 0 && fDoc && sFormulaSyntaxErrors.count(ek)) {
				BString tip("Błąd w formule: "); tip << sFormulaRawDrafts[ek] << "\n" << sFormulaSyntaxErrors[ek];
				SetToolTip(WrapCommentTip(tip.String()).c_str());
			} else if (hover.h == 0 || !fDoc || !fDoc->HasComment(hover))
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

	if (!HandleKey(bytes[0], (mods & (B_CONTROL_KEY | B_COMMAND_KEY)) != 0, (mods & B_SHIFT_KEY) != 0))
		BView::KeyDown(bytes, numBytes);
}

bool SheetView::HandleKey(char key, bool ctrl, bool shift)
{
	cell c = fSelection;
	switch (key)
	{
		case B_UP_ARROW:
		case B_DOWN_ARROW:
		case B_LEFT_ARROW:
		case B_RIGHT_ARROW:
		{
			int dh = (key == B_RIGHT_ARROW) ? 1 : (key == B_LEFT_ARROW ? -1 : 0);
			int dv = (key == B_DOWN_ARROW) ? 1 : (key == B_UP_ARROW ? -1 : 0);
			if (ctrl && fDoc) {
				auto nonEmpty = [&](int col, int row) -> bool {
					if (col < 1 || col > kColCount || row < 1 || row > kRowCount) return false;
					return FormattedCellText(cell(col, row)).Length() > 0;
				};
				int nc = c.h + dh, nr = c.v + dv;
				if (nc >= 1 && nc <= kColCount && nr >= 1 && nr <= kRowCount) {
					if (nonEmpty(c.h, c.v) && nonEmpty(nc, nr)) {
						while (nc + dh >= 1 && nc + dh <= kColCount && nr + dv >= 1 && nr + dv <= kRowCount && nonEmpty(nc + dh, nr + dv)) {
							nc += dh; nr += dv;
						}
					} else {
						while (nc >= 1 && nc <= kColCount && nr >= 1 && nr <= kRowCount && !nonEmpty(nc, nr)) {
							if (nc + dh < 1 || nc + dh > kColCount || nr + dv < 1 || nr + dv > kRowCount) break;
							nc += dh; nr += dv;
						}
					}
					c.Set(nc, nr);
				}
			} else {
				c.h += dh; c.v += dv;
			}
			if (shift) ExtendSelection(c); else SetSelection(c);
			return true;
		}
		case B_RETURN:
			if (shift) c.v--; else c.v++;
			SetSelection(c);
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
				SaveAutoFilterUndoState();
				int32 cop = 0; BString cval; message->FindInt32("condOp", &cop); message->FindString("condVal", &cval);
				if (cop > 0) fFilterCondState[col] = std::make_pair(cop, cval); else fFilterCondState.erase(col);
				std::vector<BString>& hv = fFilterHiddenValues[col];
				hv.clear();
				BString s;
				for (int32 i = 0; message->FindString("hiddenVal", i, &s) == B_OK; i++)
					hv.push_back(s);
				RecomputeAutoFilterVisibility();
				if (MainWindow* mw = dynamic_cast<MainWindow*>(Window())) mw->SyncAutoFilterFromPane(this);
			}
			break;
		}
		case kMsgAutoFilterClearAll:
			SaveAutoFilterUndoState();
			ClearColumnFilters();
			if (MainWindow* mw = dynamic_cast<MainWindow*>(Window())) mw->SyncAutoFilterFromPane(this);
			break;
		case kMsgAutoFilterSort:
		{
			int32 col = -1; bool asc = true;
			if (message->FindInt32("col", &col) == B_OK && fHasAutoFilter && fDoc) {
				message->FindBool("asc", &asc);
				int bottom = AutoFilterDataBottom();
				if (bottom > fAutoFilterRange.top + 1) {
					if (fAutoFilterSortCol == col && fAutoFilterSortAsc == asc) {
						SaveAutoFilterUndoState();
						if (fHasPreSortSnap) { ApplySnapshot(fPreSortSnap); fHasPreSortSnap = false; }
						fAutoFilterSortCol = -1;
						RecomputeAutoFilterVisibility(); Invalidate(); NotifyDocumentChanged();
						break;
					}
					SaveAutoFilterUndoState();
					if (!fHasPreSortSnap) {
						fPreSortSnap = CaptureSnapshot(range(fAutoFilterRange.left, fAutoFilterRange.top + 1, fAutoFilterRange.right, bottom));
						fHasPreSortSnap = true;
					}
					fAutoFilterSortCol = col; fAutoFilterSortAsc = asc;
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
					if (MainWindow* mw = dynamic_cast<MainWindow*>(Window())) mw->SyncAutoFilterFromPane(this);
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
		std::pair<CContainer*, uint32> errKey(fDoc, ((uint32)c.v << 16) | (uint16)c.h);
		if (sFormulaRawDrafts.count(errKey))
			strlcpy(text, sFormulaRawDrafts[errKey].String(), sizeof(text));
		else if (fDoc->GetCellFormula(c) != NULL)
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


static BString DiagnoseFormulaSyntaxError(const char* expr) {
	BString s(expr ? expr : "");
	int openP = 0, closeP = 0; bool inQ = false;
	for (int32 i = 0; i < s.Length(); i++) {
		char c = s.ByteAt(i);
		if (c == '"') inQ = !inQ;
		if (!inQ) { if (c == '(') openP++; else if (c == ')') closeP++; }
	}
	if (openP != closeP)
		return BString("Niezgodna liczba nawiasów '(' i ')' w formule.");
	char badDec = (gDecimalPoint == '.') ? ',' : '.';
	inQ = false;
	for (int32 i = 1; i + 1 < s.Length(); i++) {
		char c = s.ByteAt(i);
		if (c == '"') inQ = !inQ;
		if (!inQ && c == badDec && isdigit((unsigned char)s.ByteAt(i - 1)) && isdigit((unsigned char)s.ByteAt(i + 1))) {
			BString msg("Nieprawidłowy separator dziesiętny '");
			msg << badDec << "' — w tym arkuszu separatorem dziesiętnym jest '" << gDecimalPoint
				<< "', a separatorem argumentów funkcji jest '" << gListSeparator << "'.";
			return msg;
		}
	}
	return BString("Błąd składni formuły — sprawdź nazwy funkcji, separatory argumentów oraz cudzysłowy.");
}

BString SheetView::FormulaDraftForCell(cell c) const
{
	std::pair<CContainer*, uint32> ek(fDoc, ((uint32)c.v << 16) | (uint16)c.h);
	auto it = sFormulaRawDrafts.find(ek);
	return (it != sFormulaRawDrafts.end()) ? it->second : BString();
}

void SheetView::CommitFormulaText(cell targetCell, const char* rawText)
{
	if (!fDoc) return;
	SaveUndoState(targetCell);
	std::pair<CContainer*, uint32> key(fDoc, ((uint32)targetCell.v << 16) | (uint16)targetCell.h);
	sFormulaSyntaxErrors.erase(key);
	sFormulaRawDrafts.erase(key);
	BString finalExpr(rawText ? rawText : "");
	try {
		TryToParseString(finalExpr.String(), targetCell, fDoc, true);
		BString trimmedUrl(finalExpr); trimmedUrl.Trim();
		if (trimmedUrl.FindFirst(' ') < 0 && trimmedUrl.FindFirst('\t') < 0
			&& (trimmedUrl.IFindFirst("http://") == 0 || trimmedUrl.IFindFirst("https://") == 0 || trimmedUrl.IFindFirst("mailto:") == 0))
			fDoc->SetHyperlink(targetCell, trimmedUrl.String());
	} catch (...) {
		if (finalExpr.Length() > 0 && finalExpr.ByteAt(0) == '=') {
			fDoc->NewCell(targetCell, Value("#BŁĄD!"), NULL);
			sFormulaSyntaxErrors[key] = DiagnoseFormulaSyntaxError(finalExpr.String());
			sFormulaRawDrafts[key] = finalExpr;
		}
	}
	RecalculateOwningWorkbook(&targetCell);
	NotifyDocumentChanged();
	Invalidate(CellRect(targetCell));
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
		CommitFormulaText(editedCell, finalExpr.String());
	}

	BRect edDirty = editor->Frame().InsetByCopy(-4, -4);
	editor->RemoveSelf();
	delete editor;
	Invalidate(edDirty);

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
	float sx = roundf(Bounds().left);
	int fc = std::max(fFrozenCols + 1, ColumnAtX(Bounds().left)), lc = std::min((int)kColCount, ColumnAtX(Bounds().left + b.Width()) + 1);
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
	float sy = roundf(Bounds().top);
	int fr = std::max(fFrozenRows + 1, RowAtY(Bounds().top + (fFrozenRows > 0 ? fRowOffsets[fFrozenRows] : 0))), lr = std::min((int)kRowCount, RowAtY(Bounds().top + b.Height()) + 1);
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
	float sx = roundf(Bounds().left);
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
	float sy = roundf(Bounds().top);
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

void SheetView::DrawExternalFrozenCorner(BView* v, BRect)
{
	BRect b = v->Bounds();
	v->SetHighColor(230, 230, 230); v->FillRect(b);
	float y = 0.0f;
	for (int r = 1; r <= fFrozenRows; r++) {
		if (fRowHidden[r - 1]) continue;
		float rh = roundf(fRowHeights[r - 1] * fZoom);
		v->SetHighColor(0, 0, 0); v->SetLowColor(230, 230, 230);
		char n[16]; snprintf(n, sizeof(n), "%d", r);
		v->DrawString(n, BPoint(4, y + rh - 5));
		y += rh;
		v->SetHighColor(195, 195, 195); v->StrokeLine(BPoint(0, y - 1), BPoint(b.right, y - 1));
	}
	v->SetHighColor(195, 195, 195); v->StrokeLine(BPoint(b.right, 0), BPoint(b.right, b.bottom));
	if (fDoc && fFrozenCols > 0) {
		float x = 48.0f;
		for (int c = 1; c <= fFrozenCols; c++) {
			if (fColHidden[c - 1]) continue;
			float cw = roundf(fColWidths[c - 1] * fZoom);
			float ry = 0.0f;
			for (int r = 1; r <= fFrozenRows; r++) {
				if (fRowHidden[r - 1]) continue;
				float rh = roundf(fRowHeights[r - 1] * fZoom);
				BRect cr(x, ry, x + cw, ry + rh);
				CellStyle cs; fDoc->GetCellStyle(cell(c, r), cs);
				v->SetHighColor(cs.fLowColor); v->FillRect(cr);
				v->SetHighColor(220, 220, 220); v->StrokeRect(cr);
				BString txt = FormattedCellText(cell(c, r));
				if (txt.Length() > 0) {
					v->SetHighColor(cs.fHighColor); v->SetLowColor(cs.fLowColor);
					gFontSizeTable.SetFontID(v, cs.fFont);
					v->DrawString(txt.String(), BPoint(cr.left + 3, cr.bottom - 5));
				}
				ry += rh;
			}
			x += cw;
		}
		v->SetHighColor(45, 95, 180); v->SetPenSize(2.0f); v->StrokeLine(BPoint(b.right, 0), BPoint(b.right, b.bottom)); v->SetPenSize(1.0f);
	}
	v->SetHighColor(45, 95, 180); v->SetPenSize(2.0f); v->StrokeLine(BPoint(0, b.bottom), BPoint(b.right, b.bottom)); v->SetPenSize(1.0f);
}

void SheetView::HandleExternalFrozenCornerMouseDown(BView*, BPoint w)
{
	float y = 0.0f;
	for (int r = 1; r <= fFrozenRows; r++) {
		if (fRowHidden[r - 1]) continue;
		float rh = roundf(fRowHeights[r - 1] * fZoom);
		if (w.y >= y && w.y < y + rh) { SetSelection(cell(kColCount, r)); ExtendSelection(cell(1, r)); return; }
		y += rh;
	}
}

void SheetView::DrawExternalFrozenTop(BView* v, BRect)
{
	BRect b = v->Bounds();
	if (b.Width() < 0 || b.Height() < 0) return;
	BBitmap bmp(b, B_RGB32, true);
	BView* ov = new BView(b, "ftBuf", B_FOLLOW_NONE, 0);
	if (bmp.Lock()) {
		bmp.AddChild(ov);
		ov->SetHighColor(255, 255, 255); ov->FillRect(b);
		if (fDoc && fFrozenRows > 0) {
			float sx = roundf(Bounds().left);
			int fc = std::max(fFrozenCols + 1, ColumnAtX(sx)), lc = std::min((int)kColCount, ColumnAtX(sx + b.Width()) + 1);
			float y = 0.0f;
			for (int r = 1; r <= fFrozenRows; r++) {
				if (fRowHidden[r - 1]) continue;
				float rh = roundf(fRowHeights[r - 1] * fZoom);
				for (int c = fc; c <= lc; c++) {
					if (fColHidden[c - 1]) continue;
					float x1 = roundf(fColOffsets[c - 1] - sx), x2 = roundf(fColOffsets[c] - sx);
					BRect cr(x1, y, x2, y + rh);
					CellStyle cs; fDoc->GetCellStyle(cell(c, r), cs);
					ov->SetHighColor(cs.fLowColor); ov->FillRect(cr);
					ov->SetHighColor(220, 220, 220); ov->StrokeRect(cr);
					BString txt = FormattedCellText(cell(c, r));
					if (txt.Length() > 0) {
						ov->SetHighColor(cs.fHighColor); ov->SetLowColor(cs.fLowColor);
						gFontSizeTable.SetFontID(ov, cs.fFont);
						float tx = cr.left + 3;
						if (cs.fAlignment == eAlignCenter) tx = cr.left + (cr.Width() - ov->StringWidth(txt.String())) * 0.5f;
						else if (cs.fAlignment == eAlignRight) tx = cr.right - ov->StringWidth(txt.String()) - 3;
						BRegion rc(cr); ov->ConstrainClippingRegion(&rc);
						ov->DrawString(txt.String(), BPoint(tx, cr.bottom - 5));
						ov->ConstrainClippingRegion(NULL);
					}
				}
				y += rh;
			}
		}
		ov->SetHighColor(45, 95, 180); ov->SetPenSize(2.0f); ov->StrokeLine(BPoint(0, b.bottom), BPoint(b.right, b.bottom)); ov->SetPenSize(1.0f);
		ov->Sync(); bmp.RemoveChild(ov); bmp.Unlock();
		v->DrawBitmap(&bmp, BPoint(0, 0));
	}
	delete ov;
}

void SheetView::HandleExternalFrozenTopMouseDown(BView*, BPoint w)
{
	float sx = roundf(Bounds().left); int col = ColumnAtX(w.x + sx);
	float y = 0.0f;
	for (int r = 1; r <= fFrozenRows; r++) {
		if (fRowHidden[r - 1]) continue;
		float rh = roundf(fRowHeights[r - 1] * fZoom);
		if (w.y >= y && w.y < y + rh) { SetSelection(cell(col, r)); MakeFocus(true); return; }
		y += rh;
	}
}

void SheetView::DrawExternalFrozenLeft(BView* v, BRect)
{
	BRect b = v->Bounds();
	if (b.Width() < 0 || b.Height() < 0) return;
	BBitmap bmp(b, B_RGB32, true);
	BView* ov = new BView(b, "flBuf", B_FOLLOW_NONE, 0);
	if (bmp.Lock()) {
		bmp.AddChild(ov);
		ov->SetHighColor(255, 255, 255); ov->FillRect(b);
		if (fDoc && fFrozenCols > 0) {
			float sy = roundf(Bounds().top);
			int fr = std::max(fFrozenRows + 1, RowAtY(sy)), lr = std::min((int)kRowCount, RowAtY(sy + b.Height()) + 1);
			float x = 0.0f;
			for (int c = 1; c <= fFrozenCols; c++) {
				if (fColHidden[c - 1]) continue;
				float cw = roundf(fColWidths[c - 1] * fZoom);
				for (int r = fr; r <= lr; r++) {
					if (fRowHidden[r - 1]) continue;
					float y1 = roundf(fRowOffsets[r - 1] - sy), y2 = roundf(fRowOffsets[r] - sy);
					BRect cr(x, y1, x + cw, y2);
					CellStyle cs; fDoc->GetCellStyle(cell(c, r), cs);
					ov->SetHighColor(cs.fLowColor); ov->FillRect(cr);
					ov->SetHighColor(220, 220, 220); ov->StrokeRect(cr);
					BString txt = FormattedCellText(cell(c, r));
					if (txt.Length() > 0) {
						ov->SetHighColor(cs.fHighColor); ov->SetLowColor(cs.fLowColor);
						gFontSizeTable.SetFontID(ov, cs.fFont);
						float tx = cr.left + 3;
						if (cs.fAlignment == eAlignCenter) tx = cr.left + (cr.Width() - ov->StringWidth(txt.String())) * 0.5f;
						else if (cs.fAlignment == eAlignRight) tx = cr.right - ov->StringWidth(txt.String()) - 3;
						BRegion rc(cr); ov->ConstrainClippingRegion(&rc);
						ov->DrawString(txt.String(), BPoint(tx, cr.bottom - 5));
						ov->ConstrainClippingRegion(NULL);
					}
				}
				x += cw;
			}
		}
		ov->SetHighColor(45, 95, 180); ov->SetPenSize(2.0f); ov->StrokeLine(BPoint(b.right, 0), BPoint(b.right, b.bottom)); ov->SetPenSize(1.0f);
		ov->Sync(); bmp.RemoveChild(ov); bmp.Unlock();
		v->DrawBitmap(&bmp, BPoint(0, 0));
	}
	delete ov;
}

void SheetView::HandleExternalFrozenLeftMouseDown(BView*, BPoint w)
{
	float sy = roundf(Bounds().top); int row = RowAtY(w.y + sy);
	float x = 0.0f;
	for (int c = 1; c <= fFrozenCols; c++) {
		if (fColHidden[c - 1]) continue;
		float cw = roundf(fColWidths[c - 1] * fZoom);
		if (w.x >= x && w.x < x + cw) { SetSelection(cell(c, row)); MakeFocus(true); return; }
		x += cw;
	}
}

void SheetView::AutoFitSelectedColumns()
{
	if (!fDoc) return;
	range sel = SelectionRange(), db(0, 0, -1, -1);
	fDoc->GetBounds(db);
	if (db.left < 1 || db.top < 1 || db.right < db.left || db.bottom < db.top) return;
	int c1 = sel.left, c2 = sel.right;
	if (c1 == c2 && sel.top == sel.bottom) { c1 = db.left; c2 = db.right; }
	c1 = std::max(1, c1); c2 = std::min((int)kColCount, std::min((int)db.right, c2));
	for (int c = c1; c <= c2; c++) {
		float best = 44.0f;
		for (int r = db.top; r <= db.bottom; r++) {
			BString txt = FormattedCellText(cell(c, r));
			if (txt.Length() > 0) best = std::max(best, std::min(360.0f, be_bold_font->StringWidth(txt.String()) + 16.0f));
		}
		SetSingleColumnWidth(c, best);
	}
}
