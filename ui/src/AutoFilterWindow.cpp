#include "AutoFilterWindow.h"
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <LayoutBuilder.h>
#include <ListItem.h>
#include <ListView.h>
#include <ScrollView.h>
#include <SeparatorView.h>
#include <TextControl.h>
#include <algorithm>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "AutoFilterWindow"

static const uint32 kMsgAfSearchChanged = 'afsc';
static const uint32 kMsgAfSelectAll = 'afsl';
static const uint32 kMsgAfItemToggle = 'afit';
static const uint32 kMsgAfDoApply = 'afda';

class FilterCheckItem : public BStringItem {
public:
	FilterCheckItem(const char* text, int origIdx, bool checked)
		: BStringItem(text), fOrigIdx(origIdx), fChecked(checked) {}
	int fOrigIdx;
	bool fChecked;
	virtual void DrawItem(BView* owner, BRect frame, bool complete) {
		if (IsSelected() || complete) {
			owner->SetHighColor(IsSelected() ? ui_color(B_LIST_SELECTED_BACKGROUND_COLOR) : ui_color(B_LIST_BACKGROUND_COLOR));
			owner->FillRect(frame);
		}
		BRect box(frame.left + 6, frame.top + 3, frame.left + 18, frame.top + 15);
		owner->SetHighColor(120, 125, 135); owner->StrokeRect(box);
		if (fChecked) {
			owner->SetHighColor(30, 110, 220); owner->FillRect(box.InsetByCopy(2, 2));
		}
		owner->SetHighColor(IsSelected() ? ui_color(B_LIST_SELECTED_ITEM_TEXT_COLOR) : ui_color(B_LIST_ITEM_TEXT_COLOR));
		font_height fh; owner->GetFontHeight(&fh);
		const char* lbl = (Text() && Text()[0]) ? Text() : B_TRANSLATE("(Puste)");
		owner->DrawString(lbl, BPoint(frame.left + 24, frame.top + (frame.Height() + fh.ascent - fh.descent) * 0.5f));
	}
};

class ClickToggleListView : public BListView {
public:
	ClickToggleListView() : BListView("afList", B_SINGLE_SELECTION_LIST) {}
	virtual void MouseDown(BPoint where) {
		BListView::MouseDown(where);
		int32 idx = IndexOf(where);
		if (idx >= 0) {
			if (FilterCheckItem* it = dynamic_cast<FilterCheckItem*>(ItemAt(idx))) {
				it->fChecked = !it->fChecked;
				InvalidateItem(idx);
				BMessage m(kMsgAfItemToggle);
				m.AddInt32("origIdx", it->fOrigIdx);
				m.AddBool("checked", it->fChecked);
				Window()->PostMessage(&m);
			}
		}
	}
};

