#include "FillSeriesWindow.h"
#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <TextControl.h>
#include <cstdio>
#include <cstring>
#include <ctime>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "FillSeriesWindow"

FillSeriesWindow::FillSeriesWindow(BMessenger target, const char* initialRange, const char* initialStart, bool defaultRows)
	: BWindow(BRect(0, 0, 360, 250), B_TRANSLATE("Riempi serie"), B_FLOATING_WINDOW_LOOK,
		B_NORMAL_WINDOW_FEEL, B_NOT_RESIZABLE | B_AUTO_UPDATE_SIZE_LIMITS),
	fTarget(target), fSelectedDir(defaultRows ? 0 : 1), fSelectedType(0)
{
	BPopUpMenu* dirMenu = new BPopUpMenu("dir");
	BMessage* mDown = new BMessage('fdir'); mDown->AddInt32("v", 0);
	BMessage* mRight = new BMessage('fdir'); mRight->AddInt32("v", 1);
	BMenuItem* itDown = new BMenuItem(B_TRANSLATE("Colonne (verso il basso)"), mDown);
	BMenuItem* itRight = new BMenuItem(B_TRANSLATE("Righe (verso destra)"), mRight);
	dirMenu->AddItem(itDown); dirMenu->AddItem(itRight);
	(defaultRows ? itDown : itRight)->SetMarked(true);
	fDirField = new BMenuField("dirField", B_TRANSLATE("Direzione:"), dirMenu);

	BPopUpMenu* typeMenu = new BPopUpMenu("type");
	const char* types[] = {
		B_TRANSLATE("Lineare"), B_TRANSLATE("Crescita (geometrica)"),
		B_TRANSLATE("Data - Giorni"), B_TRANSLATE("Data - Giorni lavorativi"),
		B_TRANSLATE("Data - Mesi"), B_TRANSLATE("Data - Anni")
	};
	for (int i = 0; i < 6; i++) {
		BMessage* tm = new BMessage('ftyp'); tm->AddInt32("v", i);
		BMenuItem* ti = new BMenuItem(types[i], tm);
		if (i == 0) ti->SetMarked(true);
		typeMenu->AddItem(ti);
	}
	fTypeField = new BMenuField("typeField", B_TRANSLATE("Tipo:"), typeMenu);

	fRangeCtrl = new BTextControl("range", B_TRANSLATE("Intervallo:"), initialRange ? initialRange : "A1:A10", NULL);
	BButton* pickBtn = new BButton("pick", "...", new BMessage('fpik'));
	pickBtn->SetExplicitMinSize(BSize(30, B_SIZE_UNSET));
	pickBtn->SetExplicitMaxSize(BSize(30, B_SIZE_UNSET));

	fStartCtrl = new BTextControl("start", B_TRANSLATE("Valore iniziale:"), initialStart ? initialStart : "1", NULL);
	fStepCtrl = new BTextControl("step", B_TRANSLATE("Incremento:"), "1", NULL);
	fStopCtrl = new BTextControl("stop", B_TRANSLATE("Valore finale (opzionale):"), "", NULL);

	BButton* cancelBtn = new BButton("cancel", B_TRANSLATE("Annulla"), new BMessage(B_QUIT_REQUESTED));
	BButton* okBtn = new BButton("ok", B_TRANSLATE("OK"), new BMessage('fok '));
	okBtn->MakeDefault(true);

	BLayoutItem* dirItem = fDirField->CreateMenuBarLayoutItem();
	BLayoutItem* typeItem = fTypeField->CreateMenuBarLayoutItem();
	BLayoutItem* rangeItem = fRangeCtrl->CreateTextViewLayoutItem();
	BLayoutItem* startItem = fStartCtrl->CreateTextViewLayoutItem();
	BLayoutItem* stepItem = fStepCtrl->CreateTextViewLayoutItem();
	BLayoutItem* stopItem = fStopCtrl->CreateTextViewLayoutItem();
	BLayoutItem* items[] = { dirItem, typeItem, startItem, stepItem, stopItem };
	for (int i = 0; i < 5; i++) {
		items[i]->SetExplicitMinSize(BSize(220, B_SIZE_UNSET));
		items[i]->SetExplicitMaxSize(BSize(220, B_SIZE_UNSET));
	}
	rangeItem->SetExplicitMinSize(BSize(184, B_SIZE_UNSET));
	rangeItem->SetExplicitMaxSize(BSize(184, B_SIZE_UNSET));

	BLayoutBuilder::Group<>(this, B_VERTICAL, 8)
		.SetInsets(12)
		.AddGrid(6, 6)
			.Add(fRangeCtrl->CreateLabelLayoutItem(), 0, 0)
			.AddGroup(B_HORIZONTAL, 4, 1, 0).Add(rangeItem).Add(pickBtn).End()
			.Add(fDirField->CreateLabelLayoutItem(), 0, 1).Add(dirItem, 1, 1)
			.Add(fTypeField->CreateLabelLayoutItem(), 0, 2).Add(typeItem, 1, 2)
			.Add(fStartCtrl->CreateLabelLayoutItem(), 0, 3).Add(startItem, 1, 3)
			.Add(fStepCtrl->CreateLabelLayoutItem(), 0, 4).Add(stepItem, 1, 4)
			.Add(fStopCtrl->CreateLabelLayoutItem(), 0, 5).Add(stopItem, 1, 5)
		.End()
		.AddGroup(B_HORIZONTAL, 8)
			.AddGlue().Add(cancelBtn).Add(okBtn)
		.End();

	CenterOnScreen();
}

void FillSeriesWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case 'fdir': message->FindInt32("v", &fSelectedDir); break;
		case 'ftyp': {
			message->FindInt32("v", &fSelectedType);
			if (fSelectedType >= 2 && (strcmp(fStartCtrl->Text(), "1") == 0 || fStartCtrl->Text()[0] == '\0')) {
				time_t now = time(NULL); struct tm tmNow = *localtime(&now);
				char db[32]; strftime(db, sizeof(db), "%Y-%m-%d", &tmNow);
				fStartCtrl->SetText(db);
			}
			break;
		}
		case 'fpik': {
			BMessage req(kMsgFillSeriesPickReq);
			req.AddMessenger("replyTo", BMessenger(this));
			fTarget.SendMessage(&req);
			Hide();
			break;
		}
		case kMsgFillSeriesPicked: {
			BString rng;
			if (message->FindString("range", &rng) == B_OK && rng.Length() > 0)
				fRangeCtrl->SetText(rng.String());
			if (IsHidden()) Show();
			Activate();
			break;
		}
		case 'fok ': {
			BMessage req(kMsgFillSeriesApply);
			req.AddString("range", fRangeCtrl->Text());
			req.AddInt32("dir", fSelectedDir);
			req.AddInt32("type", fSelectedType);
			req.AddString("start", fStartCtrl->Text());
			req.AddString("step", fStepCtrl->Text());
			req.AddString("stop", fStopCtrl->Text());
			fTarget.SendMessage(&req);
			PostMessage(B_QUIT_REQUESTED);
			break;
		}
		default: BWindow::MessageReceived(message); break;
	}
}
