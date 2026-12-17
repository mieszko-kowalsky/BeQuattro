#include "AutoFilterWindow.h"
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <LayoutBuilder.h>
#include <ListItem.h>
#include <ListView.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <ScrollView.h>
#include <SeparatorView.h>
#include <TextControl.h>
#include <cstdlib>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "AutoFilterWindow"

static const uint32 kMsgAfSelectAll = 'afsl';
static const uint32 kMsgAfItemToggle = 'afit';
static const uint32 kMsgAfDoApply = 'afda';
static const uint32 kMsgAfCondOp = 'afco';
static const uint32 kMsgAfInput = 'afcv';

class FilterCheckItem : public BStringItem {
public:
	FilterCheckItem(const char* text, int origIdx, bool checked) : BStringItem(text), fOrigIdx(origIdx), fChecked(checked) {}
	int fOrigIdx; bool fChecked;
	virtual void DrawItem(BView* owner, BRect frame, bool complete) {
		if (IsSelected() || complete) { owner->SetHighColor(IsSelected() ? ui_color(B_LIST_SELECTED_BACKGROUND_COLOR) : ui_color(B_LIST_BACKGROUND_COLOR)); owner->FillRect(frame); }
		BRect box(frame.left + 6, frame.top + 3, frame.left + 18, frame.top + 15);
		owner->SetHighColor(120, 125, 135); owner->StrokeRect(box);
		if (fChecked) { owner->SetHighColor(30, 110, 220); owner->FillRect(box.InsetByCopy(2, 2)); }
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
		if (idx >= 0) if (FilterCheckItem* it = dynamic_cast<FilterCheckItem*>(ItemAt(idx))) {
			it->fChecked = !it->fChecked; InvalidateItem(idx);
			BMessage m(kMsgAfItemToggle); m.AddInt32("origIdx", it->fOrigIdx); m.AddBool("checked", it->fChecked);
			Window()->PostMessage(&m);
		}
	}
};

static bool ParseFilterNum(const BString& s, double& out) {
	BString n(s); n.Trim(); n.ReplaceAll(" ", ""); n.ReplaceAll("\xC2\xA0", ""); n.ReplaceAll(",", ".");
	if (n.Length() == 0) return false;
	char* ep = NULL; out = strtod(n.String(), &ep);
	return ep && ep != n.String() && *ep == '\0';
}

AutoFilterWindow::AutoFilterWindow(BMessenger target, int col, const std::vector<BString>& values,
	const std::vector<bool>& visibleFlags, const std::vector<int>& counts, int savedOp, const char* savedVal, int savedSortDir)
	: BWindow(BRect(200, 180, 470, 560), "", B_BORDERED_WINDOW_LOOK, B_FLOATING_APP_WINDOW_FEEL,
		B_NOT_RESIZABLE | B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS),
	fTarget(target), fCol(col), fAllValues(values), fCounts(counts), fChecked(visibleFlags), fCondOp(savedOp)
{
	BString ascLbl(savedSortDir == 1 ? "[✓] " : ""); ascLbl << B_TRANSLATE("Ordina A → Z");
	BString descLbl(savedSortDir == -1 ? "[✓] " : ""); descLbl << B_TRANSLATE("Ordina Z → A");
	BButton* sortAsc = new BButton("sa", ascLbl.String(), new BMessage('afsa'));
	BButton* sortDesc = new BButton("sd", descLbl.String(), new BMessage('afsd'));
	if (savedSortDir == 1) { sortAsc->SetBehavior(BButton::B_TOGGLE_BEHAVIOR); sortAsc->SetValue(B_CONTROL_ON); }
	if (savedSortDir == -1) { sortDesc->SetBehavior(BButton::B_TOGGLE_BEHAVIOR); sortDesc->SetValue(B_CONTROL_ON); }
	BButton* clrAll = new BButton("ca", B_TRANSLATE("Cancella filtri"), new BMessage('afcl'));
	sortAsc->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	sortDesc->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	clrAll->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	BPopUpMenu* opMenu = new BPopUpMenu("condOp");
	const char* ops[] = {
		B_TRANSLATE("(Filtro per condizione)"), B_TRANSLATE("Uguale a (=)"), B_TRANSLATE("Diverso da (≠)"),
		B_TRANSLATE("Maggiore di (>)"), B_TRANSLATE("Maggiore o uguale (≥)"),
		B_TRANSLATE("Minore di (<)"), B_TRANSLATE("Minore o uguale (≤)"),
		B_TRANSLATE("Contiene"), B_TRANSLATE("Non contiene"), B_TRANSLATE("Inizia con")
	};
	for (int i = 0; i < 10; i++) {
		BMessage* om = new BMessage(kMsgAfCondOp); om->AddInt32("op", i);
		BMenuItem* oi = new BMenuItem(ops[i], om);
		if (i == savedOp) oi->SetMarked(true);
		opMenu->AddItem(oi);
	}
	fCondOpField = new BMenuField("condOpField", NULL, opMenu);

	fFilterInput = new BTextControl("fltIn", NULL, savedVal ? savedVal : "", new BMessage(kMsgAfInput));
	fFilterInput->SetModificationMessage(new BMessage(kMsgAfInput));

	fSelectAllBox = new BCheckBox("selAll", B_TRANSLATE("(Seleziona tutto)"), new BMessage(kMsgAfSelectAll));
	bool allOn = true; for (size_t i = 0; i < fChecked.size(); i++) if (!fChecked[i]) allOn = false;
	fSelectAllBox->SetValue(allOn ? B_CONTROL_ON : B_CONTROL_OFF);

	fListView = new ClickToggleListView();
	BScrollView* sc = new BScrollView("afSc", fListView, 0, false, true);
	sc->SetExplicitMinSize(BSize(248, 175)); sc->SetExplicitMaxSize(BSize(248, 175));

	BButton* cancelBtn = new BButton("cnl", B_TRANSLATE("Annulla"), new BMessage(B_QUIT_REQUESTED));
	BButton* okBtn = new BButton("ok", B_TRANSLATE("Applica"), new BMessage(kMsgAfDoApply));
	okBtn->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 5).SetInsets(8)
		.Add(sortAsc).Add(sortDesc).Add(clrAll)
		.Add(new BSeparatorView(B_HORIZONTAL))
		.Add(fCondOpField)
		.Add(fFilterInput)
		.Add(fSelectAllBox)
		.Add(sc)
		.AddGroup(B_HORIZONTAL, 6).AddGlue().Add(cancelBtn).Add(okBtn).End();

	RebuildList();
	fFilterInput->MakeFocus(true);
}

