#include "CsvExportWindow.h"
#include <Box.h>
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <GridView.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <TextControl.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "CsvExportWindow"

static const uint32 kMsgDoExportClick = 'cxdo';

CsvExportWindow::CsvExportWindow(BMessenger target, bool hasSelection)
	: BWindow(BRect(180, 160, 620, 420), B_TRANSLATE("Esporta CSV"),
		B_FLOATING_WINDOW_LOOK, B_FLOATING_APP_WINDOW_FEEL,
		B_NOT_ZOOMABLE | B_NOT_RESIZABLE | B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS),
	fTarget(target)
{
	BPopUpMenu* encM = new BPopUpMenu("enc");
	const char* encs[] = { "UTF-8 (BOM)", "UTF-8", "Windows-1250 (Europa Środkowa)", "ISO-8859-2" };
	for (int i = 0; i < 4; i++) encM->AddItem(new BMenuItem(encs[i], NULL));
	encM->ItemAt(0)->SetMarked(true); fEncodingField = new BMenuField("enc", B_TRANSLATE("Codifica:"), encM);

	BPopUpMenu* sepM = new BPopUpMenu("sep");
	const char* seps[] = { B_TRANSLATE("Punto e virgola (;)"), B_TRANSLATE("Virgola (,)"), B_TRANSLATE("Tabulazione (Tab)"), B_TRANSLATE("Personalizzato") };
	for (int i = 0; i < 4; i++) sepM->AddItem(new BMenuItem(seps[i], NULL));
	sepM->ItemAt(0)->SetMarked(true); fSepField = new BMenuField("sep", B_TRANSLATE("Separatore:"), sepM);
	fCustomSepField = new BTextControl("csep", "", "|", NULL);
	fCustomSepField->SetExplicitMaxSize(BSize(34, B_SIZE_UNSET));

	BPopUpMenu* qtM = new BPopUpMenu("qt");
	const char* qts[] = { "\"", "'", B_TRANSLATE("Nessuno") };
	for (int i = 0; i < 3; i++) qtM->AddItem(new BMenuItem(qts[i], NULL));
	qtM->ItemAt(0)->SetMarked(true); fQuoteField = new BMenuField("qt", B_TRANSLATE("Delimitatore testo:"), qtM);

	fVisibleOnlyBox = new BCheckBox("vis", B_TRANSLATE("Solo righe visibili (escludi righe nascoste da filtro)"), NULL);
	fVisibleOnlyBox->SetValue(B_CONTROL_ON);
	fSelectionOnlyBox = new BCheckBox("sel", B_TRANSLATE("Solo intervallo selezionato"), NULL);
	fSelectionOnlyBox->SetValue(hasSelection ? B_CONTROL_ON : B_CONTROL_OFF);
	fSelectionOnlyBox->SetEnabled(hasSelection);

	BGridView* grid = new BGridView(8, 6);
	BLayoutBuilder::Grid<>(grid).SetInsets(10)
		.Add(fEncodingField->CreateLabelLayoutItem(), 0, 0).Add(fEncodingField->CreateMenuBarLayoutItem(), 1, 0, 2, 1)
		.Add(fSepField->CreateLabelLayoutItem(), 0, 1).Add(fSepField->CreateMenuBarLayoutItem(), 1, 1).Add(fCustomSepField, 2, 1)
		.Add(fQuoteField->CreateLabelLayoutItem(), 0, 2).Add(fQuoteField->CreateMenuBarLayoutItem(), 1, 2)
		.Add(fVisibleOnlyBox, 0, 3, 3, 1)
		.Add(fSelectionOnlyBox, 0, 4, 3, 1);

	BButton* cancelBtn = new BButton("cnl", B_TRANSLATE("Annulla"), new BMessage(B_QUIT_REQUESTED));
	BButton* expBtn = new BButton("exp", B_TRANSLATE("Esporta" B_UTF8_ELLIPSIS), new BMessage(kMsgDoExportClick));
	expBtn->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 8).SetInsets(10)
		.Add(grid)
		.AddGroup(B_HORIZONTAL, 8).AddGlue().Add(cancelBtn).Add(expBtn).End();
}

bool CsvExportWindow::QuitRequested() { Hide(); Quit(); return false; }

void CsvExportWindow::MessageReceived(BMessage* m) {
	if (m->what == kMsgDoExportClick) {
		Hide();
		int enc = fEncodingField->Menu()->IndexOf(fEncodingField->Menu()->FindMarked());
		int sIdx = fSepField->Menu()->IndexOf(fSepField->Menu()->FindMarked());
		char sep = (sIdx == 1) ? ',' : (sIdx == 2 ? '\t' : (sIdx == 3 && fCustomSepField->Text()[0] ? fCustomSepField->Text()[0] : ';'));
		int qIdx = fQuoteField->Menu()->IndexOf(fQuoteField->Menu()->FindMarked());
		char qt = (qIdx == 0) ? '"' : (qIdx == 1 ? '\'' : '\0');
		BMessage req(kMsgCsvExportStart);
		req.AddInt32("encoding", enc); req.AddInt8("sep", sep); req.AddInt8("quote", qt);
		req.AddBool("visibleOnly", fVisibleOnlyBox->Value() == B_CONTROL_ON);
		req.AddBool("selectionOnly", fSelectionOnlyBox->Value() == B_CONTROL_ON);
		fTarget.SendMessage(&req);
		Quit();
		return;
	}
	BWindow::MessageReceived(m);
}
