#include "TemplateWindow.h"
#include "IconCatalog.h"
#include <Bitmap.h>
#include <Button.h>
#include <Catalog.h>
#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FilePanel.h>
#include <FindDirectory.h>
#include <LayoutBuilder.h>
#include <ListItem.h>
#include <ListView.h>
#include <ScrollView.h>
#include <SeparatorView.h>
#include <StringView.h>
#include <TabView.h>
#include <TextView.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "TemplateWindow"

static const uint32 kMsgTplSel     = 'tpsl';
static const uint32 kMsgTplOk      = 'tpok';
static const uint32 kMsgTplAdd     = 'tpad';
static const uint32 kMsgTplAddRef  = 'tpar';
static const uint32 kMsgTplSaveCur = 'tpsc';
static const uint32 kMsgTplDel     = 'tpdl';

class WrapLabelView : public BView {
public:
	WrapLabelView(const char* name) : BView(name, B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE) {
		SetViewColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	}
	void SetText(const char* t) { fText = t ? t : ""; Invalidate(); }
	virtual void Draw(BRect) {
		SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
		font_height fh; GetFontHeight(&fh);
		float lh = ceilf(fh.ascent + fh.descent + fh.leading) + 2.0f;
		float maxW = std::max(80.0f, Bounds().Width() - 4.0f);
		float y = fh.ascent + 2.0f;
		int32 pos = 0, len = fText.Length();
		while (pos <= len) {
			int32 nl = fText.FindFirst('\n', pos);
			BString para;
			if (nl < 0) { fText.CopyInto(para, pos, len - pos); pos = len + 1; }
			else { fText.CopyInto(para, pos, nl - pos); pos = nl + 1; }
			if (para.Length() == 0) { y += lh * 0.7f; continue; }
			while (para.Length() > 0) {
				int32 fit = para.Length();
				while (fit > 1 && StringWidth(para.String(), fit) > maxW) fit--;
				if (fit < para.Length()) {
					int32 sp = fit;
					while (sp > 1 && para.ByteAt(sp) != ' ' && para.ByteAt(sp) != '/') sp--;
					if (sp > 1) fit = sp + (para.ByteAt(sp) == '/' ? 1 : 0);
				}
				BString line; para.CopyInto(line, 0, fit); line.Trim();
				DrawString(line.String(), BPoint(0.0f, y));
				y += lh;
				para.Remove(0, fit); para.Trim();
			}
		}
	}
private: BString fText;
};

class TplIconItem : public BStringItem {
public:
	TplIconItem(const char* text, const IconData& ic) : BStringItem(text), fBmp(IconCatalog::Render(ic, 16)) {}
	virtual ~TplIconItem() { delete fBmp; }
	virtual void Update(BView* owner, const BFont* font) { BStringItem::Update(owner, font); if (Height() < 24.0f) SetHeight(24.0f); }
	virtual void DrawItem(BView* owner, BRect frame, bool complete) {
		if (IsSelected() || complete) { owner->SetHighColor(IsSelected() ? ui_color(B_LIST_SELECTED_BACKGROUND_COLOR) : ui_color(B_LIST_BACKGROUND_COLOR)); owner->FillRect(frame); }
		if (fBmp) { owner->SetDrawingMode(B_OP_ALPHA); owner->DrawBitmap(fBmp, BPoint(frame.left + 6.0f, frame.top + (frame.Height() - 16.0f) * 0.5f)); owner->SetDrawingMode(B_OP_COPY); }
		owner->SetHighColor(IsSelected() ? ui_color(B_LIST_SELECTED_ITEM_TEXT_COLOR) : ui_color(B_LIST_ITEM_TEXT_COLOR));
		font_height fh; owner->GetFontHeight(&fh);
		owner->DrawString(Text(), BPoint(frame.left + 28.0f, frame.top + (frame.Height() + fh.ascent - fh.descent) * 0.5f));
	}
private: BBitmap* fBmp;
};

class TplHeaderIconView : public BView {
public:
	TplHeaderIconView() : BView("tplHdrIc", B_WILL_DRAW), fBmp(IconCatalog::Render(kIconTable, 32)) {
		SetViewColor(ui_color(B_PANEL_BACKGROUND_COLOR)); SetExplicitMinSize(BSize(36, 36)); SetExplicitMaxSize(BSize(36, 36));
	}
	virtual ~TplHeaderIconView() { delete fBmp; }
	virtual void Draw(BRect) { if (fBmp) { SetDrawingMode(B_OP_ALPHA); DrawBitmap(fBmp, BPoint(2, 2)); SetDrawingMode(B_OP_COPY); } }
private: BBitmap* fBmp;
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

BPath TemplateWindow::UserTemplatesDir() const {
	BPath dir;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &dir) == B_OK) { dir.Append("BeQuattro/Templates"); create_directory(dir.Path(), 0755); }
	return dir;
}

