/*
	App.cpp

	Vedi App.h.

	Copyright (c) 2026 Andrea Bernardi. Licenza MIT (vedi LICENSE alla
	radice del repository).
*/

#include "App.h"
#include "MainWindow.h"
#include "SplashWindow.h"

#include <Catalog.h>
#include <Entry.h>
#include <LocaleRoster.h>
#include <MessageRunner.h>
#include <Mime.h>
#include <Path.h>
#include <Roster.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

#include "FileTypeIcons.h"
#include "FunctionUtils.h"
#include "Globals.h"
#include "MyError.h"
#include "Preferences.h"
#include "ResourceManager.h"

static const char* kAppSignature = "application/x-vnd.BeQuattro-BeQuattro";

static const uint32 kMsgShowMainWindow = 'shmw';
// Quanto restare sullo splash prima che compaia la MainWindow (chiesto
// dall'utente): lo splash stesso resta a schermo piu' a lungo di
// cosi' (AtomGLView::kVisibleDuration + kFadeOutDuration, 5s) e
// continua la propria animazione/dissolvenza per conto suo, la
// MainWindow compare sotto di lui a meta' di quella durata.
static const bigtime_t kSplashDelay = 3000000; // 3s

// Stessi tipi elencati nella risorsa file_types di BeQuattro.rdef (che
// serve solo a farli comparire nella lista "Apri con..." di Tracker):
// qui si decide invece se diventare l'applicazione preferita, cioe'
// quella scelta automaticamente al doppio clic.
static const char* kSupportedTypes[] = {
	"application/x-vnd.atomo-sheet-data", // .ascd nativo
	"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet", // .xlsx
	"application/vnd.ms-excel.sheet.macroenabled.12", // .xlsm
	"application/vnd.ms-excel", // .xls
	"application/vnd.oasis.opendocument.spreadsheet", // .ods
	"text/csv",
	NULL
};

// Icona per tipo MIME (Fase 29, ultima voce del backlog v3.0
// "Consolidation": icone HVIF distinte per tipo di file in Tracker,
// vedi FileTypeIcons.h), stesso ordine/stessa lunghezza di
// kSupportedTypes sopra -- un array parallelo invece di una struct
// combinata per non dover toccare kSupportedTypes, gia' usato altrove
// (BeQuattro.rdef elenca la stessa lista separatamente). .xlsx e .xlsm
// condividono l'icona generica con .xls: il catalogo HVIF scaricato
// (il set ufficiale Haiku, vedi FileTypeIcons.h) non ha un'icona
// "Excel" dedicata, essendo un formato proprietario Microsoft --
// limite noto, non un'omissione silenziosa.
static const IconData* kSupportedTypeIcons[] = {
	&kFileTypeIconAscd,     // .ascd nativo
	&kFileTypeIconGeneric,  // .xlsx
	&kFileTypeIconGeneric,  // .xlsm
	&kFileTypeIconGeneric,  // .xls
	&kFileTypeIconOds,      // .ods
	&kFileTypeIconCsv,      // .csv
};

