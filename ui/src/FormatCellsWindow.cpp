#include <Bitmap.h>
#include <algorithm>
#include "FormatCellsWindow.h"
#include "ColorWindow.h"
#include "IconCatalog.h"
#include "FontMetrics.h"
#include "Formatter.h"
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <Font.h>
#include <GridView.h>
#include <GroupView.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <NumberFormat.h>
#include <PopUpMenu.h>
#include <StringView.h>
#include <TabView.h>
#include <TextControl.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "FormatCellsWindow"

static const uint32 kMsgFcPreview = 'fcpr';
static const uint32 kMsgFcApply = 'fcap';
static const uint32 kMsgFcAllBorders = 'fcab';
static const uint32 kMsgFcNoBorders = 'fcnb';
static const uint32 kMsgFcPickTextCol = 'fctc';
static const uint32 kMsgFcPickBgCol = 'fcbg';
static const uint32 kMsgFcPickBrdCol = 'fcbc';

class ColorTileView : public BView {
public:
	ColorTileView(const char* name, uint32 msgWhat, BMessenger target, const char* tip)
		: BView(name, B_WILL_DRAW), fWhat(msgWhat), fTarget(target) {
		fCol = {0, 0, 0, 255};
		SetExplicitMinSize(BSize(34, 22)); SetExplicitMaxSize(BSize(34, 22));
		SetToolTip(tip);
	}
	void SetColor(rgb_color c) { fCol = c; Invalidate(); }
	virtual void Draw(BRect) {
		BRect b = Bounds();
		SetHighColor(fCol); FillRect(b.InsetByCopy(1, 1));
		SetHighColor(120, 125, 132); StrokeRect(b);
	}
	virtual void MouseDown(BPoint) { fTarget.SendMessage(fWhat); }
private: uint32 fWhat; BMessenger fTarget; rgb_color fCol;
};

static void DrawAllBordersIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
	v->StrokeRect(BRect(2, 2, 13, 13)); v->StrokeRect(BRect(3, 3, 12, 12));
}
static void DrawNoBordersIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
	v->StrokeLine(BPoint(2, 2), BPoint(5, 2)); v->StrokeLine(BPoint(10, 2), BPoint(13, 2));
	v->StrokeLine(BPoint(2, 13), BPoint(5, 13)); v->StrokeLine(BPoint(10, 13), BPoint(13, 13));
	v->StrokeLine(BPoint(2, 2), BPoint(2, 5)); v->StrokeLine(BPoint(2, 10), BPoint(2, 13));
	v->StrokeLine(BPoint(13, 2), BPoint(13, 5)); v->StrokeLine(BPoint(13, 10), BPoint(13, 13));
}

class CellBorderBoxView : public BView {
public:
	CellBorderBoxView(BMessenger win) : BView("brdBox", B_WILL_DRAW), fWin(win), fT(false), fB(false), fL(false), fR(false), fTh(1) {
		fCol = {0, 0, 0, 255};
		SetExplicitMinSize(BSize(96, 72)); SetExplicitMaxSize(BSize(96, 72));
	}
	void SetState(bool t, bool b, bool l, bool r, int th, rgb_color c) { fT=t; fB=b; fL=l; fR=r; fTh=th; fCol=c; Invalidate(); }
	virtual void Draw(BRect) {
		BRect b = Bounds();
		SetHighColor(245, 247, 250); FillRect(b);
		SetHighColor(150, 155, 162); StrokeRect(b);
		BRect cell(18, 14, b.right - 18, b.bottom - 14);
		SetHighColor(210, 215, 222); StrokeRect(cell);
		SetHighColor(130, 135, 145);
		StrokeLine(BPoint(cell.left + 12, cell.top + 16), BPoint(cell.right - 12, cell.top + 16));
		StrokeLine(BPoint(cell.left + 12, cell.top + 25), BPoint(cell.right - 22, cell.top + 25));
		SetHighColor(fCol); SetPenSize((float)fTh);
		if (fT) StrokeLine(cell.LeftTop(), cell.RightTop());
		if (fB) StrokeLine(cell.LeftBottom(), cell.RightBottom());
		if (fL) StrokeLine(cell.LeftTop(), cell.LeftBottom());
		if (fR) StrokeLine(cell.RightTop(), cell.RightBottom());
		SetPenSize(1.0f);
	}
	virtual void MouseDown(BPoint w) {
		BRect b = Bounds();
		BMessage m('fcbr');
		if (w.y < 22) m.AddInt32("edge", 0);
		else if (w.y > b.bottom - 22) m.AddInt32("edge", 1);
		else if (w.x < 32) m.AddInt32("edge", 2);
		else if (w.x > b.right - 32) m.AddInt32("edge", 3);
		else return;
		fWin.SendMessage(&m);
	}
private: BMessenger fWin; bool fT, fB, fL, fR; int fTh; rgb_color fCol;
};

