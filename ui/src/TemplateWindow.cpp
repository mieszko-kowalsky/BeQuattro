#include "TemplateWindow.h"
#include "IconCatalog.h"
#include <Bitmap.h>
#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <ListItem.h>
#include <ListView.h>
#include <ScrollView.h>
#include <SeparatorView.h>
#include <StringView.h>
#include <TextView.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "TemplateWindow"

static const uint32 kMsgTplSel = 'tpsl';
static const uint32 kMsgTplOk  = 'tpok';

class TplIconItem : public BStringItem {
public:
	TplIconItem(const char* text, const IconData& ic) : BStringItem(text), fBmp(IconCatalog::Render(ic, 16)) {}
	virtual ~TplIconItem() { delete fBmp; }
	virtual void Update(BView* owner, const BFont* font) {
		BStringItem::Update(owner, font);
		if (Height() < 24.0f) SetHeight(24.0f);
	}
	virtual void DrawItem(BView* owner, BRect frame, bool complete) {
		if (IsSelected() || complete) {
			owner->SetHighColor(IsSelected() ? ui_color(B_LIST_SELECTED_BACKGROUND_COLOR) : ui_color(B_LIST_BACKGROUND_COLOR));
			owner->FillRect(frame);
		}
		if (fBmp) {
			owner->SetDrawingMode(B_OP_ALPHA);
			owner->DrawBitmap(fBmp, BPoint(frame.left + 6.0f, frame.top + (frame.Height() - 16.0f) * 0.5f));
			owner->SetDrawingMode(B_OP_COPY);
		}
		owner->SetHighColor(IsSelected() ? ui_color(B_LIST_SELECTED_ITEM_TEXT_COLOR) : ui_color(B_LIST_ITEM_TEXT_COLOR));
		font_height fh; owner->GetFontHeight(&fh);
		owner->DrawString(Text(), BPoint(frame.left + 28.0f, frame.top + (frame.Height() + fh.ascent - fh.descent) * 0.5f));
	}
private:
	BBitmap* fBmp;
};

class TplHeaderIconView : public BView {
public:
	TplHeaderIconView() : BView("tplHdrIc", B_WILL_DRAW), fBmp(IconCatalog::Render(kIconTable, 32)) {
		SetViewColor(ui_color(B_PANEL_BACKGROUND_COLOR));
		SetExplicitMinSize(BSize(36, 36)); SetExplicitMaxSize(BSize(36, 36));
	}
	virtual ~TplHeaderIconView() { delete fBmp; }
	virtual void Draw(BRect) {
		if (fBmp) { SetDrawingMode(B_OP_ALPHA); DrawBitmap(fBmp, BPoint(2, 2)); SetDrawingMode(B_OP_COPY); }
	}
private:
	BBitmap* fBmp;
};

struct TplInfo { const char* title; const char* cat; const char* desc; const IconData* icon; };
static const TplInfo kTemplates[] = {
	{ B_TRANSLATE_MARK("Monthly Household Budget"), B_TRANSLATE_MARK("Personal Finance"),
	  B_TRANSLATE_MARK("Ready-to-use monthly income and expense planner with SUM, variance, completion %, and built-in comparison chart."), &kIconCurrency },
	{ B_TRANSLATE_MARK("VAT Sales Invoice"), B_TRANSLATE_MARK("Accounting & Business"),
	  B_TRANSLATE_MARK("Professional VAT sales invoice with Seller/Buyer blocks, automatic Net, VAT, and Gross line formulas, and currency formatting."), &kIconExportPdf },
	{ B_TRANSLATE_MARK("Project Schedule"), B_TRANSLATE_MARK("Project Management"),
	  B_TRANSLATE_MARK("Project task timeline with start/end dates, NETWORKDAYS workday counts, automatic IF status labels, and AVERAGE progress."), &kIconDate },
	{ B_TRANSLATE_MARK("Loan Payment Calculator"), B_TRANSLATE_MARK("Finance & Banking"),
	  B_TRANSLATE_MARK("Loan payment simulator using PMT, PPMT (principal), and IPMT (interest) with a 12-month amortization schedule."), &kIconAutoSum },
	{ B_TRANSLATE_MARK("Quarterly Sales Analysis"), B_TRANSLATE_MARK("Reports & Charts"),
	  B_TRANSLATE_MARK("Quarterly product revenue table (Q1-Q4) with annual SUM totals, percentage revenue share, and an embedded column chart."), &kIconChart }
};