AutoFilterWindow::AutoFilterWindow(BMessenger target, int col, const std::vector<BString>& values,
	const std::vector<bool>& visibleFlags, const std::vector<int>& counts)
	: BWindow(BRect(200, 200, 470, 560), "", B_BORDERED_WINDOW_LOOK, B_FLOATING_APP_WINDOW_FEEL,
		B_NOT_RESIZABLE | B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS),
	fTarget(target), fCol(col), fAllValues(values), fCounts(counts), fChecked(visibleFlags)
{
	BButton* sortAsc = new BButton("sa", B_TRANSLATE("Ordina A → Z"), new BMessage('afsa'));
	BButton* sortDesc = new BButton("sd", B_TRANSLATE("Ordina Z → A"), new BMessage('afsd'));
	BButton* clrAll = new BButton("ca", B_TRANSLATE("Cancella filtri"), new BMessage('afcl'));
	sortAsc->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	sortDesc->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	clrAll->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	fSearchField = new BTextControl("srch", NULL, "", new BMessage(kMsgAfSearchChanged));
	fSearchField->SetModificationMessage(new BMessage(kMsgAfSearchChanged));
	if (fSearchField->TextView()) fSearchField->TextView()->SetText("");

	fSelectAllBox = new BCheckBox("selAll", B_TRANSLATE("(Seleziona tutto)"), new BMessage(kMsgAfSelectAll));
	bool allOn = true;
	for (size_t i = 0; i < fChecked.size(); i++) if (!fChecked[i]) allOn = false;
	fSelectAllBox->SetValue(allOn ? B_CONTROL_ON : B_CONTROL_OFF);

	fListView = new ClickToggleListView();
	BScrollView* sc = new BScrollView("afSc", fListView, 0, false, true);
	sc->SetExplicitMinSize(BSize(245, 175)); sc->SetExplicitMaxSize(BSize(245, 175));

	BButton* cancelBtn = new BButton("cnl", B_TRANSLATE("Annulla"), new BMessage(B_QUIT_REQUESTED));
	BButton* okBtn = new BButton("ok", B_TRANSLATE("Applica"), new BMessage(kMsgAfDoApply));
	okBtn->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 5).SetInsets(8)
		.Add(sortAsc).Add(sortDesc).Add(clrAll)
		.Add(new BSeparatorView(B_HORIZONTAL))
		.Add(fSearchField)
		.Add(fSelectAllBox)
		.Add(sc)
		.AddGroup(B_HORIZONTAL, 6).AddGlue().Add(cancelBtn).Add(okBtn).End();

	RebuildList();
	fSearchField->MakeFocus(true);
}

void AutoFilterWindow::RebuildList() {
	fListView->MakeEmpty();
	BString q(fSearchField->Text());
	for (size_t i = 0; i < fAllValues.size(); i++) {
		if (q.Length() > 0 && fAllValues[i].IFindFirst(q) < 0) continue;
		BString disp = (fAllValues[i].Length() > 0) ? fAllValues[i] : BString(B_TRANSLATE("(Puste)"));
		if (i < fCounts.size() && fCounts[i] > 1) disp << " (" << (int32)fCounts[i] << ")";
		fListView->AddItem(new FilterCheckItem(disp.String(), (int)i, fChecked[i]));
	}
}

bool AutoFilterWindow::QuitRequested() { Hide(); Quit(); return false; }

void AutoFilterWindow::MessageReceived(BMessage* m) {
	switch (m->what) {
		case kMsgAfSearchChanged: RebuildList(); break;
		case kMsgAfItemToggle: {
			int32 oi = -1; bool ch = true;
			if (m->FindInt32("origIdx", &oi) == B_OK && oi >= 0 && oi < (int)fChecked.size()) {
				m->FindBool("checked", &ch); fChecked[oi] = ch;
			}
			break;
		}
		case kMsgAfSelectAll: {
			bool on = fSelectAllBox->Value() == B_CONTROL_ON;
			BString q(fSearchField->Text());
			for (size_t i = 0; i < fAllValues.size(); i++) {
				if (q.Length() == 0 || fAllValues[i].IFindFirst(q) >= 0) fChecked[i] = on;
			}
			RebuildList();
			break;
		}
		case 'afsa': case 'afsd': {
			Hide();
			BMessage req(kMsgAutoFilterSort); req.AddInt32("col", fCol); req.AddBool("asc", m->what == 'afsa');
			fTarget.SendMessage(&req); Quit(); break;
		}
		case 'afcl': {
			Hide(); fTarget.SendMessage(kMsgAutoFilterClearAll); Quit(); break;
		}
		case kMsgAfDoApply: {
			Hide();
			BMessage req(kMsgAutoFilterApply); req.AddInt32("col", fCol);
			for (size_t i = 0; i < fAllValues.size(); i++) {
				if (!fChecked[i]) req.AddString("hiddenVal", fAllValues[i]);
			}
			fTarget.SendMessage(&req); Quit(); break;
		}
		default: BWindow::MessageReceived(m);
	}
}
