/*
	PreferencesWindow.cpp

	Vedi PreferencesWindow.h.

	Copyright (c) 2026 Andrea Bernardi. Licenza MIT (vedi LICENSE alla
	radice del repository).
*/

#include "PreferencesWindow.h"

#include <cstdlib>

#include <Box.h>
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <GridView.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <StringView.h>
#include <TabView.h>
#include <TextControl.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "PreferencesWindow"

static const uint32 kMsgApplyLocal = 'aplp';

// Scelte proposte per "numero di file recenti": stessi valori
// dell'equivalente in altre app Haiku (Tracker, WebPositive), piu' un
// valore alto per chi tiene molti documenti aperti in rotazione.
// MainWindow::kMaxRecentFilesLimit (15) e' il tetto degli slot
// riservati in gPrefs -- deve restare >= all'ultimo valore qui.
static const int kRecentChoices[] = { 3, 5, 10, 15 };

PreferencesWindow::PreferencesWindow(BMessenger target)
	:
	BWindow(BRect(180, 180, 460, 360), B_TRANSLATE("Preferenze"),
		B_FLOATING_WINDOW_LOOK, B_FLOATING_APP_WINDOW_FEEL,
		B_NOT_ZOOMABLE | B_NOT_RESIZABLE | B_AUTO_UPDATE_SIZE_LIMITS
			| B_ASYNCHRONOUS_CONTROLS),
	fTarget(target)
{
	fShowGridBox = new BCheckBox("showGrid", B_TRANSLATE("Mostra griglia"), NULL);

	BPopUpMenu* decimalMenu = new BPopUpMenu("decimal");
	decimalMenu->AddItem(new BMenuItem(B_TRANSLATE("Punto (.)"), NULL));
	decimalMenu->AddItem(new BMenuItem(B_TRANSLATE("Virgola (,)"), NULL));
	decimalMenu->ItemAt(0)->SetMarked(true);
	fDecimalField = new BMenuField("decimalField", B_TRANSLATE("Separatore decimale:"), decimalMenu);

	BPopUpMenu* listMenu = new BPopUpMenu("list");
	listMenu->AddItem(new BMenuItem(B_TRANSLATE("Punto e virgola (;)"), NULL));
	listMenu->AddItem(new BMenuItem(B_TRANSLATE("Virgola (,)"), NULL));
	listMenu->ItemAt(0)->SetMarked(true);
	fListField = new BMenuField("listField", B_TRANSLATE("Separatore di elenco:"), listMenu);

	// Separatore delle migliaia/simbolo di valuta: usati da
	// CContainer::GetCellResult (export CSV, elenco valori univoci del
	// filtro automatico -- vedi il commento in App::App()), non dalla
	// griglia a schermo (quella segue sempre il Locale Kit di Haiku,
	// indipendente da questa preferenza).
	BPopUpMenu* thousandMenu = new BPopUpMenu("thousand");
	thousandMenu->AddItem(new BMenuItem(B_TRANSLATE("Virgola (,)"), NULL));
	thousandMenu->AddItem(new BMenuItem(B_TRANSLATE("Punto (.)"), NULL));
	thousandMenu->AddItem(new BMenuItem(B_TRANSLATE("Spazio ( )"), NULL));
	thousandMenu->ItemAt(0)->SetMarked(true);
	fThousandField = new BMenuField("thousandField", B_TRANSLATE("Separatore delle migliaia:"),
		thousandMenu);

	fCurrencyField = new BTextControl("currencyField", B_TRANSLATE("Simbolo valuta:"), "$", NULL);

	// Generale: vista del foglio e interpretazione dei numeri digitati
	// nelle formule -- le tre preferenze originali di Fase 7, piu' le
	// due di esportazione/valuta aggiunte dopo.
	BTabView* tabView = new BTabView("prefsTabs", B_WIDTH_FROM_LABEL);
	tabView->SetExplicitMinSize(BSize(460, 275));
	tabView->SetExplicitMaxSize(BSize(460, 275));

	BPopUpMenu* recentMenu = new BPopUpMenu("recent");
	for (size_t i = 0; i < sizeof(kRecentChoices) / sizeof(kRecentChoices[0]); i++) {
		BString label; label << kRecentChoices[i];
		recentMenu->AddItem(new BMenuItem(label.String(), NULL));
	}
	recentMenu->ItemAt(1)->SetMarked(true);
	fRecentField = new BMenuField("recentField", B_TRANSLATE("File recenti da ricordare:"), recentMenu);

	fShowSplashBox = new BCheckBox("showSplash", B_TRANSLATE("Mostra lo splash screen all'avvio"), NULL);
	BPopUpMenu* langMenu = new BPopUpMenu("language");
	langMenu->AddItem(new BMenuItem(B_TRANSLATE("Sistema"), NULL));
	static const char* kLangNames[] = {"English","Polski","Italiano","Deutsch","Español","Français","Português","Русский","日本語","한국어","中文","العربية"};
	for (size_t i = 0; i < 12; i++) langMenu->AddItem(new BMenuItem(kLangNames[i], NULL));
	langMenu->ItemAt(0)->SetMarked(true);
	fLanguageField = new BMenuField("languageField", B_TRANSLATE("Lingua (al prossimo avvio):"), langMenu);
	fRestoreSessionBox = new BCheckBox("restoreSession", B_TRANSLATE("Riapri i file recenti all'avvio"), NULL);

	fAutoSaveBox = new BCheckBox("autoSave", B_TRANSLATE("Abilita il salvataggio automatico (backup)"), NULL);
	fAutoSaveIntervalField = new BTextControl("autoSaveInterval", B_TRANSLATE("Ogni quanti minuti:"), "5", NULL);
	fAutoSaveDirField = new BTextControl("autoSaveDir", B_TRANSLATE("Cartella backup (vuota = accanto al file):"), "", NULL);

	BGridView* tabGeneral = new BGridView(8, 5);
	tabGeneral->SetName(B_TRANSLATE("Generale"));
	BLayoutBuilder::Grid<>(tabGeneral, 8, 5)
		.SetInsets(12)
		.Add(fLanguageField->CreateLabelLayoutItem(), 0, 0)
		.Add(fLanguageField->CreateMenuBarLayoutItem(), 1, 0)
		.Add(fRecentField->CreateLabelLayoutItem(), 0, 1)
		.Add(fRecentField->CreateMenuBarLayoutItem(), 1, 1)
		.Add(fShowSplashBox, 0, 2, 2, 1)
		.Add(fRestoreSessionBox, 0, 3, 2, 1)
		.Add(fAutoSaveBox, 0, 4, 2, 1)
		.Add(fAutoSaveIntervalField->CreateLabelLayoutItem(), 0, 5)
		.Add(fAutoSaveIntervalField->CreateTextViewLayoutItem(), 1, 5)
		.Add(fAutoSaveDirField->CreateLabelLayoutItem(), 0, 6)
		.Add(fAutoSaveDirField->CreateTextViewLayoutItem(), 1, 6);
	tabView->AddTab(tabGeneral);

	BGridView* tabFormat = new BGridView(8, 6);
	tabFormat->SetName(B_TRANSLATE("Formato"));
	BLayoutBuilder::Grid<>(tabFormat, 8, 6)
		.SetInsets(12)
		.Add(fDecimalField->CreateLabelLayoutItem(), 0, 0)
		.Add(fDecimalField->CreateMenuBarLayoutItem(), 1, 0)
		.Add(fListField->CreateLabelLayoutItem(), 0, 1)
		.Add(fListField->CreateMenuBarLayoutItem(), 1, 1)
		.Add(fThousandField->CreateLabelLayoutItem(), 0, 2)
		.Add(fThousandField->CreateMenuBarLayoutItem(), 1, 2)
		.Add(fCurrencyField->CreateLabelLayoutItem(), 0, 3)
		.Add(fCurrencyField->CreateTextViewLayoutItem(), 1, 3)
		.AddGlue(0, 4);
	tabView->AddTab(tabFormat);

	fShowFormulasBox = new BCheckBox("showFormulas", B_TRANSLATE("Mostra formule nei fogli nuovi"), NULL);
	fStatAverageBox = new BCheckBox("statAverage", B_TRANSLATE("Media"), NULL);
	fStatCountBox = new BCheckBox("statCount", B_TRANSLATE("Conteggio"), NULL);
	fStatNumCountBox = new BCheckBox("statNumCount", B_TRANSLATE("Conteggio numerico"), NULL);
	fStatMinBox = new BCheckBox("statMin", B_TRANSLATE("Minimo"), NULL);
	fStatMaxBox = new BCheckBox("statMax", B_TRANSLATE("Massimo"), NULL);
	fStatSumBox = new BCheckBox("statSum", B_TRANSLATE("Somma"), NULL);

	BGroupView* tabViewPane = new BGroupView(B_VERTICAL, 8);
	tabViewPane->SetName(B_TRANSLATE("Vista"));
	BLayoutBuilder::Group<>(tabViewPane)
		.SetInsets(12)
		.Add(fShowGridBox)
		.Add(fShowFormulasBox)
		.AddStrut(6)
		.Add(new BStringView("statsHdr", B_TRANSLATE("Statistiche barra di stato:")))
		.AddGroup(B_HORIZONTAL, 24)
			.AddGroup(B_VERTICAL, 4).Add(fStatAverageBox).Add(fStatCountBox).Add(fStatNumCountBox).End()
			.AddGroup(B_VERTICAL, 4).Add(fStatMinBox).Add(fStatMaxBox).Add(fStatSumBox).End()
		.End()
		.AddGlue();
	tabView->AddTab(tabViewPane);

	BButton* applyButton = new BButton("apply", B_TRANSLATE("Applica"), new BMessage(kMsgApplyLocal));
	applyButton->SetTarget(this);
	applyButton->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 8)
		.SetInsets(10)
		.Add(tabView)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(applyButton)
		.End();
}