TemplateWindow::TemplateWindow(BMessenger target)
	: BWindow(BRect(180, 140, 820, 540), B_TRANSLATE("New from Template"),
		B_TITLED_WINDOW, B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS),
	fTarget(target)
{
	fList = new BListView("tplList", B_SINGLE_SELECTION_LIST);
	fList->SetSelectionMessage(new BMessage(kMsgTplSel));
	fList->SetInvocationMessage(new BMessage(kMsgTplOk));
	for (size_t i = 0; i < sizeof(kTemplates)/sizeof(kTemplates[0]); i++)
		fList->AddItem(new TplIconItem(B_TRANSLATE(kTemplates[i].title), *kTemplates[i].icon));

	BScrollView* sc = new BScrollView("tplSc", fList, 0, false, true);
	sc->SetExplicitMinSize(BSize(250, 230));

	fDescView = new BTextView("tplDesc");
	fDescView->MakeEditable(false); fDescView->MakeSelectable(false); fDescView->SetWordWrap(true);
	fDescView->SetViewColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	rgb_color tc = ui_color(B_PANEL_TEXT_COLOR);
	fDescView->SetFontAndColor(be_plain_font, B_FONT_ALL, &tc);
	fDescView->SetExplicitMinSize(BSize(330, 230));
	fDescView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	BStringView* hdrTitle = new BStringView("tplHdr", B_TRANSLATE("Choose a Spreadsheet Template"));
	hdrTitle->SetFont(be_bold_font);
	BStringView* hdrSub = new BStringView("tplSub", B_TRANSLATE("Start quickly with pre-built formulas, formatting, and charts."));

	BButton* cancelBtn = new BButton("cnl", B_TRANSLATE("Cancel"), new BMessage(B_QUIT_REQUESTED));
	BButton* okBtn = new BButton("ok", B_TRANSLATE("Create Sheet"), new BMessage(kMsgTplOk));
	okBtn->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 10).SetInsets(12)
		.AddGroup(B_HORIZONTAL, 10)
			.Add(new TplHeaderIconView())
			.AddGroup(B_VERTICAL, 2).Add(hdrTitle).Add(hdrSub).End()
			.AddGlue()
		.End()
		.Add(new BSeparatorView(B_HORIZONTAL))
		.AddGroup(B_HORIZONTAL, 12).Add(sc, 1.0f).Add(fDescView, 1.4f).End()
		.Add(new BSeparatorView(B_HORIZONTAL))
		.AddGroup(B_HORIZONTAL, 8).AddGlue().Add(cancelBtn).Add(okBtn).End();

	fList->Select(0);
	UpdatePreview();
	fList->MakeFocus(true);
}

void TemplateWindow::UpdatePreview() {
	int32 idx = fList->CurrentSelection();
	if (idx < 0 || idx >= (int32)(sizeof(kTemplates)/sizeof(kTemplates[0]))) return;
	BString txt("["); txt << B_TRANSLATE(kTemplates[idx].cat) << "]\n\n" << B_TRANSLATE(kTemplates[idx].desc);
	fDescView->SetText(txt.String());
}

void TemplateWindow::MessageReceived(BMessage* m) {
	switch (m->what) {
		case kMsgTplSel: UpdatePreview(); break;
		case kMsgTplOk: {
			int32 idx = fList->CurrentSelection();
			if (idx >= 0) { BMessage req(kMsgCreateFromTemplate); req.AddInt32("index", idx); fTarget.SendMessage(&req); }
			PostMessage(B_QUIT_REQUESTED);
			break;
		}
		default: BWindow::MessageReceived(m);
	}
}