FormatCellsWindow::FormatCellsWindow(BMessenger target, int initialTab)
	: BWindow(BRect(180, 140, 620, 480), B_TRANSLATE("Formato celle"),
		B_FLOATING_WINDOW_LOOK, B_FLOATING_APP_WINDOW_FEEL,
		B_NOT_ZOOMABLE | B_NOT_RESIZABLE | B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS),
	fTarget(target), fSampleVal(1234.56)
{
	fTextColor = {0, 0, 0, 255}; fBgColor = {255, 255, 255, 255}; fBorderColor = {0, 0, 0, 255};
	BTabView* tabs = new BTabView("fcTabs", B_WIDTH_FROM_LABEL);
	tabs->SetExplicitMinSize(BSize(490, 275)); tabs->SetExplicitMaxSize(BSize(490, 260));

	// 1. Zakladka Liczby
	BPopUpMenu* catM = new BPopUpMenu("cat");
	const char* cats[] = { B_TRANSLATE("Generale"), B_TRANSLATE("Numero"), B_TRANSLATE("Valuta"), B_TRANSLATE("Percentuale"), B_TRANSLATE("Scientifico"), B_TRANSLATE("Data") };
	for (int i = 0; i < 6; i++) catM->AddItem(new BMenuItem(cats[i], new BMessage(kMsgFcPreview)));
	catM->ItemAt(0)->SetMarked(true);
	fCatField = new BMenuField("cat", B_TRANSLATE("Categoria:"), catM);
	fDecimalsField = new BTextControl("dec", B_TRANSLATE("Posizioni decimali:"), "2", new BMessage(kMsgFcPreview));
	fDecimalsField->SetModificationMessage(new BMessage(kMsgFcPreview));
	fThousandsBox = new BCheckBox("thou", B_TRANSLATE("Usa separatore migliaia"), new BMessage(kMsgFcPreview));
	fPreviewLabel = new BStringView("prev", "1 234,56"); fPreviewLabel->SetFont(be_bold_font);
	BGridView* tNum = new BGridView(8, 6); tNum->SetName(B_TRANSLATE("Numeri"));
	BLayoutBuilder::Grid<>(tNum).SetInsets(12)
		.Add(fCatField->CreateLabelLayoutItem(), 0, 0).Add(fCatField->CreateMenuBarLayoutItem(), 1, 0)
		.Add(fDecimalsField->CreateLabelLayoutItem(), 0, 1).Add(fDecimalsField->CreateTextViewLayoutItem(), 1, 1)
		.Add(fThousandsBox, 0, 2, 2, 1)
		.Add(new BStringView("pl", B_TRANSLATE("Anteprima:")), 0, 3).Add(fPreviewLabel, 1, 3).AddGlue(0, 4);
	tabs->AddTab(tNum);

	// 2. Polaczona zakladka: Czcionka i wyrownanie (z ikonami i probnikiem koloru)
	BPopUpMenu* fnM = new BPopUpMenu("fn");
	for (int32 i = 0; i < count_font_families(); i++) { font_family nm; if (get_font_family(i, &nm) == B_OK) fnM->AddItem(new BMenuItem(nm, NULL)); }
	if (fnM->CountItems() > 0) fnM->ItemAt(0)->SetMarked(true);
	fFontField = new BMenuField("fn", B_TRANSLATE("Carattere:"), fnM);
	BPopUpMenu* szM = new BPopUpMenu("sz");
	static const int kSz[] = {8,9,10,11,12,14,16,18,20,24,28,36,48,72};
	for (size_t i = 0; i < 14; i++) { char b[8]; snprintf(b, 8, "%d", kSz[i]); szM->AddItem(new BMenuItem(b, NULL)); }
	szM->ItemAt(4)->SetMarked(true);
	fSizeField = new BMenuField("sz", B_TRANSLATE("Dimensione:"), szM);

	fBoldBox = new BCheckBox("bld", B_TRANSLATE("Grassetto"), NULL);
	fItalicBox = new BCheckBox("ita", B_TRANSLATE("Corsivo"), NULL);
	fUnderlineBox = new BCheckBox("und", B_TRANSLATE("Sottolineato"), NULL);
	ColorTileView* txtTile = new ColorTileView("txtTile", kMsgFcPickTextCol, BMessenger(this), B_TRANSLATE("Colore testo" B_UTF8_ELLIPSIS));

	BPopUpMenu* haM = new BPopUpMenu("ha");
	const char* has[] = { B_TRANSLATE("Generale"), B_TRANSLATE("Sinistra"), B_TRANSLATE("Centro"), B_TRANSLATE("Destra") };
	for (int i = 0; i < 4; i++) haM->AddItem(new BMenuItem(has[i], NULL));
	haM->ItemAt(0)->SetMarked(true);
	fHAlignField = new BMenuField("ha", B_TRANSLATE("Orizzontale:"), haM);

	BPopUpMenu* vaM = new BPopUpMenu("va");
	const char* vas[] = { B_TRANSLATE("In alto"), B_TRANSLATE("Al centro"), B_TRANSLATE("In basso") };
	for (int i = 0; i < 3; i++) vaM->AddItem(new BMenuItem(vas[i], NULL));
	vaM->ItemAt(0)->SetMarked(true);
	fVAlignField = new BMenuField("va", B_TRANSLATE("Verticale:"), vaM);
	fWrapBox = new BCheckBox("wrap", B_TRANSLATE("A capo automatico"), NULL);

	BGridView* tFontAlign = new BGridView(8, 6); tFontAlign->SetName(B_TRANSLATE("Carattere e allineamento"));
	BLayoutBuilder::Grid<>(tFontAlign).SetInsets(12)
		.Add(fFontField->CreateLabelLayoutItem(), 0, 0).Add(fFontField->CreateMenuBarLayoutItem(), 1, 0, 2, 1)
		.Add(fSizeField->CreateLabelLayoutItem(), 0, 1).Add(fSizeField->CreateMenuBarLayoutItem(), 1, 1)
		.AddGroup(B_HORIZONTAL, 6, 2, 1, 1, 1).Add(new BStringView("ltc", B_TRANSLATE("Colore testo" B_UTF8_ELLIPSIS))).Add(txtTile).AddGlue().End()
		.AddGroup(B_HORIZONTAL, 10, 0, 2, 3, 1).Add(fBoldBox).Add(fItalicBox).Add(fUnderlineBox).AddGlue().End()
		.Add(fHAlignField->CreateLabelLayoutItem(), 0, 3).Add(fHAlignField->CreateMenuBarLayoutItem(), 1, 3, 2, 1)
		.Add(fVAlignField->CreateLabelLayoutItem(), 0, 4).Add(fVAlignField->CreateMenuBarLayoutItem(), 1, 4, 2, 1)
		.Add(fWrapBox, 0, 5, 3, 1);
	tabs->AddTab(tFontAlign);

	// 3. Obramowanie i tlo (z wyrownanymi w siatce probnikami kolorow)
	CellBorderBoxView* brdBox = new CellBorderBoxView(BMessenger(this));
	fTopBox = new BCheckBox("top", B_TRANSLATE("Superiore"), new BMessage(kMsgFcPreview));
	fBottomBox = new BCheckBox("bot", B_TRANSLATE("Inferiore"), new BMessage(kMsgFcPreview));
	fLeftBox = new BCheckBox("lft", B_TRANSLATE("Sinistro"), new BMessage(kMsgFcPreview));
	fRightBox = new BCheckBox("rgt", B_TRANSLATE("Destro"), new BMessage(kMsgFcPreview));
	BPopUpMenu* thM = new BPopUpMenu("th");
	const char* ths[] = { B_TRANSLATE("Sottile"), B_TRANSLATE("Medio"), B_TRANSLATE("Spesso") };
	for (int i = 0; i < 3; i++) thM->AddItem(new BMenuItem(ths[i], new BMessage(kMsgFcPreview)));
	thM->ItemAt(0)->SetMarked(true); fThickField = new BMenuField("th", B_TRANSLATE("Spessore:"), thM);
	fLockedBox = new BCheckBox("lck", B_TRANSLATE("Cella bloccata (protezione foglio)"), NULL);
	BButton* allB = new BButton("allB", NULL, new BMessage(kMsgFcAllBorders)); allB->SetToolTip(B_TRANSLATE("Tutti i bordi"));
	if (BBitmap* b = IconCatalog::RenderCustom(DrawAllBordersIcon, 20)) { allB->SetIcon(b); delete b; }
	BButton* noB = new BButton("noB", NULL, new BMessage(kMsgFcNoBorders)); noB->SetToolTip(B_TRANSLATE("Nessun bordo"));
	if (BBitmap* b = IconCatalog::RenderCustom(DrawNoBordersIcon, 20)) { noB->SetIcon(b); delete b; }
	ColorTileView* brdTile = new ColorTileView("brdTile", kMsgFcPickBrdCol, BMessenger(this), B_TRANSLATE("Colore bordo" B_UTF8_ELLIPSIS));
	ColorTileView* bgTile = new ColorTileView("bgTile", kMsgFcPickBgCol, BMessenger(this), B_TRANSLATE("Colore sfondo" B_UTF8_ELLIPSIS));

	BGridView* rightCol = new BGridView(8, 6);
	BLayoutBuilder::Grid<>(rightCol)
		.AddGroup(B_HORIZONTAL, 6, 0, 0, 2, 1).Add(allB).Add(noB).AddGlue().End()
		.Add(fThickField->CreateLabelLayoutItem(), 0, 1).Add(fThickField->CreateMenuBarLayoutItem(), 1, 1)
		.Add(new BStringView("lbc", B_TRANSLATE("Colore bordo" B_UTF8_ELLIPSIS)), 0, 2).Add(brdTile, 1, 2)
		.Add(new BStringView("lbg", B_TRANSLATE("Colore sfondo" B_UTF8_ELLIPSIS)), 0, 3).Add(bgTile, 1, 3)
		.AddGlue(0, 4);

	BGroupView* tBrd = new BGroupView(B_VERTICAL, 8); tBrd->SetName(B_TRANSLATE("Bordi e sfondo"));
	BLayoutBuilder::Group<>(tBrd).SetInsets(12)
		.AddGroup(B_HORIZONTAL, 18)
			.AddGroup(B_VERTICAL, 2)
				.AddGroup(B_HORIZONTAL).AddGlue().Add(fTopBox).AddGlue().End()
				.AddGroup(B_HORIZONTAL, 6).Add(fLeftBox).Add(brdBox).Add(fRightBox).End()
				.AddGroup(B_HORIZONTAL).AddGlue().Add(fBottomBox).AddGlue().End()
			.End()
			.Add(rightCol)
		.End()
		.Add(fLockedBox).AddGlue();
	tabs->AddTab(tBrd);

	BButton* applyBtn = new BButton("apply", B_TRANSLATE("Applica"), new BMessage(kMsgFcApply)); applyBtn->MakeDefault(true);
	if (initialTab >= 0 && initialTab < 3) tabs->Select(initialTab);
	BLayoutBuilder::Group<>(this, B_VERTICAL, 8).SetInsets(10).Add(tabs).AddGroup(B_HORIZONTAL).AddGlue().Add(applyBtn).End();
}

