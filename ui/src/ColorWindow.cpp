#include "ColorWindow.h"

#include <Button.h>
#include <Catalog.h>
#include <ColorControl.h>
#include <LayoutBuilder.h>
#include <MessageFilter.h>
#include <StringView.h>
#include <cstdio>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ColorWindow"

static const uint32 kMsgApplyCustom = 'aply';
static const uint32 kMsgSwatchClicked = 'swcl';
static const uint32 kMsgResetDefault = 'swdf';
static const uint32 kMsgMoreColors = 'swmc';

// 10 kolumn x 8 wierszy (dokladnie jak w WordPerfect 9 / Quattro Pro 9)
static const rgb_color kWpPalette[8][10] = {
	// Wiersz 0: Czern -> Biel (10 stopni szarosci)
	{ {0,0,0,255},{36,36,36,255},{72,72,72,255},{108,108,108,255},{144,144,144,255},
	  {175,175,175,255},{204,204,204,255},{226,226,226,255},{242,242,242,255},{255,255,255,255} },
	// Wiersz 1: Najciemniejsze odcienie
	{ {102,0,0,255},{102,51,0,255},{102,85,0,255},{25,77,25,255},{15,65,65,255},
	  {10,48,92,255},{20,25,85,255},{42,15,85,255},{85,12,55,255},{68,45,30,255} },
	// Wiersz 2: Ciemne odcienie
	{ {153,0,0,255},{153,76,0,255},{153,128,0,255},{38,115,38,255},{22,102,102,255},
	  {15,76,145,255},{30,42,135,255},{65,22,135,255},{135,18,85,255},{102,68,45,255} },
	// Wiersz 3: Czyste barwy podstawowe
	{ {210,15,15,255},{225,110,10,255},{230,185,15,255},{55,165,55,255},{30,155,155,255},
	  {25,115,215,255},{50,70,200,255},{105,40,205,255},{195,25,120,255},{145,95,62,255} },
	// Wiersz 4: Jasne zywe barwy
	{ {255,40,40,255},{255,145,30,255},{255,220,45,255},{95,210,55,255},{45,205,205,255},
	  {55,150,255,255},{95,115,255,255},{145,85,255,255},{235,60,155,255},{185,130,90,255} },
	// Wiersz 5: Srednie pastele
	{ {235,145,145,255},{245,190,145,255},{248,230,150,255},{175,225,175,255},{160,215,215,255},
	  {165,200,245,255},{180,190,248,255},{200,175,248,255},{240,165,205,255},{215,185,165,255} },
	// Wiersz 6: Jasne pastele
	{ {245,195,195,255},{250,220,195,255},{252,242,195,255},{210,240,210,255},{200,235,235,255},
	  {205,225,250,255},{215,220,252,255},{225,210,252,255},{248,205,228,255},{235,218,205,255} },
	// Wiersz 7: Bardzo delikatne tła
	{ {252,230,230,255},{254,240,228,255},{254,250,228,255},{235,248,235,255},{230,245,245,255},
	  {232,242,253,255},{238,240,254,255},{242,235,254,255},{252,232,242,255},{246,238,232,255} }
};

class WpGridView : public BView {
public:
	WpGridView(BMessenger winTarget)
		: BView("wpGrid", B_WILL_DRAW), fWinTarget(winTarget), fHoverR(-1), fHoverC(-1)
	{
		SetViewColor(ui_color(B_PANEL_BACKGROUND_COLOR));
		SetExplicitMinSize(BSize(10 * 20 + 9 * 2 + 2, 8 * 18 + 7 * 2 + 2));
		SetExplicitMaxSize(BSize(10 * 20 + 9 * 2 + 2, 8 * 18 + 7 * 2 + 2));
	}
	virtual void Draw(BRect) {
		for (int r = 0; r < 8; r++) {
			for (int c = 0; c < 10; c++) {
				BRect cellR(1 + c * 22, 1 + r * 20, 1 + c * 22 + 19, 1 + r * 20 + 17);
				SetHighColor(kWpPalette[r][c]); FillRect(cellR);
				if (r == fHoverR && c == fHoverC) {
					SetHighColor(255, 255, 255); StrokeRect(cellR);
					SetHighColor(30, 110, 230); StrokeRect(cellR.InsetByCopy(-1, -1));
				} else {
					SetHighColor(115, 120, 128); StrokeRect(cellR);
				}
			}
		}
	}
	virtual void MouseMoved(BPoint w, uint32 tr, const BMessage*) {
		int c = (tr == B_EXITED_VIEW) ? -1 : (int)((w.x - 1) / 22);
		int r = (tr == B_EXITED_VIEW) ? -1 : (int)((w.y - 1) / 20);
		if (c < 0 || c >= 10 || r < 0 || r >= 8) { c = -1; r = -1; }
		if (c != fHoverC || r != fHoverR) { fHoverC = c; fHoverR = r; Invalidate(); }
	}
	virtual void MouseDown(BPoint w) {
		int c = (int)((w.x - 1) / 22), r = (int)((w.y - 1) / 20);
		if (c < 0 || c >= 10 || r < 0 || r >= 8) return;
		BMessage m(kMsgSwatchClicked);
		m.AddData("color", B_RGB_COLOR_TYPE, &kWpPalette[r][c], sizeof(rgb_color));
		fWinTarget.SendMessage(&m);
	}
private: BMessenger fWinTarget; int fHoverR, fHoverC;
};

