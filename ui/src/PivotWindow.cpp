#include "PivotWindow.h"
#include "Pivot.h"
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
#include <TextControl.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "PivotWindow"

static const uint32 kMsgCreateLocal = 'pvlc';
static const uint32 kMsgDetectLocal = 'pvdl';

static BPopUpMenu* NewAggMenu(const char* name)
{
	BPopUpMenu* menu = new BPopUpMenu(name);
	menu->AddItem(new BMenuItem(B_TRANSLATE("Somma"), NULL));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Conteggio"), NULL));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Media"), NULL));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Minimo"), NULL));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Massimo"), NULL));
	menu->ItemAt(0)->SetMarked(true);
	return menu;
}

static PivotAggFunc AggFuncFromMenuField(BMenuField* field)
{
	BMenuItem* marked = field->Menu()->FindMarked();
	if (!marked) return ePivotSum;
	switch (field->Menu()->IndexOf(marked)) {
		case 1: return ePivotCount;
		case 2: return ePivotAverage;
		case 3: return ePivotMin;
		case 4: return ePivotMax;
		default: return ePivotSum;
	}
}

PivotWindow::PivotWindow(BMessenger target)
	: BWindow(BRect(180, 140, 580, 460), B_TRANSLATE("Tabella pivot"),
		B_FLOATING_WINDOW_LOOK, B_NORMAL_WINDOW_FEEL,
		B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS),
	fTarget(target)
{
	fSourceField = new BTextControl("source", B_TRANSLATE("Intervallo dati:"), "A1:B10", new BMessage(kMsgDetectLocal));
	fSourceField->SetTarget(this);
	BButton* pickSrcBtn = new BButton("pickSrc", "...", new BMessage('pksr'));
	pickSrcBtn->SetExplicitMinSize(BSize(30, B_SIZE_UNSET)); pickSrcBtn->SetExplicitMaxSize(BSize(30, B_SIZE_UNSET));

	fNewSheetCheck = new BCheckBox("newSheet", B_TRANSLATE("Inserisci in un nuovo foglio"), new BMessage('pvns'));
	fNewSheetCheck->SetValue(B_CONTROL_ON);
	fDestField = new BTextControl("dest", B_TRANSLATE("Cella di destinazione:"), "A1", NULL);
	fDestField->SetEnabled(false);
	BButton* pickDstBtn = new BButton("pickDst", "...", new BMessage('pkds'));
	pickDstBtn->SetExplicitMinSize(BSize(30, B_SIZE_UNSET)); pickDstBtn->SetExplicitMaxSize(BSize(30, B_SIZE_UNSET));

	BPopUpMenu* columnFieldMenu = new BPopUpMenu("columnField");
	columnFieldMenu->AddItem(new BMenuItem(B_TRANSLATE("(nessuna)"), NULL));
	columnFieldMenu->ItemAt(0)->SetMarked(true);
	fColumnFieldMenu = new BMenuField("columnFieldField", B_TRANSLATE("Campo Colonne:"), columnFieldMenu);

	BPopUpMenu* valFieldMenu = new BPopUpMenu("valField");
	valFieldMenu->AddItem(new BMenuItem(B_TRANSLATE("(ultima colonna)"), NULL));
	valFieldMenu->ItemAt(0)->SetMarked(true);
	fValField = new BMenuField("valField", B_TRANSLATE("Misure:"), valFieldMenu);

	fAggField = new BMenuField("aggField", B_TRANSLATE("Aggregazione:"), NewAggMenu("agg"));
	BButton* addMeasureBtn = new BButton("addM", "+", new BMessage('pvam')); addMeasureBtn->SetTarget(this);
	addMeasureBtn->SetExplicitMinSize(BSize(30, B_SIZE_UNSET)); addMeasureBtn->SetExplicitMaxSize(BSize(30, B_SIZE_UNSET));
	BButton* remMeasureBtn = new BButton("remM", "-", new BMessage('pvrm')); remMeasureBtn->SetTarget(this);
	remMeasureBtn->SetExplicitMinSize(BSize(30, B_SIZE_UNSET)); remMeasureBtn->SetExplicitMaxSize(BSize(30, B_SIZE_UNSET));

	fMeasureList = new BListView("measureList");
	BScrollView* listScroll = new BScrollView("mListScroll", fMeasureList, 0, false, true);
	listScroll->SetExplicitMinSize(BSize(340, 98));
	listScroll->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, 98));

	fDetectButton = new BButton("detect", B_TRANSLATE("Rileva colonne"), new BMessage(kMsgDetectLocal));
	fDetectButton->SetTarget(this);
	BButton* createButton = new BButton("create", B_TRANSLATE("Crea"), new BMessage(kMsgCreateLocal));
	createButton->SetTarget(this); createButton->MakeDefault(true);

	BLayoutItem* srcItem = fSourceField->CreateTextViewLayoutItem();
	BLayoutItem* dstItem = fDestField->CreateTextViewLayoutItem();
	BLayoutItem* colItem = fColumnFieldMenu->CreateMenuBarLayoutItem();
	BLayoutItem* valItem = fValField->CreateMenuBarLayoutItem();
	BLayoutItem* aggItem = fAggField->CreateMenuBarLayoutItem();
	srcItem->SetExplicitMinSize(BSize(166, B_SIZE_UNSET)); srcItem->SetExplicitMaxSize(BSize(166, B_SIZE_UNSET));
	dstItem->SetExplicitMinSize(BSize(166, B_SIZE_UNSET)); dstItem->SetExplicitMaxSize(BSize(166, B_SIZE_UNSET));
	colItem->SetExplicitMinSize(BSize(200, B_SIZE_UNSET)); colItem->SetExplicitMaxSize(BSize(200, B_SIZE_UNSET));
	valItem->SetExplicitMinSize(BSize(200, B_SIZE_UNSET)); valItem->SetExplicitMaxSize(BSize(200, B_SIZE_UNSET));
	aggItem->SetExplicitMinSize(BSize(132, B_SIZE_UNSET)); aggItem->SetExplicitMaxSize(BSize(132, B_SIZE_UNSET));

	BLayoutBuilder::Group<>(this, B_VERTICAL, 8)
		.SetInsets(12)
		.AddGrid(6, 6)
			.Add(fSourceField->CreateLabelLayoutItem(), 0, 0)
			.AddGroup(B_HORIZONTAL, 4, 1, 0).Add(srcItem).Add(pickSrcBtn).End()
			.Add(fNewSheetCheck, 0, 1, 2, 1)
			.Add(fDestField->CreateLabelLayoutItem(), 0, 2)
			.AddGroup(B_HORIZONTAL, 4, 1, 2).Add(dstItem).Add(pickDstBtn).End()
			.Add(fColumnFieldMenu->CreateLabelLayoutItem(), 0, 3).Add(colItem, 1, 3)
			.Add(fValField->CreateLabelLayoutItem(), 0, 4).Add(valItem, 1, 4)
			.Add(fAggField->CreateLabelLayoutItem(), 0, 5)
			.AddGroup(B_HORIZONTAL, 4, 1, 5).Add(aggItem).Add(addMeasureBtn).Add(remMeasureBtn).End()
		.End()
		.Add(listScroll)
		.AddGroup(B_HORIZONTAL, 8).Add(fDetectButton).AddGlue().Add(createButton).End();
}

