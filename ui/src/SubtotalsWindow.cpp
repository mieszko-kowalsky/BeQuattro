#include "SubtotalsWindow.h"
#include <Button.h>
#include <Catalog.h>
#include <GridView.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SubtotalsWindow"

static const uint32 kMsgDoSubtotals = 'sbdo';
static const uint32 kMsgClrSubtotals = 'sbcl';

SubtotalsWindow::SubtotalsWindow(BMessenger target, int firstCol, const std::vector<BString>& colLabels, int defaultGroupIdx)
	: BWindow(BRect(200, 160, 560, 360), B_TRANSLATE("Subtotali"),
		B_FLOATING_WINDOW_LOOK, B_FLOATING_APP_WINDOW_FEEL,
		B_NOT_ZOOMABLE | B_NOT_RESIZABLE | B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS),
	fTarget(target), fFirstCol(firstCol)
{
	BPopUpMenu* gm = new BPopUpMenu("grp");
	for (size_t c = 0; c < colLabels.size(); c++) gm->AddItem(new BMenuItem(colLabels[c].String(), NULL));
	int gi = (defaultGroupIdx >= 0 && defaultGroupIdx < (int)colLabels.size()) ? defaultGroupIdx : 0;
	gm->ItemAt(gi)->SetMarked(true);
	fGroupField = new BMenuField("gf", B_TRANSLATE("Ad ogni cambiamento in:"), gm);

	BPopUpMenu* fm = new BPopUpMenu("fn");
	const char* fns[] = { "SUM", "AVERAGE", "COUNT", "MIN", "MAX" };
	for (int i = 0; i < 5; i++) fm->AddItem(new BMenuItem(fns[i], NULL));
	fm->ItemAt(0)->SetMarked(true);
	fFuncField = new BMenuField("ff", B_TRANSLATE("Usa funzione:"), fm);

	BPopUpMenu* tm = new BPopUpMenu("tgt");
	for (size_t c = 0; c < colLabels.size(); c++) tm->AddItem(new BMenuItem(colLabels[c].String(), NULL));
	if (colLabels.size() > 1) tm->ItemAt((int32)colLabels.size() - 1)->SetMarked(true);
	else tm->ItemAt(0)->SetMarked(true);
	fTargetColField = new BMenuField("tf", B_TRANSLATE("Aggiungi subtotale a:"), tm);

	BGridView* grid = new BGridView(8, 6);
	BLayoutBuilder::Grid<>(grid)
		.Add(fGroupField->CreateLabelLayoutItem(), 0, 0).Add(fGroupField->CreateMenuBarLayoutItem(), 1, 0)
		.Add(fFuncField->CreateLabelLayoutItem(), 0, 1).Add(fFuncField->CreateMenuBarLayoutItem(), 1, 1)
		.Add(fTargetColField->CreateLabelLayoutItem(), 0, 2).Add(fTargetColField->CreateMenuBarLayoutItem(), 1, 2);

	BButton* remBtn = new BButton("rem", B_TRANSLATE("Rimuovi tutto"), new BMessage(kMsgClrSubtotals));
	BButton* cancelBtn = new BButton("cnl", B_TRANSLATE("Annulla"), new BMessage(B_QUIT_REQUESTED));
	BButton* okBtn = new BButton("ok", B_TRANSLATE("Applica"), new BMessage(kMsgDoSubtotals));
	okBtn->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 10).SetInsets(12)
		.Add(grid)
		.AddGroup(B_HORIZONTAL, 8).Add(remBtn).AddGlue().Add(cancelBtn).Add(okBtn).End();
}

bool SubtotalsWindow::QuitRequested() { Hide(); Quit(); return false; }

void SubtotalsWindow::MessageReceived(BMessage* m) {
	if (m->what == kMsgClrSubtotals) { Hide(); fTarget.SendMessage(kMsgSubtotalsRemove); Quit(); return; }
	if (m->what == kMsgDoSubtotals) {
		Hide();
		BMessage req(kMsgSubtotalsApply);
		req.AddInt32("groupCol", fFirstCol + fGroupField->Menu()->IndexOf(fGroupField->Menu()->FindMarked()));
		req.AddInt32("targetCol", fFirstCol + fTargetColField->Menu()->IndexOf(fTargetColField->Menu()->FindMarked()));
		req.AddString("func", fFuncField->Menu()->FindMarked()->Label());
		fTarget.SendMessage(&req);
		Quit();
		return;
	}
	BWindow::MessageReceived(m);
}