void PreferencesWindow::SetValues(bool showGrid, char decimalSep, char listSep,
	int maxRecentFiles, bool showSplash, char thousandSep, const char* currencySymbol,
	bool autoSaveEnabled, int autoSaveIntervalMinutes,
	bool showFormulasDefault, bool showAverage, bool showCount,
	bool showNumCount, bool showMin, bool showMax, bool showSum,
	const char* autoSaveDir, bool restoreSession, int language)
{
	fShowGridBox->SetValue(showGrid ? B_CONTROL_ON : B_CONTROL_OFF);
	fShowSplashBox->SetValue(showSplash ? B_CONTROL_ON : B_CONTROL_OFF);
	fAutoSaveBox->SetValue(autoSaveEnabled ? B_CONTROL_ON : B_CONTROL_OFF);
	BString intervalStr;
	intervalStr << autoSaveIntervalMinutes;
	fAutoSaveIntervalField->SetText(intervalStr.String());
	fAutoSaveDirField->SetText(autoSaveDir ? autoSaveDir : "");
	fShowFormulasBox->SetValue(showFormulasDefault ? B_CONTROL_ON : B_CONTROL_OFF);
	fStatAverageBox->SetValue(showAverage ? B_CONTROL_ON : B_CONTROL_OFF);
	fStatCountBox->SetValue(showCount ? B_CONTROL_ON : B_CONTROL_OFF);
	fStatNumCountBox->SetValue(showNumCount ? B_CONTROL_ON : B_CONTROL_OFF);
	fStatMinBox->SetValue(showMin ? B_CONTROL_ON : B_CONTROL_OFF);
	fStatMaxBox->SetValue(showMax ? B_CONTROL_ON : B_CONTROL_OFF);
	fStatSumBox->SetValue(showSum ? B_CONTROL_ON : B_CONTROL_OFF);
	fRestoreSessionBox->SetValue(restoreSession ? B_CONTROL_ON : B_CONTROL_OFF);
	if (language < 0 || language >= kLangCount)
		language = 0;
	fLanguageField->Menu()->ItemAt(language)->SetMarked(true);
	fDecimalField->Menu()->ItemAt(decimalSep == ',' ? 1 : 0)->SetMarked(true);
	fListField->Menu()->ItemAt(listSep == ',' ? 1 : 0)->SetMarked(true);
	int thousandIndex = thousandSep == '.' ? 1 : (thousandSep == ' ' ? 2 : 0);
	fThousandField->Menu()->ItemAt(thousandIndex)->SetMarked(true);
	fCurrencyField->SetText(currencySymbol);

	// Segna la scelta piu' vicina fra quelle proposte: se gPrefs
	// contiene un valore non elencato (es. modificato a mano nel file
	// di preferenze), non deve lasciare il menu senza nessuna voce
	// marcata.
	size_t count = sizeof(kRecentChoices) / sizeof(kRecentChoices[0]);
	size_t closest = 0;
	int bestDiff = -1;
	for (size_t i = 0; i < count; i++)
	{
		int diff = maxRecentFiles - kRecentChoices[i];
		if (diff < 0)
			diff = -diff;
		if (bestDiff < 0 || diff < bestDiff)
		{
			bestDiff = diff;
			closest = i;
		}
	}
	fRecentField->Menu()->ItemAt(closest)->SetMarked(true);
}