void FormatCellsWindow::LoadFromStyle(const CellStyle& cs, double sampleVal) {
	fSampleVal = sampleVal; int kind = cs.fFormat & 0x000F;
	int catIdx = (kind == eFixed) ? 1 : (kind == eCurrency ? 2 : (kind == ePercent ? 3 : (kind == eScientific ? 4 : 0)));
	if (BMenuItem* it = fCatField->Menu()->ItemAt(catIdx)) it->SetMarked(true);
	CFormatter cf(cs.fFormat); char db[16]; snprintf(db, 16, "%d", cf.Digits()); fDecimalsField->SetText(db);
	fThousandsBox->SetValue(cf.Commas() ? B_CONTROL_ON : B_CONTROL_OFF);
	if (BMenuItem* it = fHAlignField->Menu()->ItemAt(std::max(0, std::min(3, (int)cs.fAlignment)))) it->SetMarked(true);
	if (BMenuItem* it = fVAlignField->Menu()->ItemAt(std::max(0, std::min(2, (int)cs.fVerticalAlignment)))) it->SetMarked(true);
	fWrapBox->SetValue(cs.fWrapText ? B_CONTROL_ON : B_CONTROL_OFF);
	font_family fam; font_style sty; float sz = be_plain_font->Size();
	if (cs.fFont >= 0 && (unsigned long)cs.fFont < gFontSizeTable.Count()) gFontSizeTable.GetFontInfo(cs.fFont, &fam, &sty, &sz, NULL);
	else be_plain_font->GetFamilyAndStyle(&fam, &sty);
	for (int32 i = 0; i < fFontField->Menu()->CountItems(); i++) if (strcmp(fFontField->Menu()->ItemAt(i)->Label(), fam) == 0) fFontField->Menu()->ItemAt(i)->SetMarked(true);
	for (int32 i = 0; i < fSizeField->Menu()->CountItems(); i++) if (atoi(fSizeField->Menu()->ItemAt(i)->Label()) == (int)sz) fSizeField->Menu()->ItemAt(i)->SetMarked(true);
	fBoldBox->SetValue(BString(sty).IFindFirst("Bold") >= 0 ? B_CONTROL_ON : B_CONTROL_OFF);
	fItalicBox->SetValue(BString(sty).IFindFirst("Italic") >= 0 ? B_CONTROL_ON : B_CONTROL_OFF);
	fUnderlineBox->SetValue(cs.fUnderline ? B_CONTROL_ON : B_CONTROL_OFF);
	fTopBox->SetValue(cs.fTBorderColor ? B_CONTROL_ON : B_CONTROL_OFF); fBottomBox->SetValue(cs.fBBorderColor ? B_CONTROL_ON : B_CONTROL_OFF);
	fLeftBox->SetValue(cs.fLBorderColor ? B_CONTROL_ON : B_CONTROL_OFF); fRightBox->SetValue(cs.fRBorderColor ? B_CONTROL_ON : B_CONTROL_OFF);
	int th = std::max({1, (int)cs.fTBorderColor, (int)cs.fBBorderColor, (int)cs.fLBorderColor, (int)cs.fRBorderColor});
	if (BMenuItem* it = fThickField->Menu()->ItemAt(std::min(2, th - 1))) it->SetMarked(true);
	fLockedBox->SetValue(cs.fLocked ? B_CONTROL_ON : B_CONTROL_OFF);
	fTextColor = cs.fHighColor; fBgColor = cs.fLowColor; fBorderColor = cs.fBorderColor; UpdatePreview();
}