class CustomColorDialog : public BWindow {
public:
	CustomColorDialog(BMessenger target, ColorTarget ct, int sIdx, int tRole, rgb_color init)
		: BWindow(BRect(220, 220, 520, 400), B_TRANSLATE("Więcej kolorów"),
			B_FLOATING_WINDOW_LOOK, B_FLOATING_APP_WINDOW_FEEL,
			B_NOT_ZOOMABLE | B_NOT_RESIZABLE | B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS),
		fTarget(target), fCt(ct), fSIdx(sIdx), fTRole(tRole)
	{
		fCtrl = new BColorControl(BPoint(0, 0), B_CELLS_32x8, 8, "cc");
		fCtrl->SetValue(init);
		BButton* ok = new BButton("ok", B_TRANSLATE("Applica"), new BMessage(kMsgApplyCustom));
		ok->MakeDefault(true);
		BLayoutBuilder::Group<>(this, B_VERTICAL, 8).SetInsets(10)
			.Add(fCtrl).AddGroup(B_HORIZONTAL).AddGlue().Add(ok).End();
	}
	virtual void MessageReceived(BMessage* m) {
		if (m->what == kMsgApplyCustom) {
			rgb_color c = fCtrl->ValueAsColor();
			BMessage req(kMsgColorRequest);
			req.AddData("color", B_RGB_COLOR_TYPE, &c, sizeof(rgb_color));
			req.AddInt32("target", (int32)fCt); req.AddInt32("seriesIndex", fSIdx); req.AddInt32("themeRole", fTRole);
			fTarget.SendMessage(&req); Quit(); return;
		}
		BWindow::MessageReceived(m);
	}
private: BColorControl* fCtrl; BMessenger fTarget; ColorTarget fCt; int fSIdx, fTRole;
};

ColorWindow::ColorWindow(BMessenger target)
	: BWindow(BRect(180, 180, 410, 420), "",
		B_BORDERED_WINDOW_LOOK, B_FLOATING_APP_WINDOW_FEEL,
		B_NOT_RESIZABLE | B_AVOID_FOCUS | B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS),
	fTarget(target), fColorTarget(eTextColor), fSeriesIndex(-1), fThemeRole(-1)
{
	BButton* defBtn = new BButton("defBtn", B_TRANSLATE("Domyślny kolor"), new BMessage(kMsgResetDefault));
	defBtn->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	WpGridView* grid = new WpGridView(BMessenger(this));
	BButton* moreBtn = new BButton("moreBtn", B_TRANSLATE("Więcej kolorów…"), new BMessage(kMsgMoreColors));
	moreBtn->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	BLayoutBuilder::Group<>(this, B_VERTICAL, 6).SetInsets(6)
		.Add(defBtn)
		.Add(grid)
		.Add(moreBtn);
}

void ColorWindow::SetMode(ColorTarget target, rgb_color initial)
{
	fColorTarget = target;
	if (BButton* b = dynamic_cast<BButton*>(FindView("defBtn"))) {
		if (target == eBackgroundColor) b->SetLabel(B_TRANSLATE("Brak wypełnienia"));
		else if (target == eBorderColor) b->SetLabel(B_TRANSLATE("Domyślny kolor obramowania"));
		else b->SetLabel(B_TRANSLATE("Domyślny kolor tekstu"));
	}
	// Ustaw pozycje bezposrednio pod mysza / kliknietym przyciskiem
	BPoint where; uint32 btns;
	if (ChildAt(0)) {
		ChildAt(0)->GetMouse(&where, &btns, false);
		BPoint scr = ChildAt(0)->ConvertToScreen(where);
		MoveTo(scr.x - 20, scr.y + 12);
	}
	(void)initial;
}

void ColorWindow::MessageReceived(BMessage* message)
{
	if (message->what == kMsgSwatchClicked) {
		const void* d = NULL; ssize_t sz = 0;
		if (message->FindData("color", B_RGB_COLOR_TYPE, &d, &sz) == B_OK && d) {
			BMessage req(kMsgColorRequest);
			req.AddData("color", B_RGB_COLOR_TYPE, d, sizeof(rgb_color));
			req.AddInt32("target", (int32)fColorTarget);
			req.AddInt32("seriesIndex", fSeriesIndex);
			req.AddInt32("themeRole", fThemeRole);
			fTarget.SendMessage(&req);
			Hide();
		}
		return;
	}
	if (message->what == kMsgResetDefault) {
		rgb_color def = (fColorTarget == eBackgroundColor) ? rgb_color{255,255,255,255} : rgb_color{0,0,0,255};
		BMessage req(kMsgColorRequest);
		req.AddData("color", B_RGB_COLOR_TYPE, &def, sizeof(rgb_color));
		req.AddInt32("target", (int32)fColorTarget);
		req.AddInt32("seriesIndex", fSeriesIndex);
		req.AddInt32("themeRole", fThemeRole);
		fTarget.SendMessage(&req);
		Hide();
		return;
	}
	if (message->what == kMsgMoreColors) {
		Hide();
		(new CustomColorDialog(fTarget, fColorTarget, fSeriesIndex, fThemeRole, rgb_color{0,0,0,255}))->Show();
		return;
	}
	BWindow::MessageReceived(message);
}

bool ColorWindow::QuitRequested() { Hide(); return false; }