App::App()
	:
	BApplication(kAppSignature),
	fSplashWindow(NULL),
	fShowMainWindowTimer(NULL)
{
	// gPrefs (Preferences.h) e' dichiarata nel motore ma non era mai
	// stata istanziata da nessuna parte della UI moderna -- restava
	// sempre NULL (bug scoperto in Fase 7 implementando la finestra
	// Preferenze). ReadPrefFile() lancia se il file non esiste ancora
	// (prima esecuzione, mai salvata nessuna preferenza): non e' un
	// errore, si parte semplicemente dai valori predefiniti di
	// ciascuna GetPref*() (gia' gestito da CPreferences stessa).
	gPrefs = new CPreferences("BeQuattro_prefs");
	try
	{
		gPrefs->ReadPrefFile();
	}
	catch (CErr&)
	{
	}

	gDecimalPoint = gPrefs->GetPrefString("decimalSeparator", ".")[0];
	gListSeparator = gPrefs->GetPrefString("listSeparator", ";")[0];

	// gThousandSeparator/gCurrencySymbol (Globals.h/Formatter.cpp): come
	// sopra, mai lette da gPrefs prima d'ora -- restavano ai valori
	// scritti a mano in EngineGlobals.cpp/Formatter.cpp (bug scoperto
	// implementando la preferenza "Simbolo valuta"). Usate da
	// CContainer::GetCellResult (export CSV, elenco valori univoci del
	// filtro automatico), non dalla griglia a schermo (quella segue il
	// Locale Kit di Haiku via SheetView::fNumberFormat, indipendente da
	// questa preferenza per design -- coerente con le altre app native).
	gThousandSeparator = gPrefs->GetPrefString("thousandSeparator", ",")[0];
	// 32: stessa dimensione di gCurrencySymbol[32] in Formatter.cpp --
	// Globals.h dichiara l'array senza dimensione ("extern char
	// gCurrencySymbol[];"), quindi sizeof() non e' utilizzabile qui.
	strlcpy(gCurrencySymbol, gPrefs->GetPrefString("currencySymbol", gCurrencySymbol), 32);

	// Lingua interfaccia (finestra Preferenze, 0 = sistema): applicata
	// qui, prima che qualunque catalogo venga usato -- il Locale Kit
	// legge LANGUAGE all'avvio. Ha effetto dal prossimo avvio per le
	// finestre gia' aperte in questa sessione (i cataloghi si caricano
	// all'apertura), quindi la preferenza dice "al prossimo avvio".
	// "it" usa le stringhe sorgente (l'italiano non ha un .catkeys).
	int language = gPrefs->GetPrefInt("language", 0);
	static const char* kLangCodes[] = {
		NULL, "en", "pl", "it", "de", "es", "fr", "pt", "ru", "ja", "ko", "zh", "ar"
	};
	if (language < 0 || language >= 13) language = 0;
	app_info langAppInfo;
	if (GetAppInfo(&langAppInfo) == B_OK && B_CATALOG != NULL) {
		bool loaded = false;
		if (language > 0) {
			loaded = (B_CATALOG->SetTo(langAppInfo.ref, kLangCodes[language]) == B_OK);
		} else {
			BMessage sysLangs;
			if (BLocaleRoster::Default()->GetPreferredLanguages(&sysLangs) == B_OK) {
				const char* code = NULL;
				for (int32 i = 0; sysLangs.FindString("language", i, &code) == B_OK; i++) {
					char sc[8]; strlcpy(sc, code, sizeof(sc));
					char* sep = strpbrk(sc, "_-"); if (sep) *sep = '\0';
					if (B_CATALOG->SetTo(langAppInfo.ref, sc) == B_OK) { loaded = true; break; }
				}
			}
		}
		if (!loaded) B_CATALOG->SetTo(langAppInfo.ref, "en");
	}
}

App::~App()
{
	delete fShowMainWindowTimer;
}

bool App::QuitRequested()
{
	int savedSlots = 0;
	for (int32 i = 0; i < CountWindows(); i++) {
		MainWindow* mw = dynamic_cast<MainWindow*>(WindowAt(i));
		if (mw && mw->Lock()) {
			bool ok = mw->QuitRequested();
			if (ok && mw->ScriptedGetFilePath().Length() > 0)
				mw->SaveSessionState(savedSlots++);
			mw->Unlock();
			if (!ok) return false;
		}
	}
	if (gPrefs) {
		gPrefs->SetPrefInt("sessionCount", savedSlots);
		try { gPrefs->WritePrefFile(); } catch (...) {}
	}
	while (CountWindows() > 0) {
		BWindow* win = WindowAt(0);
		if (win && win->Lock())
			win->Quit();
		else
			break;
	}
	return true;
}