void PreferencesWindow::MessageReceived(BMessage* message)
{
	if (message->what == kMsgApplyLocal)
	{
		BMenuItem* markedDecimal = fDecimalField->Menu()->FindMarked();
		char decimalSep = (markedDecimal
			&& fDecimalField->Menu()->IndexOf(markedDecimal) == 1) ? ',' : '.';

		BMenuItem* markedList = fListField->Menu()->FindMarked();
		char listSep = (markedList
			&& fListField->Menu()->IndexOf(markedList) == 1) ? ',' : ';';

		BMenuItem* markedRecent = fRecentField->Menu()->FindMarked();
		int32 recentIndex = markedRecent
			? fRecentField->Menu()->IndexOf(markedRecent) : 1;
		int maxRecentFiles = kRecentChoices[1];
		if (recentIndex >= 0
			&& (size_t)recentIndex < sizeof(kRecentChoices) / sizeof(kRecentChoices[0]))
			maxRecentFiles = kRecentChoices[recentIndex];

		BMenuItem* markedThousand = fThousandField->Menu()->FindMarked();
		int32 thousandIndex = markedThousand
			? fThousandField->Menu()->IndexOf(markedThousand) : 0;
		char thousandSep = thousandIndex == 1 ? '.' : (thousandIndex == 2 ? ' ' : ',');

		BMenuItem* markedLang = fLanguageField->Menu()->FindMarked();
		int32 language = markedLang
			? fLanguageField->Menu()->IndexOf(markedLang) : 0;
		if (language < 0 || language >= kLangCount)
			language = 0;

		// Intervallo: qualunque testo non numerico o fuori dai limiti
		// sani (1-120 minuti, applicati di nuovo in
		// MainWindow::HandlePreferencesRequest) ricade su 5, il valore
		// predefinito -- mai un timer a zero/negativo o assurdamente
		// lungo per un refuso di battitura.
		int autoSaveInterval = atoi(fAutoSaveIntervalField->Text());
		if (autoSaveInterval < 1 || autoSaveInterval > 120)
			autoSaveInterval = 5;

		BMessage request(kMsgPreferencesRequest);
		request.AddBool("showGrid", fShowGridBox->Value() == B_CONTROL_ON);
		request.AddInt8("decimalSeparator", decimalSep);
		request.AddInt8("listSeparator", listSep);
		request.AddInt32("maxRecentFiles", maxRecentFiles);
		request.AddBool("showSplash", fShowSplashBox->Value() == B_CONTROL_ON);
		request.AddInt8("thousandSeparator", thousandSep);
		request.AddString("currencySymbol", fCurrencyField->Text());
		request.AddBool("autoSaveEnabled", fAutoSaveBox->Value() == B_CONTROL_ON);
		request.AddInt32("autoSaveInterval", autoSaveInterval);
		request.AddBool("showFormulasDefault", fShowFormulasBox->Value() == B_CONTROL_ON);
		request.AddBool("showAverage", fStatAverageBox->Value() == B_CONTROL_ON);
		request.AddBool("showCount", fStatCountBox->Value() == B_CONTROL_ON);
		request.AddBool("showNumCount", fStatNumCountBox->Value() == B_CONTROL_ON);
		request.AddBool("showMin", fStatMinBox->Value() == B_CONTROL_ON);
		request.AddBool("showMax", fStatMaxBox->Value() == B_CONTROL_ON);
		request.AddBool("showSum", fStatSumBox->Value() == B_CONTROL_ON);
		request.AddString("autoSaveDir", fAutoSaveDirField->Text());
		request.AddBool("restoreSession", fRestoreSessionBox->Value() == B_CONTROL_ON);
		request.AddInt32("language", language);
		fTarget.SendMessage(&request);
		Hide();
		return;
	}

	BWindow::MessageReceived(message);
}

bool PreferencesWindow::QuitRequested()
{
	// Stessa regola di FindWindow: resta nascosta e riusabile.
	Hide();
	return false;
}
