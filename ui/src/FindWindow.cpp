#include "FindWindow.h"
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <cstdio>
#include <GridView.h>
#include <GroupView.h>
#include <LayoutBuilder.h>
#include <ListItem.h>
#include <ListView.h>
#include <ScrollView.h>
#include <StringView.h>
#include <TabView.h>
#include <TextControl.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "FindWindow"

static const uint32 kMsgFindNextLocal = 'fnlc';
static const uint32 kMsgFindAllLocal = 'falc';
static const uint32 kMsgReplaceCurrentLocal = 'rclc';
static const uint32 kMsgReplaceAllLocal = 'ralc';
static const uint32 kMsgResultSelected = 'fslc';
static const uint32 kMsgSyncFindText = 'fsyn';
static const uint32 kMsgSyncRepText = 'rsyn';

FindWindow::FindWindow(BMessenger target)
	: BWindow(BRect(150, 150, 610, 535), B_TRANSLATE("Trova e sostituisci"),
		B_FLOATING_WINDOW_LOOK, B_FLOATING_APP_WINDOW_FEEL,
		B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS),
	fTarget(target)
{
	fTabView = new BTabView("findTabs", B_WIDTH_FROM_LABEL);

	// Zakladka 1: Znajdz
	BGroupView* findTab = new BGroupView(B_VERTICAL, 8);
	findTab->SetName(B_TRANSLATE("Trova"));
	fFindSearchField = new BTextControl("fsearch", B_TRANSLATE("Cerca:"), "", new BMessage(kMsgFindNextLocal));
	fFindSearchField->SetModificationMessage(new BMessage(kMsgSyncFindText));
	fFindSearchField->SetTarget(this);

	fFindAllSheetsBox = new BCheckBox("fallsheets", B_TRANSLATE("Cerca in tutti i fogli"), NULL);
	fFindAllSheetsBox->SetValue(B_CONTROL_ON);

	BButton* findAllBtn = new BButton("findAll", B_TRANSLATE("Trova tutto"), new BMessage(kMsgFindAllLocal));
	findAllBtn->SetTarget(this);
	BButton* findNextBtn1 = new BButton("find1", B_TRANSLATE("Trova successivo"), new BMessage(kMsgFindNextLocal));
	findNextBtn1->SetTarget(this);

	fCountLabel = new BStringView("cntLbl", B_TRANSLATE("Risultati:"));
	fResultsList = new BListView("resList", B_SINGLE_SELECTION_LIST);
	fResultsList->SetSelectionMessage(new BMessage(kMsgResultSelected));
	fResultsList->SetInvocationMessage(new BMessage(kMsgResultSelected));
	BScrollView* resScroll = new BScrollView("resSc", fResultsList, 0, false, true);
	resScroll->SetExplicitMinSize(BSize(400, 140));

	BLayoutBuilder::Group<>(findTab, B_VERTICAL, 6).SetInsets(10)
		.Add(fFindSearchField)
		.AddGroup(B_HORIZONTAL, 8).Add(fFindAllSheetsBox).AddGlue().Add(findAllBtn).Add(findNextBtn1).End()
		.Add(fCountLabel)
		.Add(resScroll);

	// Zakladka 2: Zamien (domyslnie tylko w biezacym arkuszu!)
	BGroupView* repTab = new BGroupView(B_VERTICAL, 8);
	repTab->SetName(B_TRANSLATE("Sostituisci"));
	fRepSearchField = new BTextControl("rsearch", B_TRANSLATE("Cerca:"), "", new BMessage(kMsgFindNextLocal));
	fRepSearchField->SetModificationMessage(new BMessage(kMsgSyncRepText));
	fRepSearchField->SetTarget(this);
	fReplaceField = new BTextControl("replace", B_TRANSLATE("Sostituisci con:"), "", NULL);
	fRepAllSheetsBox = new BCheckBox("rallsheets", B_TRANSLATE("Sostituisci in tutti i fogli"), NULL);
	fRepAllSheetsBox->SetValue(B_CONTROL_OFF);

	BGridView* repGrid = new BGridView(8, 6);
	BLayoutBuilder::Grid<>(repGrid)
		.Add(fRepSearchField->CreateLabelLayoutItem(), 0, 0).Add(fRepSearchField->CreateTextViewLayoutItem(), 1, 0)
		.Add(fReplaceField->CreateLabelLayoutItem(), 0, 1).Add(fReplaceField->CreateTextViewLayoutItem(), 1, 1);

	BButton* repAllBtn = new BButton("replaceAll", B_TRANSLATE("Sostituisci tutto"), new BMessage(kMsgReplaceAllLocal));
	repAllBtn->SetTarget(this);
	BButton* repBtn = new BButton("replace", B_TRANSLATE("Sostituisci"), new BMessage(kMsgReplaceCurrentLocal));
	repBtn->SetTarget(this);
	BButton* findNextBtn2 = new BButton("find2", B_TRANSLATE("Trova successivo"), new BMessage(kMsgFindNextLocal));
	findNextBtn2->SetTarget(this);

	BLayoutBuilder::Group<>(repTab, B_VERTICAL, 8).SetInsets(10)
		.Add(repGrid)
		.Add(fRepAllSheetsBox)
		.AddGroup(B_HORIZONTAL, 8).AddGlue().Add(repAllBtn).Add(repBtn).Add(findNextBtn2).End()
		.AddGlue();

	fTabView->AddTab(findTab);
	fTabView->AddTab(repTab);

	fMatchCaseBox = new BCheckBox("mcase", B_TRANSLATE("Maiuscole/minuscole"), NULL);
	fWholeCellBox = new BCheckBox("wcell", B_TRANSLATE("Intera cella"), NULL);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 4).SetInsets(8)
		.Add(fTabView)
		.AddGroup(B_HORIZONTAL, 16).SetInsets(10, 4, 10, 6).Add(fMatchCaseBox).Add(fWholeCellBox).AddGlue().End();

	fResultsList->SetTarget(this);
	fFindSearchField->MakeFocus(true);
}