void App::ReadyToRun()
{
	// Le formule con funzioni con nome (SUM, IF, ecc. -- vedi
	// engine/resources/funcs_by_nr.r) hanno bisogno che l'engine
	// carichi la tabella delle funzioni da una risorsa 'Func' legata
	// al binario in esecuzione: senza questa chiamata ogni nome di
	// funzione viene trattato come identificatore sconosciuto (vedi
	// docs/ENGINE_API.md). gAppName serve anche a LoadPlugIns() per
	// cercare add-on opzionali in Functions/ accanto al binario. Un
	// fallimento qui (binario senza risorse, percorso inatteso) non
	// deve impedire l'avvio dell'app: si degrada allo stesso
	// comportamento di prima (nessuna funzione con nome disponibile).
	app_info info;
	if (GetAppInfo(&info) == B_OK) {
		BPath path(&info.ref);
		if (path.InitCheck() == B_OK) {
			gAppName = path;
			gResourceManager.SetTo(&path);
			try {
				InitFunctions();
			} catch (CErr& e) {
				fprintf(stderr,
					"BeQuattro: impossibile caricare la tabella delle "
					"funzioni con nome: %s\n", (char*)e);
			}
		}
	}

	RegisterFileTypes();

	// Preferenza "Mostra lo splash screen all'avvio" (finestra
	// Preferenze, sezione Avvio): se disattivata, si salta sia lo
	// splash sia l'attesa di kSplashDelay -- chi lo disabilita lo fa
	// apposta per un avvio piu' rapido, aspettare comunque non avrebbe
	// senso.
	bool showSplash = gPrefs ? (gPrefs->GetPrefInt("showSplash", 0) != 0) : true;
	if (showSplash)
	{
		fSplashWindow = new SplashWindow();
		fSplashWindow->Show();

		// La MainWindow compare solo dopo kSplashDelay (vedi
		// MessageReceived/ShowMainWindowIfNeeded) -- MA se un file era
		// gia' pronto all'avvio (RefsReceived puo' arrivare prima o dopo
		// ReadyToRun, ordine non garantito, comportamento standard di
		// BApplication), quella finestra puo' comparire prima del timer:
		// ShowMainWindowIfNeeded() lo gestisce comunque, vedi il
		// commento li'.
		BMessage msg(kMsgShowMainWindow);
		fShowMainWindowTimer = new BMessageRunner(BMessenger(this), &msg, kSplashDelay, 1);
	}
	else
	{
		ShowMainWindowIfNeeded();
	}
}

void App::MessageReceived(BMessage* message)
{
	if (message->what == kMsgShowMainWindow)
	{
		ShowMainWindowIfNeeded();
		return;
	}

	BApplication::MessageReceived(message);
}

void App::ShowMainWindowIfNeeded()
{
	// Si cerca esplicitamente una MainWindow (non CountWindows() puro)
	// perche' lo SplashWindow e' gia' una finestra dell'app ma non va
	// mai scambiato per quella -- e RefsReceived puo' averne gia'
	// creata una nel frattempo (vedi il commento in ReadyToRun).
	bool hasMainWindow = false;
	for (int32 i = 0; i < CountWindows(); i++)
	{
		if (dynamic_cast<MainWindow*>(WindowAt(i)))
		{
			hasMainWindow = true;
			break;
		}
	}
	if (!hasMainWindow)
	{
		// Ripristino sessione (finestra Preferenze): a lancio pulito
		// (nessun file da Tracker/riga di comando, che arrivano per
		// altra via e riusano le finestre vergini via
		// FindReusableWindow) riapre i file recenti ancora esistenti,
		// uno per finestra. Se non ce ne sono, una sola finestra vuota
		// come prima.
		int restored = 0;
		if (gPrefs && gPrefs->GetPrefInt("restoreSession", 0) != 0)
			restored = RestoreSession();
		if (restored <= 0)
		{
			MainWindow* window = new MainWindow();
			window->Show();
		}
	}

	// Show()/l'attivazione della MainWindow appena sopra la porta
	// davanti allo splash (B_NORMAL_WINDOW_FEEL per entrambe, vedi il
	// commento in SplashWindow.cpp sul perche' non e' B_FLOATING_APP_
	// WINDOW_FEEL): riattivare lo splash qui lo rimette in primo piano,
	// dove resta finche' non si chiude da solo (AtomGLView::_Tick()) --
	// ancora vivo di sicuro a questo punto, la sua durata totale (5s)
	// e' piu' lunga di kSplashDelay (3s).
	if (fSplashWindow)
		fSplashWindow->Activate();
}