void PivotWindow::SetInitialRanges(const char* sourceRange, const char* destCell)
{
	if (sourceRange && sourceRange[0]) fSourceField->SetText(sourceRange);
	if (destCell && destCell[0]) fDestField->SetText(fNewSheetCheck->Value() ? "A1" : destCell);
	fAddedMeasures.clear(); RefreshMeasureList();
	RequestDetectColumns();
}
void PivotWindow::RequestDetectColumns() { BMessage r(kMsgPivotDetectColumns); r.AddString("source", fSourceField->Text()); fTarget.SendMessage(&r); }
void PivotWindow::ClearColumnPickers()
{
	BMenu* menu = fColumnFieldMenu->Menu();
	for (int32 i = menu->CountItems() - 1; i >= 1; i--) delete menu->RemoveItem(i);
	BMenu* vm = fValField->Menu();
	for (int32 i = vm->CountItems() - 1; i >= 1; i--) delete vm->RemoveItem(i);
}
void PivotWindow::RebuildColumnPickers(BMessage* colInfo)
{
	ClearColumnPickers();
	int32 col; BString label; int32 count = 0;
	for (int32 i = 0; colInfo->FindInt32("col", i, &col) == B_OK && colInfo->FindString("label", i, &label) == B_OK; i++) {
		BMessage* im1 = new BMessage(); im1->AddInt32("col", col);
		fColumnFieldMenu->Menu()->AddItem(new BMenuItem(label.String(), im1));
		BMessage* im2 = new BMessage(); im2->AddInt32("col", col);
		BMenuItem* vi = new BMenuItem(label.String(), im2);
		fValField->Menu()->AddItem(vi); vi->SetMarked(true); count++;
	}
	fColumnFieldMenu->Menu()->ItemAt(0)->SetMarked(true);
	if (count == 0) fValField->Menu()->ItemAt(0)->SetMarked(true);
}
void PivotWindow::RefreshMeasureList()
{
	while (BListItem* it = fMeasureList->RemoveItem((int32)0)) delete it;
	for (size_t i = 0; i < fAddedMeasures.size(); i++) {
		BString row(fAddedMeasures[i].label); row << " (" << fAddedMeasures[i].aggName << ")";
		fMeasureList->AddItem(new BStringItem(row.String())); fMeasureList->Invalidate();
	}
}
void PivotWindow::MessageReceived(BMessage* message)
{
	if (message->what == 'pvns') { bool ns = fNewSheetCheck->Value() != 0; fDestField->SetEnabled(!ns); if (ns) fDestField->SetText("A1"); return; }
	if (message->what == 'pksr') { BMessage r(kMsgPivotPickSourceReq); r.AddMessenger("replyTo", BMessenger(this)); fTarget.SendMessage(&r); Hide(); return; }
	if (message->what == 'pkds') { BMessage r(kMsgPivotPickDestReq); r.AddMessenger("replyTo", BMessenger(this)); fTarget.SendMessage(&r); Hide(); return; }
	if (message->what == kMsgPivotPickedSource) { BString r; if (message->FindString("range", &r) == B_OK && r.Length() > 0) fSourceField->SetText(r.String()); if (IsHidden()) Show(); Activate(); fAddedMeasures.clear(); RefreshMeasureList(); RequestDetectColumns(); return; }
	if (message->what == kMsgPivotPickedDest) { BString r; if (message->FindString("range", &r) == B_OK && r.Length() > 0) { int32 c = r.FindFirst(':'); if (c > 0) r.Truncate(c); fDestField->SetText(r.String()); } if (IsHidden()) Show(); Activate(); return; }
	if (message->what == 'pvam') {
		int32 vc = -1; BString vl;
		if (BMenuItem* m = fValField->Menu()->FindMarked()) if (m->Message() && m->Message()->FindInt32("col", &vc) == B_OK) vl = m->Label();
		if (vc != -1) { AddedMeasure am; am.col = vc; am.agg = (int32)AggFuncFromMenuField(fAggField); am.label = vl; if (BMenuItem* amIt = fAggField->Menu()->FindMarked()) am.aggName = amIt->Label(); fAddedMeasures.push_back(am); RefreshMeasureList(); }
		return;
	}
	if (message->what == 'pvrm') { int32 sel = fMeasureList->CurrentSelection(); if (sel >= 0 && sel < (int32)fAddedMeasures.size()) { fAddedMeasures.erase(fAddedMeasures.begin() + sel); RefreshMeasureList(); } return; }
	if (message->what == kMsgDetectLocal) { RequestDetectColumns(); return; }
	if (message->what == kMsgPivotColumnsInfo) { RebuildColumnPickers(message); return; }
	if (message->what == kMsgCreateLocal) {
		BMessage request(kMsgPivotRequest); request.AddString("source", fSourceField->Text()); request.AddBool("newSheet", fNewSheetCheck->Value() != 0); request.AddString("dest", fNewSheetCheck->Value() ? "A1" : fDestField->Text());
		int32 agg = (int32)AggFuncFromMenuField(fAggField); request.AddInt32("agg", agg);
		int32 colFieldCol = -1; if (BMenuItem* m = fColumnFieldMenu->Menu()->FindMarked()) if (m->Message()) m->Message()->FindInt32("col", &colFieldCol);
		if (!fAddedMeasures.empty()) {
			request.AddInt32("columnField", colFieldCol);
			for (size_t i = 0; i < fAddedMeasures.size(); i++) { request.AddInt32("measureCol", fAddedMeasures[i].col); request.AddInt32("measureAgg", fAddedMeasures[i].agg); BString lbl(fAddedMeasures[i].label); lbl << " (" << fAddedMeasures[i].aggName << ")"; request.AddString("measureLabel", lbl); }
		} else {
			int32 valFieldCol = -1; BString valLabel; if (BMenuItem* m = fValField->Menu()->FindMarked()) if (m->Message() && m->Message()->FindInt32("col", &valFieldCol) == B_OK) valLabel = m->Label();
			if (colFieldCol != -1 || valFieldCol != -1) { request.AddInt32("columnField", colFieldCol); if (valFieldCol != -1) { request.AddInt32("measureCol", valFieldCol); request.AddInt32("measureAgg", agg); request.AddString("measureLabel", valLabel); } }
		}
		fTarget.SendMessage(&request); Hide(); return;
	}
	BWindow::MessageReceived(message);
}
bool PivotWindow::QuitRequested() { Hide(); return false; }