void FindWindow::SelectTab(int tab) {
	if (fTabView && tab >= 0 && tab < fTabView->CountTabs()) fTabView->Select(tab);
	if (tab == 1) fRepSearchField->MakeFocus(true);
	else fFindSearchField->MakeFocus(true);
}

void FindWindow::JumpToCurrentResult() {
	int32 idx = fResultsList->CurrentSelection();
	if (idx >= 0 && (size_t)idx < fResultAddrs.size()) {
		BMessage jmp(kMsgFindJumpTo);
		jmp.AddInt32("sheet", fResultSheets[idx]);
		jmp.AddString("addr", fResultAddrs[idx].String());
		fTarget.SendMessage(&jmp);
	}
}

void FindWindow::SendSearchMessage(uint32 what) {
	bool isRep = (fTabView->Selection() == 1);
	BString q = isRep ? fRepSearchField->Text() : fFindSearchField->Text();
	BMessage forward(what);
	forward.AddString("text", q.String());
	forward.AddString("replace", fReplaceField->Text());
	forward.AddBool("matchCase", fMatchCaseBox->Value() == B_CONTROL_ON);
	forward.AddBool("wholeCell", fWholeCellBox->Value() == B_CONTROL_ON);
	forward.AddBool("allSheets", (isRep ? fRepAllSheetsBox : fFindAllSheetsBox)->Value() == B_CONTROL_ON);
	fTarget.SendMessage(&forward);
}

void FindWindow::MessageReceived(BMessage* message) {
	switch (message->what) {
		case kMsgSyncFindText:
			if (strcmp(fRepSearchField->Text(), fFindSearchField->Text()) != 0)
				fRepSearchField->SetText(fFindSearchField->Text());
			fResultsList->MakeEmpty(); fResultSheets.clear(); fResultAddrs.clear();
			fCountLabel->SetText(B_TRANSLATE("Risultati:"));
			return;
		case kMsgSyncRepText:
			if (strcmp(fFindSearchField->Text(), fRepSearchField->Text()) != 0)
				fFindSearchField->SetText(fRepSearchField->Text());
			return;
		case kMsgFindNextLocal:
			if (!fResultAddrs.empty() && fTabView->Selection() == 0) {
				int32 cur = fResultsList->CurrentSelection();
				int32 next = (cur < 0) ? 0 : ((cur + 1) % (int32)fResultAddrs.size());
				fResultsList->Select(next);
				fResultsList->ScrollToSelection();
				JumpToCurrentResult();
			} else {
				SendSearchMessage(kMsgFindNext);
			}
			return;
		case kMsgFindAllLocal: SendSearchMessage(kMsgFindAll); return;
		case kMsgReplaceCurrentLocal: SendSearchMessage(kMsgReplaceCurrent); return;
		case kMsgReplaceAllLocal: SendSearchMessage(kMsgReplaceAll); return;
		case kMsgFindResults: {
			fResultsList->MakeEmpty(); fResultSheets.clear(); fResultAddrs.clear();
			BString sheetName, addr, preview; int32 shIdx = 0; bool multiSheet = false;
			message->FindBool("multiSheet", &multiSheet);
			for (int32 i = 0; message->FindString("addr", i, &addr) == B_OK; i++) {
				message->FindInt32("sheet", i, &shIdx);
				message->FindString("sheetName", i, &sheetName);
				message->FindString("preview", i, &preview);
				fResultSheets.push_back(shIdx);
				fResultAddrs.push_back(addr);
				BString row("[");
				if (multiSheet && sheetName.Length() > 0) row << sheetName << " ! ";
				row << addr << "]   " << preview;
				fResultsList->AddItem(new BStringItem(row.String()));
			}
			char lbl[64]; snprintf(lbl, sizeof(lbl), "%s (%d)", B_TRANSLATE("Risultati:"), (int)fResultAddrs.size());
			fCountLabel->SetText(lbl);
			if (!fResultAddrs.empty()) {
				fResultsList->Select(0);
				JumpToCurrentResult();
			}
			return;
		}
		case kMsgResultSelected:
			JumpToCurrentResult();
			return;
	}
	BWindow::MessageReceived(message);
}

bool FindWindow::QuitRequested() { Hide(); return false; }