int App::RestoreSession()
{
	if (!gPrefs) return 0;
	int cnt = gPrefs->GetPrefInt("sessionCount", -1);
	if (cnt == 0) return 0;
	int limit = (cnt > 0) ? std::min(cnt, 15) : 1;
	int opened = 0;
	MainWindow* reusable = NULL;
	for (int i = 0; i < limit; i++) {
		char kPath[32], kSh[32], kCol[32], kRow[32], kZoom[32];
		snprintf(kPath, sizeof(kPath), cnt > 0 ? "sessionFile%d" : "recentFile%d", i);
		BString path(gPrefs->GetPrefString(kPath, ""));
		if (path.Length() == 0) continue;
		BEntry entry(path.String(), true);
		if (!entry.Exists()) continue;
		entry_ref ref;
		if (entry.GetRef(&ref) != B_OK) continue;
		MainWindow* win = reusable ? reusable : new MainWindow();
		if (reusable) reusable = NULL; else win->Show();
		if (cnt > 0) {
			snprintf(kSh, sizeof(kSh), "sessionSheet%d", i);
			snprintf(kCol, sizeof(kCol), "sessionSelCol%d", i);
			snprintf(kRow, sizeof(kRow), "sessionSelRow%d", i);
			snprintf(kZoom, sizeof(kZoom), "sessionZoom%d", i);
			BMessage stMsg('rsvw');
			stMsg.AddInt32("sheet", gPrefs->GetPrefInt(kSh, 0));
			stMsg.AddInt32("selCol", gPrefs->GetPrefInt(kCol, 1));
			stMsg.AddInt32("selRow", gPrefs->GetPrefInt(kRow, 1));
			stMsg.AddInt32("zoom", gPrefs->GetPrefInt(kZoom, 100));
			win->PostMessage(&stMsg);
		}
		BMessage oneRef(B_REFS_RECEIVED); oneRef.AddRef("refs", &ref);
		win->PostMessage(&oneRef);
		opened++;
	}
	return opened;
}

void App::RegisterFileTypes()
{
	for (int i = 0; kSupportedTypes[i]; i++)
	{
		BMimeType type(kSupportedTypes[i]);
		if (type.InitCheck() != B_OK)
			continue;

		// Installa il tipo nel database MIME se non c'e' gia' (un
		// pacchetto XLSX/ODS/CSV aperto per la prima volta su questo
		// sistema potrebbe non averlo ancora): senza questo passo
		// SetPreferredApp sotto fallirebbe silenziosamente su un tipo
		// sconosciuto al database.
		if (!type.IsInstalled())
			type.Install();

		char preferred[B_MIME_TYPE_LENGTH];
		// GetPreferredApp fallisce (o restituisce una stringa vuota)
		// se il tipo non ha ancora nessuna applicazione preferita:
		// solo in quel caso si imposta BeQuattro, senza mai scavalcare
		// una scelta gia' fatta dall'utente o da un'altra
		// applicazione installata.
		if (type.GetPreferredApp(preferred) != B_OK || preferred[0] == 0)
			type.SetPreferredApp(kAppSignature);

		// Icona per tipo di file (Fase 29): stesso principio "non
		// scavalcare mai una scelta gia' fatta" di SetPreferredApp
		// sopra -- un'icona gia' presente (magari impostata da
		// un'altra applicazione, es. LibreOffice, o dall'utente a
		// mano) resta quella che c'era. Niente HasIcon() nell'API di
		// Haiku: GetIcon(uint8**, size_t*) e' l'unico modo per
		// scoprirlo, B_OK solo se un'icona vettoriale esiste gia' --
		// il buffer restituito va liberato subito, serve solo per il
		// controllo, non per il contenuto.
		const IconData* icon = kSupportedTypeIcons[i];
		if (icon && icon->bytes)
		{
			uint8* existing = NULL;
			size_t existingSize = 0;
			if (type.GetIcon(&existing, &existingSize) != B_OK)
				type.SetIcon(icon->bytes, icon->length);
			else
				free(existing);
		}
	}
} // App::RegisterFileTypes

// Corpo comune a RefsReceived e ArgvReceived sotto: inoltra UN
// entry_ref alla finestra scelta (nuova o riusata) esattamente allo
// stesso modo, qualunque sia la provenienza del file (Tracker, riga di
// comando). BApplication e BWindow girano su thread (BLooper) distinti:
// non si puo' toccare direttamente le BView di una finestra da qui
// senza il suo lock. Si inoltra invece un B_REFS_RECEIVED alla finestra
// scelta: MainWindow::MessageReceived gestisce gia' quel messaggio
// chiamando OpenFileAsync sul thread corretto, con il lock preso
// automaticamente dal message loop.
//
// "*reusable" viene azzerato dopo il primo uso: PostMessage e'
// asincrono, quindi lo stato della finestra (fDocumentName) non si
// aggiorna subito -- se arrivano piu' file in un colpo solo (piu' ref
// da Tracker, o piu' argomenti da riga di comando), i successivi devono
// sempre aprire finestre nuove, non ricontrollare la stessa finestra
// vergine gia' assegnata al primo file. Una finestra con un documento
// gia' aperto (anche solo aperto e mai modificato) non va MAI
// rimpiazzata da un file successivo.
void App::OpenOneRef(const entry_ref& ref, MainWindow** reusable)
{
	BMessage oneRef(B_REFS_RECEIVED);
	oneRef.AddRef("refs", &ref);

	MainWindow* target = *reusable;
	if (target)
		*reusable = NULL;
	else
	{
		target = new MainWindow();
		target->Show();
	}
	target->PostMessage(&oneRef);
}

