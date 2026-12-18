#include "SparklineWindow.h"
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <SeparatorView.h>
#include <TextControl.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SparklineWindow"

static const uint32 kMsgSpkOk      = 'spok';
static const uint32 kMsgPickData   = 'spkd';
static const uint32 kMsgPickDest   = 'spkt';

SparklineWindow::SparklineWindow(BMessenger target, const char* defaultDataRange, const char* defaultDestRange)
	: BWindow(BRect(220, 160, 650, 385), B_TRANSLATE("Insert Sparkline"),
		B_TITLED_WINDOW, B_NOT_RESIZABLE | B_ASYNCHRONOUS_CONTROLS),
	fTarget(target), fPickTarget(0)
{
	fDataField = new BTextControl("spkData", B_TRANSLATE("Data range:"), defaultDataRange ? defaultDataRange : "B2:E2", NULL);
	fDestField = new BTextControl("spkDest", B_TRANSLATE("Destination:"), defaultDestRange ? defaultDestRange : "F2", NULL);
	fPickDataBtn = new BButton("pkData", "...", new BMessage(kMsgPickData));
	fPickDestBtn = new BButton("pkDest", "...", new BMessage(kMsgPickDest));
	fPickDataBtn->SetExplicitMinSize(BSize(32, B_SIZE_UNSET)); fPickDataBtn->SetExplicitMaxSize(BSize(32, B_SIZE_UNSET));
	fPickDestBtn->SetExplicitMinSize(BSize(32, B_SIZE_UNSET)); fPickDestBtn->SetExplicitMaxSize(BSize(32, B_SIZE_UNSET));

	BPopUpMenu* tm = new BPopUpMenu("spkTypeMenu");
	tm->AddItem(new BMenuItem(B_TRANSLATE("Line"), NULL));
	tm->AddItem(new BMenuItem(B_TRANSLATE("Column"), NULL));
	tm->AddItem(new BMenuItem(B_TRANSLATE("Win / Loss"), NULL));
	tm->ItemAt(0)->SetMarked(true);
	fTypeField = new BMenuField("spkType", B_TRANSLATE("Type:"), tm);
	fTypeField->SetExplicitMinSize(BSize(185, B_SIZE_UNSET));
	fTypeField->SetExplicitMaxSize(BSize(185, B_SIZE_UNSET));

	BPopUpMenu* cm = new BPopUpMenu("spkColMenu");
	cm->AddItem(new BMenuItem(B_TRANSLATE("Blue"), NULL));
	cm->AddItem(new BMenuItem(B_TRANSLATE("Green"), NULL));
	cm->AddItem(new BMenuItem(B_TRANSLATE("Orange"), NULL));
	cm->AddItem(new BMenuItem(B_TRANSLATE("Purple"), NULL));
	cm->AddItem(new BMenuItem(B_TRANSLATE("Red"), NULL));
	cm->ItemAt(0)->SetMarked(true);
	fColorField = new BMenuField("spkColor", B_TRANSLATE("Color:"), cm);
	fColorField->SetExplicitMinSize(BSize(195, B_SIZE_UNSET));
	fColorField->SetExplicitMaxSize(BSize(195, B_SIZE_UNSET));

	fMarkersBox = new BCheckBox("spkMrk", B_TRANSLATE("Highlight min / max points"), NULL);
	fMarkersBox->SetValue(B_CONTROL_ON);

	BButton* cnl = new BButton("cnl", B_TRANSLATE("Cancel"), new BMessage(B_QUIT_REQUESTED));
	BButton* ok = new BButton("ok", B_TRANSLATE("Insert"), new BMessage(kMsgSpkOk));
	ok->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 8).SetInsets(12)
		.AddGroup(B_HORIZONTAL, 4).Add(fDataField).Add(fPickDataBtn).End()
		.AddGroup(B_HORIZONTAL, 4).Add(fDestField).Add(fPickDestBtn).End()
		.AddGroup(B_HORIZONTAL, 10).Add(fTypeField).Add(fColorField).End()
		.Add(fMarkersBox)
		.Add(new BSeparatorView(B_HORIZONTAL))
		.AddGroup(B_HORIZONTAL, 8).AddGlue().Add(cnl).Add(ok).End();

	fDataField->MakeFocus(true);
}

void SparklineWindow::MessageReceived(BMessage* m) {
	switch (m->what) {
		case kMsgPickData:
		case kMsgPickDest: {
			fPickTarget = (m->what == kMsgPickData) ? 1 : 2;
			BMessage req(kMsgSparklinePickReq);
			req.AddBool("start", true);
			req.AddMessenger("replyTo", BMessenger(this));
			fTarget.SendMessage(&req);
			Hide();
			break;
		}
		case kMsgSparklinePicked: {
			BString rng;
			if (m->FindString("range", &rng) == B_OK && rng.Length() > 0) {
				if (fPickTarget == 1) fDataField->SetText(rng.String());
				else if (fPickTarget == 2) fDestField->SetText(rng.String());
			}
			fPickTarget = 0;
			if (IsHidden()) Show();
			Activate();
			break;
		}
		case kMsgSpkOk: {
			BMessage req(kMsgInsertSparkline);
			req.AddString("dataRange", fDataField->Text());
			req.AddString("destRange", fDestField->Text());
			req.AddInt32("type", fTypeField->Menu()->IndexOf(fTypeField->Menu()->FindMarked()));
			req.AddInt32("color", fColorField->Menu()->IndexOf(fColorField->Menu()->FindMarked()));
			req.AddBool("markers", fMarkersBox->Value() == B_CONTROL_ON);
			fTarget.SendMessage(&req);
			PostMessage(B_QUIT_REQUESTED);
			break;
		}
		default: BWindow::MessageReceived(m);
	}
}