class CustomTabView : public BTabView {
public:
	CustomTabView(const char* name, BMessenger target) : BTabView(name, B_WIDTH_FROM_LABEL), fTgt(target) {}
	virtual void Select(int32 tab) { BTabView::Select(tab); fTgt.SendMessage(kMsgTplSel); }
private: BMessenger fTgt;
};

TemplateWindow::TemplateWindow(BMessenger target)
	: BWindow(BRect(180, 140, 800, 520), B_TRANSLATE("New from Template"),
		B_TITLED_WINDOW, B_NOT_RESIZABLE | B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS),
	fTarget(target), fAddPanel(NULL)
{
	fBuiltInList = new BListView("tplList", B_SINGLE_SELECTION_LIST);
	fBuiltInList->SetSelectionMessage(new BMessage(kMsgTplSel));
	fBuiltInList->SetInvocationMessage(new BMessage(kMsgTplOk));
	for (size_t i = 0; i < sizeof(kTemplates)/sizeof(kTemplates[0]); i++)
		fBuiltInList->AddItem(new TplIconItem(B_TRANSLATE(kTemplates[i].title), *kTemplates[i].icon));
	BScrollView* scBuiltIn = new BScrollView("tplSc1", fBuiltInList, 0, false, true);
	scBuiltIn->SetExplicitMinSize(BSize(255, 200));

	fUserList = new BListView("usrTplList", B_SINGLE_SELECTION_LIST);
	fUserList->SetSelectionMessage(new BMessage(kMsgTplSel));
	fUserList->SetInvocationMessage(new BMessage(kMsgTplOk));
	BScrollView* scUser = new BScrollView("tplSc2", fUserList, 0, false, true);
	scUser->SetExplicitMinSize(BSize(255, 165));
	scUser->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	BButton* addBtn = new BButton("addTpl", B_TRANSLATE("Add File" B_UTF8_ELLIPSIS), new BMessage(kMsgTplAdd));
	BButton* saveCurBtn = new BButton("svCurTpl", B_TRANSLATE("Save Current"), new BMessage(kMsgTplSaveCur));
	fRemoveBtn = new BButton("delTpl", B_TRANSLATE("Remove"), new BMessage(kMsgTplDel));

	BGroupView* userTab = new BGroupView(B_VERTICAL, 6);
	userTab->SetName(B_TRANSLATE("My Templates"));
	BLayoutBuilder::Group<>(userTab, B_VERTICAL, 6).SetInsets(6)
		.Add(scUser, 1.0f)
		.AddGroup(B_HORIZONTAL, 6).Add(addBtn).Add(saveCurBtn).Add(fRemoveBtn).End();

	BGroupView* builtInTab = new BGroupView(B_VERTICAL, 0);
	builtInTab->SetName(B_TRANSLATE("Built-in"));
	BLayoutBuilder::Group<>(builtInTab, B_VERTICAL, 0).SetInsets(6).Add(scBuiltIn);

	fTabs = new CustomTabView("tplTabs", BMessenger(this));
	fTabs->AddTab(builtInTab);
	fTabs->AddTab(userTab);

	fDescView = new WrapLabelView("tplDesc");
	fDescView->SetExplicitMinSize(BSize(325, 245));
	fDescView->SetExplicitMaxSize(BSize(325, 245));

	BStringView* hdrTitle = new BStringView("tplHdr", B_TRANSLATE("Choose a Spreadsheet Template"));
	hdrTitle->SetFont(be_bold_font);
	BStringView* hdrSub = new BStringView("tplSub", B_TRANSLATE("Start quickly with pre-built formulas, formatting, and charts."));
	BButton* cancelBtn = new BButton("cnl", B_TRANSLATE("Cancel"), new BMessage(B_QUIT_REQUESTED));
	BButton* okBtn = new BButton("ok", B_TRANSLATE("Create Sheet"), new BMessage(kMsgTplOk));
	okBtn->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 10).SetInsets(12)
		.AddGroup(B_HORIZONTAL, 10).Add(new TplHeaderIconView()).AddGroup(B_VERTICAL, 2).Add(hdrTitle).Add(hdrSub).End().AddGlue().End()
		.Add(new BSeparatorView(B_HORIZONTAL))
		.AddGroup(B_HORIZONTAL, 12).Add(fTabs, 1.05f).Add(fDescView, 1.35f).End()
		.Add(new BSeparatorView(B_HORIZONTAL))
		.AddGroup(B_HORIZONTAL, 8).AddGlue().Add(cancelBtn).Add(okBtn).End();

	ReloadUserTemplates();
	fBuiltInList->Select(0);
	UpdatePreview();
	fBuiltInList->MakeFocus(true);
}