void FormatCellsWindow::UpdatePreview() {
	int idx = fCatField->Menu()->IndexOf(fCatField->Menu()->FindMarked()), digs = std::max(0, std::min(10, atoi(fDecimalsField->Text())));
	BNumberFormat nf; nf.SetPrecision(digs); BString out;
	if (idx == 2) nf.FormatMonetary(out, fSampleVal); else if (idx == 3) nf.FormatPercent(out, fSampleVal);
	else { char b[64]; snprintf(b, 64, "%.*f", digs, fSampleVal); out = b; }
	fPreviewLabel->SetText(out.String());
	if (CellBorderBoxView* bb = dynamic_cast<CellBorderBoxView*>(FindView("brdBox"))) {
		int th = fThickField->Menu()->IndexOf(fThickField->Menu()->FindMarked()) + 1;
		bb->SetState(fTopBox->Value() == B_CONTROL_ON, fBottomBox->Value() == B_CONTROL_ON,
			fLeftBox->Value() == B_CONTROL_ON, fRightBox->Value() == B_CONTROL_ON, th, fBorderColor);
	}
	if (ColorTileView* bt = dynamic_cast<ColorTileView*>(FindView("brdTile"))) bt->SetColor(fBorderColor);
	if (ColorTileView* gt = dynamic_cast<ColorTileView*>(FindView("bgTile"))) gt->SetColor(fBgColor);
	if (ColorTileView* tt = dynamic_cast<ColorTileView*>(FindView("txtTile"))) tt->SetColor(fTextColor);
}
bool FormatCellsWindow::QuitRequested() { Hide(); return false; }