void App::RefsReceived(BMessage* message)
{
	MainWindow* reusable = FindReusableWindow();

	entry_ref ref;
	for (int32 i = 0; message->FindRef("refs", i, &ref) == B_OK; i++)
		OpenOneRef(ref, &reusable);
}

// "atomo123 file.xlsx" da riga di comando non apriva il file: nessun
// override di ArgvReceived esisteva affatto, un percorso passato cosi'
// veniva semplicemente ignorato (si apriva un documento nuovo vuoto).
// argv[0] e' il percorso dell'eseguibile stesso (come in ogni
// programma C), MAI un file da aprire -- si parte da argv[1]. Un
// argomento che non esiste o non e' un percorso valido (es.
// un'opzione futura tipo "--foo") viene silenziosamente ignorato, non
// tratta come un errore fatale: stesso principio permissivo gia' usato
// per un file .xls/.xlsx senza un translator adatto installato.
void App::ArgvReceived(int32 argc, char** argv)
{
	MainWindow* reusable = FindReusableWindow();

	for (int32 i = 1; i < argc; i++)
	{
		BEntry entry(argv[i], true); // true = risolve i link simbolici
		entry_ref ref;
		if (entry.Exists() && entry.GetRef(&ref) == B_OK)
			OpenOneRef(ref, &reusable);
	}
}

MainWindow* App::FindReusableWindow() const
{
	for (int32 i = 0; i < CountWindows(); i++)
	{
		MainWindow* window = dynamic_cast<MainWindow*>(WindowAt(i));
		if (window && window->IsUntouched())
			return window;
	}
	return NULL;
}

// tests/test_multiwindow.cpp compila una seconda copia di questo file
// (con ATOMO123_TEST_BUILD definita, vedi Makefile) per esercitare la
// vera App::RefsReceived con il proprio main() di test: senza questa
// esclusione i due main() confliggerebbero al link.
#ifndef ATOMO123_TEST_BUILD
int main()
{
	// Disattiva la cache su disco degli shader di Mesa (llvmpipe, il
	// renderer software usato da AtomGLView per l'animazione di stelle
	// dello splash screen su questo hardware/ambiente Haiku): un crash
	// reale e riproducibile ("Mesa cache keys mismatch!", asserzione
	// fallita dentro disk_cache_load_item/lp_disk_cache_find_shader,
	// due .report identici) capitava proprio disegnando quell'animazione
	// -- un bug della cache di Mesa stessa (voci corrotte o una corsa fra
	// piu' processi che scrivono nella stessa cartella cache), non del
	// codice di BeQuattro. Va impostata PRIMA che qualunque contesto GL
	// venga creato (quindi qui, in cima a main(), prima ancora di
	// costruire "app"): sia il nome storico (MESA_GLSL_CACHE_DISABLE)
	// sia quello attuale (MESA_SHADER_CACHE_DISABLE) per coprire
	// qualunque versione di Mesa sia installata.
	setenv("MESA_GLSL_CACHE_DISABLE", "true", 1);
	setenv("MESA_SHADER_CACHE_DISABLE", "true", 1);

	App app;
	app.Run();

	// _exit(), non "return 0": un bug pre-esistente del Locale Kit di
	// Haiku (non del codice di BeQuattro, confermato riproducendolo
	// anche con una build di settimane fa) manda in crash
	// BPrivate::DefaultCatalog::~DefaultCatalog() -- chiamato dai
	// distruttori statici C++ che "return 0" innescherebbe tramite
	// __cxa_finalize/exit() -- ogni volta che il processo termina, con
	// un "General protection fault" che genera un report di crash su
	// ogni singola chiusura. _exit() salta quel giro di distruttori
	// statici del tutto (il sistema operativo recupera comunque tutta
	// la memoria del processo alla sua terminazione): nessuna perdita
	// di dati, dato che salvataggio file e preferenze avvengono gia'
	// esplicitamente PRIMA di questo punto (BFile diretto, mai
	// rimandato a un distruttore), non e' qualcosa da cui questo salto
	// dipenda.
	_exit(0);
}
#endif