TemplateWindow::~TemplateWindow() { delete fAddPanel; }

void TemplateWindow::ReloadUserTemplates() {
	while (BListItem* it = fUserList->RemoveItem((int32)0)) delete it;
	fUserPaths.clear();
	BPath dirP = UserTemplatesDir();
	BDirectory dir(dirP.Path());
	BEntry ent;
	while (dir.GetNextEntry(&ent) == B_OK) {
		if (!ent.IsFile()) continue;
		BPath p; ent.GetPath(&p);
		fUserPaths.push_back(BString(p.Path()));
		fUserList->AddItem(new TplIconItem(p.Leaf(), kIconNew));
	}
	if (!fUserPaths.empty()) fUserList->Select(0);
	fRemoveBtn->SetEnabled(!fUserPaths.empty());
}

void TemplateWindow::UpdatePreview() {
	if (fTabs->Selection() == 0) {
		int32 idx = fBuiltInList->CurrentSelection();
		if (idx < 0 || idx >= (int32)(sizeof(kTemplates)/sizeof(kTemplates[0]))) return;
		BString txt("["); txt << B_TRANSLATE(kTemplates[idx].cat) << "]\n\n" << B_TRANSLATE(kTemplates[idx].desc);
		fDescView->SetText(txt.String());
	} else {
		int32 idx = fUserList->CurrentSelection();
		BString txt("["); txt << B_TRANSLATE("My Templates") << "]\n\n"
			<< B_TRANSLATE("Store your own reusable spreadsheet templates (.ods, .xlsx, .ascd, .csv). Use 'Add File' to import a template or 'Save Current' to save your open workbook.") << "\n";
		if (idx >= 0 && idx < (int32)fUserPaths.size()) {
			off_t sz = 0; BEntry(fUserPaths[idx].String()).GetSize(&sz);
			BPath fp(fUserPaths[idx].String());
			txt << fp.Leaf() << " (" << (int32)((sz + 1023) / 1024) << " KB)\n" << fUserPaths[idx];
		} else {
			txt << B_TRANSLATE("Folder:") << " " << UserTemplatesDir().Path();
		}
		fDescView->SetText(txt.String());
		fRemoveBtn->SetEnabled(idx >= 0 && idx < (int32)fUserPaths.size());
	}
}

void TemplateWindow::MessageReceived(BMessage* m) {
	switch (m->what) {
		case kMsgTplSel: UpdatePreview(); break;
		case kMsgTplAdd:
			if (!fAddPanel) fAddPanel = new BFilePanel(B_OPEN_PANEL, new BMessenger(this), NULL, B_FILE_NODE, false, new BMessage(kMsgTplAddRef));
			fAddPanel->Show();
			break;
		case kMsgTplAddRef: {
			entry_ref ref;
			if (m->FindRef("refs", &ref) == B_OK) {
				BFile src(&ref, B_READ_ONLY);
				BPath dstP = UserTemplatesDir(); dstP.Append(ref.name);
				BFile dst(dstP.Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
				char buf[8192]; ssize_t r;
				while ((r = src.Read(buf, sizeof(buf))) > 0) dst.Write(buf, r);
				ReloadUserTemplates(); UpdatePreview();
			}
			break;
		}
		case kMsgTplSaveCur: {
			BMessage req(kMsgSaveCurrentAsTemplate);
			req.AddString("dir", UserTemplatesDir().Path());
			req.AddMessenger("replyTo", BMessenger(this));
			fTarget.SendMessage(&req);
			break;
		}
		case 'tprf': ReloadUserTemplates(); UpdatePreview(); break;
		case kMsgTplDel: {
			int32 idx = fUserList->CurrentSelection();
			if (idx >= 0 && idx < (int32)fUserPaths.size()) {
				BEntry(fUserPaths[idx].String()).Remove();
				ReloadUserTemplates(); UpdatePreview();
			}
			break;
		}
		case kMsgTplOk: {
			if (fTabs->Selection() == 0) {
				int32 idx = fBuiltInList->CurrentSelection();
				if (idx >= 0) { BMessage req(kMsgCreateFromTemplate); req.AddInt32("index", idx); fTarget.SendMessage(&req); }
			} else {
				int32 idx = fUserList->CurrentSelection();
				if (idx >= 0 && idx < (int32)fUserPaths.size()) {
					BMessage req(kMsgCreateFromUserTemplate); req.AddString("path", fUserPaths[idx].String()); fTarget.SendMessage(&req);
				}
			}
			PostMessage(B_QUIT_REQUESTED);
			break;
		}
		default: BWindow::MessageReceived(m);
	}
}
