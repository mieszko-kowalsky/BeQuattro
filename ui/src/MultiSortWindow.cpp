#include "MultiSortWindow.h"
#include <Box.h>
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MultiSortWindow"

static const uint32 kMsgDoMultiSort = 'msdo';

MultiSortWindow::MultiSortWindow(BMessenger target, int firstCol, const std::vector<BString>& colLabels)
	: BWindow(BRect(160, 150, 760, 340), B_TRANSLATE("Ordina personalizzato"),
		B_FLOATING_WINDOW_LOOK, B_FLOATING_APP_WINDOW_FEEL,
		B_NOT_ZOOMABLE | B_NOT_RESIZABLE | B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS),
	fTarget(target), fFirstCol(firstCol)
{
	fHasHeadersBox = new BCheckBox("hdrs", B_TRANSLATE("La prima riga contiene intestazioni"), NULL);
	fHasHeadersBox->SetValue(B_CONTROL_ON);

	BBox* levelBoxes[3];
	const char* boxTitles[3] = { B_TRANSLATE("Ordina per:"), B_TRANSLATE("Poi per:"), B_TRANSLATE("Infine per:") };
	for (int level = 0; level < 3; level++) {
		BPopUpMenu* cm = new BPopUpMenu("col");
		if (level > 0) cm->AddItem(new BMenuItem(B_TRANSLATE("(Nessuna)"), NULL));
		for (size_t c = 0; c < colLabels.size(); c++) cm->AddItem(new BMenuItem(colLabels[c].String(), NULL));
		cm->ItemAt(0)->SetMarked(true);
		fColField[level] = new BMenuField("cf", NULL, cm);

		BPopUpMenu* om = new BPopUpMenu("ord");
		om->AddItem(new BMenuItem(B_TRANSLATE("Crescente (A → Z)"), NULL));
		om->AddItem(new BMenuItem(B_TRANSLATE("Decrescente (Z → A)"), NULL));
		om->ItemAt(0)->SetMarked(true);
		fOrderField[level] = new BMenuField("of", NULL, om);

		levelBoxes[level] = new BBox("lvlBox");
		levelBoxes[level]->SetLabel(boxTitles[level]);
		BLayoutBuilder::Group<>(levelBoxes[level], B_VERTICAL, 6)
			.SetInsets(8, levelBoxes[level]->TopBorderOffset() + 6, 8, 8)
			.Add(fColField[level])
			.Add(fOrderField[level]);
	}

	BButton* cancelBtn = new BButton("cnl", B_TRANSLATE("Annulla"), new BMessage(B_QUIT_REQUESTED));
	BButton* okBtn = new BButton("ok", B_TRANSLATE("Ordina"), new BMessage(kMsgDoMultiSort));
	okBtn->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 10).SetInsets(12)
		.Add(fHasHeadersBox)
		.AddGroup(B_HORIZONTAL, 10)
			.Add(levelBoxes[0])
			.Add(levelBoxes[1])
			.Add(levelBoxes[2])
		.End()
		.AddGroup(B_HORIZONTAL, 8).AddGlue().Add(cancelBtn).Add(okBtn).End();
}

bool MultiSortWindow::QuitRequested() { Hide(); Quit(); return false; }

void MultiSortWindow::MessageReceived(BMessage* m) {
	if (m->what == kMsgDoMultiSort) {
		Hide();
		BMessage req(kMsgMultiSortApply);
		req.AddBool("hasHeaders", fHasHeadersBox->Value() == B_CONTROL_ON);
		for (int i = 0; i < 3; i++) {
			int idx = fColField[i]->Menu()->IndexOf(fColField[i]->Menu()->FindMarked());
			int col = (i == 0) ? (fFirstCol + idx) : (idx == 0 ? -1 : fFirstCol + idx - 1);
			bool asc = fOrderField[i]->Menu()->IndexOf(fOrderField[i]->Menu()->FindMarked()) == 0;
			req.AddInt32("col", col);
			req.AddBool("asc", asc);
		}
		fTarget.SendMessage(&req);
		Quit();
		return;
	}
	BWindow::MessageReceived(m);
}