void AutoFilterWindow::ApplyConditionFilter() {
	if (fCondOp == 0) { RebuildList(); return; }
	BString target(fFilterInput->Text());
	double tNum = 0.0; bool hasTNum = ParseFilterNum(target, tNum);
	for (size_t i = 0; i < fAllValues.size(); i++) {
		const BString& v = fAllValues[i];
		double vNum = 0.0; bool hasVNum = ParseFilterNum(v, vNum);
		bool ok = true;
		switch (fCondOp) {
			case 1: ok = (hasTNum && hasVNum) ? (vNum == tNum) : (v.ICompare(target) == 0); break;
			case 2: ok = (hasTNum && hasVNum) ? (vNum != tNum) : (v.ICompare(target) != 0); break;
			case 3: ok = (hasTNum && hasVNum) ? (vNum > tNum) : (v.ICompare(target) > 0); break;
			case 4: ok = (hasTNum && hasVNum) ? (vNum >= tNum) : (v.ICompare(target) >= 0); break;
			case 5: ok = (hasTNum && hasVNum) ? (vNum < tNum) : (v.ICompare(target) < 0); break;
			case 6: ok = (hasTNum && hasVNum) ? (vNum <= tNum) : (v.ICompare(target) <= 0); break;
			case 7: ok = (target.Length() == 0) || (v.IFindFirst(target) >= 0); break;
			case 8: ok = (target.Length() == 0) || (v.IFindFirst(target) < 0); break;
			case 9: ok = (target.Length() == 0) || (v.IFindFirst(target) == 0); break;
		}
		fChecked[i] = ok;
	}
	bool allOn = true; for (size_t i = 0; i < fChecked.size(); i++) if (!fChecked[i]) allOn = false;
	fSelectAllBox->SetValue(allOn ? B_CONTROL_ON : B_CONTROL_OFF);
	RebuildList();
}

void AutoFilterWindow::RebuildList() {
	fListView->MakeEmpty();
	BString q = (fCondOp == 0) ? BString(fFilterInput->Text()) : BString();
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
		case kMsgAfCondOp: {
			m->FindInt32("op", &fCondOp);
			if (fCondOp == 0) { for (size_t i = 0; i < fChecked.size(); i++) fChecked[i] = true; fSelectAllBox->SetValue(B_CONTROL_ON); RebuildList(); }
			else ApplyConditionFilter();
			fFilterInput->MakeFocus(true);
			break;
		}
		case kMsgAfInput: ApplyConditionFilter(); break;
		case kMsgAfItemToggle: {
			int32 oi = -1; bool ch = true;
			if (m->FindInt32("origIdx", &oi) == B_OK && oi >= 0 && oi < (int)fChecked.size()) { m->FindBool("checked", &ch); fChecked[oi] = ch; }
			break;
		}
		case kMsgAfSelectAll: {
			bool on = fSelectAllBox->Value() == B_CONTROL_ON; BString q = (fCondOp == 0) ? BString(fFilterInput->Text()) : BString();
			for (size_t i = 0; i < fAllValues.size(); i++) if (q.Length() == 0 || fAllValues[i].IFindFirst(q) >= 0) fChecked[i] = on;
			RebuildList(); break;
		}
		case 'afsa': case 'afsd': { Hide(); BMessage req(kMsgAutoFilterSort); req.AddInt32("col", fCol); req.AddBool("asc", m->what == 'afsa'); fTarget.SendMessage(&req); Quit(); break; }
		case 'afcl': { Hide(); fTarget.SendMessage(kMsgAutoFilterClearAll); Quit(); break; }
		case kMsgAfDoApply: {
			Hide(); BMessage req(kMsgAutoFilterApply); req.AddInt32("col", fCol);
			req.AddInt32("condOp", fCondOp); req.AddString("condVal", fFilterInput->Text());
			for (size_t i = 0; i < fAllValues.size(); i++) if (!fChecked[i]) req.AddString("hiddenVal", fAllValues[i]);
			fTarget.SendMessage(&req); Quit(); break;
		}
		default: BWindow::MessageReceived(m);
	}
}