void FormatCellsWindow::MessageReceived(BMessage* m) {
	switch (m->what) {
		case kMsgFcPreview: UpdatePreview(); break;
		case 'fcbr': {
			int32 ed = -1; m->FindInt32("edge", &ed);
			BCheckBox* cb = (ed == 0) ? fTopBox : (ed == 1 ? fBottomBox : (ed == 2 ? fLeftBox : fRightBox));
			if (cb) cb->SetValue(cb->Value() == B_CONTROL_ON ? B_CONTROL_OFF : B_CONTROL_ON);
			UpdatePreview(); break;
		}
		case kMsgFcAllBorders: fTopBox->SetValue(B_CONTROL_ON); fBottomBox->SetValue(B_CONTROL_ON); fLeftBox->SetValue(B_CONTROL_ON); fRightBox->SetValue(B_CONTROL_ON); break;
		case kMsgFcNoBorders: fTopBox->SetValue(B_CONTROL_OFF); fBottomBox->SetValue(B_CONTROL_OFF); fLeftBox->SetValue(B_CONTROL_OFF); fRightBox->SetValue(B_CONTROL_OFF); break;
		case kMsgFcPickTextCol: case kMsgFcPickBgCol: case kMsgFcPickBrdCol: {
			ColorWindow* cw = new ColorWindow(BMessenger(this));
			ColorTarget ct = (m->what == kMsgFcPickBgCol) ? eBackgroundColor : (m->what == kMsgFcPickBrdCol ? eBorderColor : eTextColor);
			cw->SetMode(ct, ct == eBackgroundColor ? fBgColor : (ct == eBorderColor ? fBorderColor : fTextColor)); cw->Show(); break;
		}
		case kMsgColorRequest: {
			const void* d = NULL; ssize_t sz = 0; int32 t = 0; m->FindInt32("target", &t);
			if (m->FindData("color", B_RGB_COLOR_TYPE, &d, &sz) == B_OK && d) {
				if (t == eBackgroundColor) fBgColor = *(const rgb_color*)d; else if (t == eBorderColor) fBorderColor = *(const rgb_color*)d; else fTextColor = *(const rgb_color*)d;
				UpdatePreview();
			}
			break;
		}
		case kMsgFcApply: {
			int idx = fCatField->Menu()->IndexOf(fCatField->Menu()->FindMarked()), kind = (idx == 1) ? eFixed : (idx == 2 ? eCurrency : (idx == 3 ? ePercent : (idx == 4 ? eScientific : eGeneral)));
			int digs = std::max(0, std::min(10, atoi(fDecimalsField->Text()))); bool com = fThousandsBox->Value() == B_CONTROL_ON;
			BMessage req(kMsgFormatCellsApply); req.AddInt32("format", CFormatter(kind, digs, com).FormatID());
			req.AddInt32("halign", fHAlignField->Menu()->IndexOf(fHAlignField->Menu()->FindMarked())); req.AddInt32("valign", fVAlignField->Menu()->IndexOf(fVAlignField->Menu()->FindMarked()));
			req.AddBool("wrap", fWrapBox->Value() == B_CONTROL_ON); req.AddString("family", fFontField->Menu()->FindMarked()->Label());
			req.AddFloat("size", (float)atoi(fSizeField->Menu()->FindMarked()->Label())); req.AddBool("bold", fBoldBox->Value() == B_CONTROL_ON);
			req.AddBool("italic", fItalicBox->Value() == B_CONTROL_ON); req.AddBool("underline", fUnderlineBox->Value() == B_CONTROL_ON);
			int th = fThickField->Menu()->IndexOf(fThickField->Menu()->FindMarked()) + 1;
			req.AddInt32("tbrd", fTopBox->Value() == B_CONTROL_ON ? th : 0); req.AddInt32("bbrd", fBottomBox->Value() == B_CONTROL_ON ? th : 0);
			req.AddInt32("lbrd", fLeftBox->Value() == B_CONTROL_ON ? th : 0); req.AddInt32("rbrd", fRightBox->Value() == B_CONTROL_ON ? th : 0);
			req.AddBool("locked", fLockedBox->Value() == B_CONTROL_ON);
			req.AddData("tcol", B_RGB_COLOR_TYPE, &fTextColor, sizeof(rgb_color)); req.AddData("bcol", B_RGB_COLOR_TYPE, &fBgColor, sizeof(rgb_color)); req.AddData("rcol", B_RGB_COLOR_TYPE, &fBorderColor, sizeof(rgb_color));
			fTarget.SendMessage(&req); Hide(); break;
		}
		default: BWindow::MessageReceived(m);
	}
}

void FormatCellsWindow::SelectTab(int tab) { if (BTabView* tv = dynamic_cast<BTabView*>(FindView("fcTabs"))) { if (tab >= 0 && tab < tv->CountTabs()) tv->Select(tab); } }
