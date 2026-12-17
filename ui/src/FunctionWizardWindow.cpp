#include <ScrollBar.h>
#include "Utils.h"
#include "FunctionUtils.h"
#include <algorithm>
#include <vector>
#include "FunctionWizardWindow.h"
#include <Button.h>
#include <Catalog.h>
#include <Font.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <ScrollView.h>
#include <StringItem.h>
#include <StringView.h>
#include <TextControl.h>
#include <cstring>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "FunctionWizardWindow"

static const uint32 kMsgFilterChanged = 'fwfl';
static const uint32 kMsgFuncSelected = 'fwsl';
static const uint32 kMsgInsertClicked = 'fwin';

struct FuncCatalogEntry {
	const char* name;
	int cat; // 1=Math, 2=Stat, 3=Logic, 4=Text, 5=Date, 6=Lookup, 7=Fin, 8=Info
	const char* sig;
	const char* argsDefault;
	const char* desc;
};

static const FuncCatalogEntry kFuncCatalog[] = {
	{"SUM", 1, "SUM(number1; number2; ...)", "A1:A10", "Dodaje wszystkie liczby w zakresie komórek."},
	{"SUMIF", 1, "SUMIF(range; criteria; [sum_range])", "A1:A10; \">0\"", "Sumuje komórki spełniające podane kryterium."},
	{"SUMIFS", 1, "SUMIFS(sum_range; criteria_range1; criteria1; ...)", "C1:C10; A1:A10; \"Tak\"", "Sumuje komórki spełniające wiele kryteriów."},
	{"ROUND", 1, "ROUND(number; num_digits)", "A1; 2", "Zaokrągla liczbę do określonej liczby miejsc po przecinku."},
	{"MROUND", 1, "MROUND(number; multiple)", "A1; 5", "Zaokrągla liczbę do najbliższej wielokrotności."},
	{"RANDBETWEEN", 1, "RANDBETWEEN(bottom; top)", "1; 100", "Zwraca losową liczbę całkowitą z podanego przedziału."},
	{"FACT", 1, "FACT(number)", "5", "Zwraca silnię liczby nieujemnej (n!)."},
	{"SQRT", 1, "SQRT(number)", "A1", "Zwraca pierwiastek kwadratowy liczby."},
	{"POWER", 1, "POWER(number; power)", "A1; 2", "Podnosi liczbę do podanej potęgi."},
	{"AVERAGE", 2, "AVERAGE(number1; number2; ...)", "A1:A10", "Oblicza średnią arytmetyczną argumentów."},
	{"AVERAGEIF", 2, "AVERAGEIF(range; criteria; [average_range])", "A1:A10; \">0\"", "Oblicza średnią komórek spełniających kryterium."},
	{"AVERAGEIFS", 2, "AVERAGEIFS(avg_range; criteria_range1; criteria1; ...)", "C1:C10; A1:A10; \"A\"", "Oblicza średnią komórek spełniających wiele kryteriów."},
	{"COUNT", 2, "COUNT(value1; value2; ...)", "A1:A10", "Zlicza komórki zawierające liczby."},
	{"COUNTA", 2, "COUNTA(value1; value2; ...)", "A1:A10", "Zlicza wszystkie niepuste komórki w zakresie."},
	{"COUNTBLANK", 2, "COUNTBLANK(range)", "A1:A10", "Zlicza puste komórki w podanym zakresie."},
	{"COUNTIF", 2, "COUNTIF(range; criteria)", "A1:A10; \">10\"", "Zlicza komórki spełniające podane kryterium."},
	{"COUNTIFS", 2, "COUNTIFS(criteria_range1; criteria1; ...)", "A1:A10; \">0\"", "Zlicza komórki spełniające wiele kryteriów."},
	{"MIN", 2, "MIN(number1; number2; ...)", "A1:A10", "Zwraca najmniejszą wartość ze zbioru."},
	{"MAX", 2, "MAX(number1; number2; ...)", "A1:A10", "Zwraca największą wartość ze zbioru."},
	{"STDEV", 2, "STDEV(number1; number2; ...)", "A1:A10", "Szacuje odchylenie standardowe na podstawie próbki."},
	{"IF", 3, "IF(logical_test; value_if_true; [value_if_false])", "A1>0; \"Tak\"; \"Nie\"", "Sprawdza warunek logiczny i zwraca jedną z dwóch wartości."},
	{"IFS", 3, "IFS(test1; value1; [test2; value2]; ...)", "A1>90; \"A\"; A1>70; \"B\"", "Sprawdza wiele warunków po kolei i zwraca pierwszy spełniony."},
	{"IFERROR", 3, "IFERROR(value; value_if_error)", "A1/B1; 0", "Zwraca wartość zastępczą, gdy formuła zwraca błąd."},
	{"AND", 3, "AND(logical1; logical2; ...)", "A1>0; B1>0", "Zwraca PRAWDA, jeśli wszystkie argumenty są prawdziwe."},
	{"OR", 3, "OR(logical1; logical2; ...)", "A1>0; B1>0", "Zwraca PRAWDA, jeśli dowolny argument jest prawdziwy."},
	{"CONCAT", 4, "CONCAT(text1; text2; ...)", "A1; \" \"; B1", "Łączy kilka ciągów tekstowych w jeden."},
	{"TEXTJOIN", 4, "TEXTJOIN(delimiter; ignore_empty; text1; ...)", "\"; \"; TRUE; A1:A5", "Łączy teksty z zakresu z użyciem separatora."},
	{"LEFT", 4, "LEFT(text; [num_chars])", "A1; 3", "Zwraca określoną liczbę znaków od początku tekstu."},
	{"RIGHT", 4, "RIGHT(text; [num_chars])", "A1; 3", "Zwraca określoną liczbę znaków od końca tekstu."},
	{"MID", 4, "MID(text; start_num; num_chars)", "A1; 2; 4", "Wyciąga fragment tekstu ze środka."},
	{"LEN", 4, "LEN(text)", "A1", "Zwraca długość ciągu tekstowego (liczbę znaków)."},
	{"TODAY", 5, "TODAY()", "", "Zwraca bieżącą datę systemową."},
	{"NOW", 5, "NOW()", "", "Zwraca bieżącą datę i godzinę."},
	{"DATE", 5, "DATE(year; month; day)", "2026; 12; 15", "Tworzy datę z roku, miesiąca i dnia."},
	{"WEEKNUM", 5, "WEEKNUM(date; [return_type])", "TODAY(); 21", "Zwraca numer tygodnia w roku (21 = ISO-8601)."},
	{"WEEKDAY", 5, "WEEKDAY(date)", "TODAY()", "Zwraca dzień tygodnia dla podanej daty."},
	{"VLOOKUP", 6, "VLOOKUP(lookup_value; table_array; col_index; [range_lookup])", "A1; B1:D10; 2; FALSE", "Wyszukuje wartość w pierwszej kolumnie tabeli."},
	{"XLOOKUP", 6, "XLOOKUP(lookup_value; lookup_array; return_array; [if_not_found])", "A1; B1:B10; C1:C10; \"Brak\"", "Nowoczesne wyszukiwanie w dowolnej kolumnie lub wierszu."},
	{"INDEX", 6, "INDEX(array; row_num; [column_num])", "A1:C10; 2; 3", "Zwraca wartość z tabeli na przecięciu wiersza i kolumny."},
	{"MATCH", 6, "MATCH(lookup_value; lookup_array; [match_type])", "A1; B1:B10; 0", "Zwraca pozycję elementu w zakresie."},
	{"PMT", 7, "PMT(rate; nper; pv)", "0.05/12; 60; 10000", "Oblicza stałą ratę kredytu lub pożyczki."},
	{"FV", 7, "FV(rate; nper; pmt; [pv])", "0.04/12; 12; -500", "Oblicza przyszłą wartość inwestycji."},
	{"NPV", 7, "NPV(rate; value1; [value2]; ...)", "0.08; B1:B5", "Oblicza wartość bieżącą netto przepływów pieniężnych."},
	{"ISNUMBER", 8, "ISNUMBER(value)", "A1", "Sprawdza, czy komórka zawiera liczbę."},
	{"ISBLANK", 8, "ISBLANK(value)", "A1", "Sprawdza, czy komórka jest pusta."}
};


struct FullFuncEntry {
	BString name;
	int cat;
	BString sig;
	BString argsDefault;
	BString desc;
};

static std::vector<FullFuncEntry> sFullCatalog;

static int GuessFuncCategory(const BString& n) {
	if (n.StartsWith("IS") || n == "TYPE" || n == "N" || n == "NA" || n == "ERROR.TYPE" || n == "CELL" || n == "INFO") return 8;
	if (n.StartsWith("FIN") || n == "PMT" || n == "FV" || n == "PV" || n == "NPV" || n == "IRR" || n == "XIRR" || n == "XNPV"
		|| n == "RATE" || n == "NPER" || n == "IPMT" || n == "PPMT" || n == "SLN" || n == "SYD" || n == "DB" || n == "DDB" || n == "EFFECT" || n == "NOMINAL") return 7;
	if (n.FindFirst("LOOKUP") >= 0 || n == "INDEX" || n == "MATCH" || n == "XMATCH" || n == "CHOOSE" || n == "OFFSET"
		|| n == "INDIRECT" || n == "ROW" || n == "ROWS" || n == "COLUMN" || n == "COLUMNS" || n == "ADDRESS" || n == "TRANSPOSE" || n == "FILTER" || n == "UNIQUE" || n == "SORT") return 6;
	if (n.FindFirst("DATE") >= 0 || n.FindFirst("TIME") >= 0 || n.FindFirst("DAY") >= 0 || n.FindFirst("MONTH") >= 0
		|| n.FindFirst("YEAR") >= 0 || n.FindFirst("WEEK") >= 0 || n == "TODAY" || n == "NOW" || n == "HOUR" || n == "MINUTE" || n == "SECOND" || n == "EOMONTH" || n == "EDATE") return 5;
	if (n.FindFirst("TEXT") >= 0 || n.FindFirst("CHAR") >= 0 || n.FindFirst("CODE") >= 0 || n == "LEFT" || n == "RIGHT"
		|| n == "MID" || n == "LEN" || n == "TRIM" || n == "CLEAN" || n == "LOWER" || n == "UPPER" || n == "PROPER"
		|| n == "CONCAT" || n == "CONCATENATE" || n == "FIND" || n == "SEARCH" || n == "REPLACE" || n == "SUBSTITUTE" || n == "REPT" || n == "VALUE" || n == "EXACT") return 4;
	if (n == "IF" || n == "IFS" || n == "IFERROR" || n == "IFNA" || n == "AND" || n == "OR" || n == "NOT" || n == "XOR" || n == "TRUE" || n == "FALSE" || n == "SWITCH") return 3;
	if (n.FindFirst("AVERAGE") >= 0 || n.FindFirst("COUNT") >= 0 || n.FindFirst("STDEV") >= 0 || n.FindFirst("VAR") >= 0
		|| n.FindFirst("NORM") >= 0 || n.FindFirst("DIST") >= 0 || n.FindFirst("INV") >= 0 || n.FindFirst("PROB") >= 0
		|| n.FindFirst("TEST") >= 0 || n.FindFirst("RANK") >= 0 || n.FindFirst("PERCENT") >= 0 || n.FindFirst("QUARTILE") >= 0
		|| n == "MIN" || n == "MAX" || n == "MINIFS" || n == "MAXIFS" || n == "MEDIAN" || n == "MODE" || n == "LARGE" || n == "SMALL"
		|| n == "CORREL" || n == "COVAR" || n == "SLOPE" || n == "INTERCEPT" || n == "RSQ" || n == "FORECAST" || n == "TREND" || n == "GEOMEAN" || n == "HARMEAN") return 2;
	return 1;
}

static const char* kAllEngineFuncNames[] = {
	"ABS", "ACOS", "ACOSH", "ACOT", "ACOTH", "ADDRESS", "AND", "ANNUITY",
	"ARABIC", "ARRAYTOTEXT", "ASIN", "ASINH", "ATAN", "ATAN2", "ATANH", "AVEDEV",
	"AVERAGE", "AVERAGEIF", "AVERAGEIFS", "BAHTTEXT", "BASE", "BIN2DEC", "BIN2HEX", "BINOM.DIST",
	"BITAND", "BITLSHIFT", "BITOR", "BITRSHIFT", "BITXOR", "CEILING", "CEILING.MATH", "CEILING.PRECISE",
	"CELL", "CHAR", "CHIDIST", "CHISQ.DIST", "CHISQ.DIST.RT", "CHOOSE", "CODE", "COLUMN",
	"COLUMNS", "COMBIN", "COMPOUND", "CONCAT", "CONCATENATE", "CONFIDENCE", "CONFIDENCE.NORM", "CORREL",
	"COS", "COSH", "COT", "COTH", "COUNT", "COUNTA", "COUNTBLANK", "COUNTIF",
	"COUNTIFS", "COVAR", "COVARIANCE.P", "COVARIANCE.S", "CSC", "CSCH", "CUMIPMT", "CUMPRINC",
	"DATE", "DATEDIF", "DAY", "DAYS", "DAYS360", "DB", "DDB", "DEC2BIN",
	"DEC2HEX", "DEC2OCT", "DECIMAL", "DEGREES", "DELTA", "DEVSQ", "DISC", "DOCUMENT",
	"DOLLAR", "DOLLARDE", "DOLLARFR", "EDATE", "EFFECT", "EOMONTH", "ERF", "ERFC",
	"ERR", "ERROR", "EVEN", "EXACT", "EXP", "EXPON.DIST", "F.DIST", "F.DIST.RT",
	"FACT", "FALSE", "FDIST", "FILTER", "FIND", "FISHER", "FISHERINV", "FIXED",
	"FLOOR", "FLOOR.PRECISE", "FORECAST", "FORECAST.LINEAR", "FRAC", "FV", "FVSCHEDULE", "GAMMALN",
	"GCD", "GEOMEAN", "GESTEP", "HARMEAN", "HEX2BIN", "HEX2DEC", "HINDEX", "HLOOKUP",
	"HOUR", "HYPERLINK", "HYPGEOM.DIST", "IF", "IFERROR", "IFNA", "IFS", "INDEX",
	"INDIRECT", "INT", "INTERCEPT", "INTRATE", "IPMT", "IRR", "ISBLANK", "ISERROR",
	"ISEVEN", "ISFORMULA", "ISLOGICAL", "ISNA", "ISNONTEXT", "ISNUMBER", "ISO.CEILING", "ISODD",
	"ISOWEEKNUM", "ISTEXT", "KURT", "LARGE", "LCM", "LEFT", "LEN", "LN",
	"LOG", "LOG10", "LOGNORM.DIST", "LOGNORMDIST", "LOWER", "MATCH", "MAX", "MAXIFS",
	"MEDIAN", "MID", "MIN", "MINIFS", "MINUTE", "MIRR", "MOD", "MODE",
	"MODE.SNGL", "MONTH", "MROUND", "MULTINOMIAL", "N", "NA", "NEGBINOM.DIST", "NETWORKDAYS",
	"NOMINAL", "NORM.DIST", "NORM.INV", "NORM.S.DIST", "NORM.S.INV", "NOT", "NOW", "NPER",
	"NPV", "NUM2C", "NUMBERVALUE", "NUMPAGES", "OCT2DEC", "ODD", "OFFSET", "OR",
	"PAGE", "PDURATION", "PERCENTILE", "PERCENTILE.EXC", "PERCENTILE.INC", "PERCENTRANK", "PERCENTRANK.INC", "PERMUT",
	"PI", "PMT", "POISSON.DIST", "POWER", "PPMT", "PROPER", "PV", "QUARTILE",
	"QUARTILE.EXC", "QUARTILE.INC", "QUOTIENT", "RADIANS", "RAND", "RANDBETWEEN", "RANK", "RANK.AVG",
	"RANK.EQ", "RATE", "REPLACE", "REPT", "RIGHT", "ROMAN", "ROUND", "ROUNDDOWN",
	"ROUNDUP", "ROW", "ROWS", "RRI", "RSQ", "SEARCH", "SEC", "SECH",
	"SECOND", "SEQUENCE", "SERIESSUM", "SIGN", "SIN", "SINH", "SKEW", "SLN",
	"SLOPE", "SMALL", "SORT", "SORTBY", "SOYD", "SQRT", "SQRTPI", "STANDARDIZE",
	"STDEV", "STDEV.P", "STDEV.S", "SUBSTITUTE", "SUBTOTAL", "SUM", "SUMIF", "SUMIFS",
	"SUMPRODUCT", "SUMSQ", "SUMX2MY2", "SUMX2PY2", "SUMXMY2", "SWITCH", "SYD", "T",
	"T.DIST", "T.DIST.2T", "T.DIST.RT", "TAN", "TANH", "TDIST", "TEXT", "TEXTAFTER",
	"TEXTBEFORE", "TEXTJOIN", "TIME", "TIME2C", "TODAY", "TRIM", "TRIMMEAN", "TRUE",
	"TRUNC", "UNICHAR", "UNICODE", "UNIQUE", "UPPER", "VALUE", "VALUETOTEXT", "VAR",
	"VAR.P", "VAR.S", "VDB", "VINDEX", "VLOOKUP", "WEEKDAY", "WEEKNUM", "WEIBULL.DIST",
	"WORKDAY", "XLOOKUP", "XMATCH", "XNPV", "XOR", "YEAR", "YEARFRAC",
};

static void EnsureFullCatalog() {
	if (!sFullCatalog.empty()) return;
	EnsureFunctionsInitialized();
	for (size_t i = 0; i < sizeof(kFuncCatalog)/sizeof(kFuncCatalog[0]); i++) {
		FullFuncEntry e;
		e.name = kFuncCatalog[i].name;
		e.cat = kFuncCatalog[i].cat;
		e.sig = kFuncCatalog[i].sig;
		e.argsDefault = kFuncCatalog[i].argsDefault;
		e.desc = kFuncCatalog[i].desc;
		sFullCatalog.push_back(e);
	}
	for (size_t i = 0; i < sizeof(kAllEngineFuncNames)/sizeof(kAllEngineFuncNames[0]); i++) {
		const char* raw = kAllEngineFuncNames[i];
		bool exists = false;
		for (size_t k = 0; k < sFullCatalog.size(); k++) {
			if (sFullCatalog[k].name.ICompare(raw) == 0) { exists = true; break; }
		}
		if (exists) continue;
		FullFuncEntry e;
		e.name = raw;
		e.cat = GuessFuncCategory(e.name);
		e.sig << raw << "(...)";
		e.argsDefault = (e.cat == 1 || e.cat == 2) ? "A1:A10" : "";
		int nr = GetFunctionNr(raw);
		const char* gd = (nr >= 0 && gFuncDescriptions) ? gFuncDescriptions[nr] : NULL;
		e.desc = (gd && gd[0]) ? gd : raw;
		sFullCatalog.push_back(e);
	}
	const struct { const char* nm; int cat; const char* sig; const char* def; const char* desc; } kAliases[] = {
		{"CEILING.MATH", 1, "CEILING.MATH(number; [significance])", "A1", "Zaokrągla liczbę w górę do najbliższej liczby całkowitej lub wielokrotności."},
		{"CONCATENATE", 4, "CONCATENATE(text1; text2; ...)", "A1; B1", "Łączy kilka ciągów tekstowych w jeden ciąg."},
		{"CHAR", 4, "CHAR(number)", "65", "Zwraca znak odpowiadający podanemu numerowi kodu."},
		{"CODE", 4, "CODE(text)", "\"A\"", "Zwraca kod numeryczny pierwszego znaku w ciągu tekstowym."},
		{"RAND", 1, "RAND()", "", "Zwraca losową liczbę rzeczywistą z przedziału od 0 do 1."},
		{"VAR", 2, "VAR(number1; number2; ...)", "A1:A10", "Szacuje wariancję na podstawie próbki."},
		{"MINIFS", 2, "MINIFS(min_range; criteria_range1; criteria1; ...)", "C1:C10; A1:A10; \"A\"", "Zwraca najmniejszą wartość spełniającą wiele kryteriów."},
		{"MAXIFS", 2, "MAXIFS(max_range; criteria_range1; criteria1; ...)", "C1:C10; A1:A10; \"A\"", "Zwraca największą wartość spełniającą wiele kryteriów."},
		{"XMATCH", 6, "XMATCH(lookup_value; lookup_array; [match_mode])", "A1; B1:B10", "Zwraca względną pozycję elementu w tablicy lub zakresie."},
		{"SEQUENCE", 6, "SEQUENCE(rows; [columns]; [start]; [step])", "5; 1; 1; 1", "Generuje dynamiczną sekwencję kolejnych liczb."}
	};
	for (size_t a = 0; a < sizeof(kAliases)/sizeof(kAliases[0]); a++) {
		bool ex = false;
		for (size_t k = 0; k < sFullCatalog.size(); k++) if (sFullCatalog[k].name.ICompare(kAliases[a].nm) == 0) { ex = true; break; }
		if (!ex) { FullFuncEntry e; e.name = kAliases[a].nm; e.cat = kAliases[a].cat; e.sig = kAliases[a].sig; e.argsDefault = kAliases[a].def; e.desc = kAliases[a].desc; sFullCatalog.push_back(e); }
	}
	std::sort(sFullCatalog.begin(), sFullCatalog.end(), [](const FullFuncEntry& a, const FullFuncEntry& b) {
		return a.name.ICompare(b.name) < 0;
	});
}

static std::vector<BString> sRecentFuncs;

class FullScrollListView : public BListView {
public:
	FullScrollListView(const char* name) : BListView(name) {}
	void SyncScrollRange() {
		if (BScrollBar* sb = ScrollBar(B_VERTICAL)) {
			float total = CountItems() > 0 ? ItemFrame(CountItems() - 1).bottom : 0.0f;
			float vis = Bounds().Height();
			if (vis > 1.0f) {
				sb->SetRange(0.0f, std::max(0.0f, total - vis));
				sb->SetProportion(total > 0.0f ? std::min(1.0f, vis / total) : 1.0f);
			}
		}
	}
	virtual void AttachedToWindow() { BListView::AttachedToWindow(); SyncScrollRange(); }
	virtual void FrameResized(float w, float h) { BListView::FrameResized(w, h); SyncScrollRange(); }
};

class FuncItem : public BStringItem {
public:
	FuncItem(int idx) : BStringItem(sFullCatalog[idx].name.String()), fIdx(idx) {}
	int fIdx;
};

FunctionWizardWindow::FunctionWizardWindow(BMessenger target, const char* defaultRange)
	: BWindow(BRect(180, 140, 660, 520), B_TRANSLATE("Inserisci funzione (fx)"),
		B_FLOATING_WINDOW_LOOK, B_FLOATING_APP_WINDOW_FEEL,
		B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS),
	fTarget(target), fPicking(false), fDefaultRange(defaultRange ? defaultRange : "")
{
	fSearchBox = new BTextControl("search", B_TRANSLATE("Cerca:"), "", new BMessage(kMsgFilterChanged));
	fSearchBox->SetModificationMessage(new BMessage(kMsgFilterChanged));

	BPopUpMenu* catMenu = new BPopUpMenu("cats");
	const char* kCats[] = {
		B_TRANSLATE("Tutte"), B_TRANSLATE("Matematica"), B_TRANSLATE("Statistica"),
		B_TRANSLATE("Logica"), B_TRANSLATE("Testo"), B_TRANSLATE("Data e ora"),
		B_TRANSLATE("Ricerca e riferimento"), B_TRANSLATE("Finanziarie"), B_TRANSLATE("Informazioni"),
		B_TRANSLATE("Usate di recente")
	};
	for (size_t i = 0; i < sizeof(kCats)/sizeof(kCats[0]); i++)
		catMenu->AddItem(new BMenuItem(kCats[i], new BMessage(kMsgFilterChanged)));
	catMenu->ItemAt(0)->SetMarked(true);
	fCategoryField = new BMenuField("catField", B_TRANSLATE("Categoria:"), catMenu);

	fFuncList = new FullScrollListView("funcList");
	fFuncList->SetSelectionMessage(new BMessage(kMsgFuncSelected));
	fFuncList->SetInvocationMessage(new BMessage(kMsgInsertClicked));
	BScrollView* scroll = new BScrollView("funcScroll", fFuncList, 0, false, true);
	scroll->SetExplicitMinSize(BSize(440, 150));

	fSignatureView = new BStringView("sig", "");
	fSignatureView->SetFont(be_bold_font);
	fSignatureView->SetTruncation(B_TRUNCATE_END);
	fSignatureView->SetExplicitMinSize(BSize(100, B_SIZE_UNSET));
	fSignatureView->SetExplicitMaxSize(BSize(460, B_SIZE_UNSET));

	fDescView = new BStringView("desc", "");
	fDescView->SetTruncation(B_TRUNCATE_END);
	fDescView->SetExplicitMinSize(BSize(100, B_SIZE_UNSET));
	fDescView->SetExplicitMaxSize(BSize(460, B_SIZE_UNSET));

	fArgsBox = new BTextControl("args", B_TRANSLATE("Argomenti:"), "", new BMessage(kMsgInsertClicked));
	fPickBtn = new BButton("pick", "...", new BMessage('fwpk'));
	fPickBtn->SetExplicitMinSize(BSize(34, B_SIZE_UNSET));
	fPickBtn->SetExplicitMaxSize(BSize(34, B_SIZE_UNSET));
	fPickBtn->SetToolTip(B_TRANSLATE("Seleziona intervallo sul foglio"));

	BButton* insertBtn = new BButton("ins", B_TRANSLATE("Inserisci"), new BMessage(kMsgInsertClicked));
	insertBtn->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 8).SetInsets(10)
		.AddGroup(B_HORIZONTAL, 8).Add(fSearchBox).Add(fCategoryField).End()
		.Add(scroll)
		.Add(fSignatureView)
		.Add(fDescView)
		.AddGroup(B_HORIZONTAL, 4).Add(fArgsBox).Add(fPickBtn).End()
		.AddGroup(B_HORIZONTAL, 6).AddGlue().Add(insertBtn).End();

	EnsureFullCatalog();
	BString wt(Title()); wt << " (" << (int32)sFullCatalog.size() << ")"; SetTitle(wt.String());
	RebuildList();
}

void FunctionWizardWindow::RebuildList() {
	fFuncList->MakeEmpty();
	int cat = fCategoryField->Menu()->IndexOf(fCategoryField->Menu()->FindMarked());
	BString q(fSearchBox->Text());
	for (size_t i = 0; i < sFullCatalog.size(); i++) {
		if (cat == 9) {
			bool isRec = false;
			for (size_t r = 0; r < sRecentFuncs.size(); r++) if (sRecentFuncs[r] == sFullCatalog[i].name) isRec = true;
			if (!isRec) continue;
		} else if (cat > 0 && sFullCatalog[i].cat != cat) continue;
		if (q.Length() > 0 && BString(sFullCatalog[i].name).IFindFirst(q) < 0 && BString(sFullCatalog[i].desc).IFindFirst(q) < 0)
			continue;
		fFuncList->AddItem(new FuncItem((int)i));
	}
	if (fFuncList->CountItems() > 0) fFuncList->Select(0);
	fFuncList->Invalidate();
	static_cast<FullScrollListView*>(fFuncList)->SyncScrollRange();
	UpdateSelectionDetails();
}

void FunctionWizardWindow::UpdateSelectionDetails() {
	int32 sel = fFuncList->CurrentSelection();
	if (sel < 0) { fSignatureView->SetText(""); fDescView->SetText(""); fArgsBox->SetText(""); return; }
	int idx = ((FuncItem*)fFuncList->ItemAt(sel))->fIdx;
	fSignatureView->SetText(sFullCatalog[idx].sig);
	fDescView->SetText(sFullCatalog[idx].desc);
	BString args(sFullCatalog[idx].argsDefault);
	if (fDefaultRange.Length() > 0)
		args.ReplaceAll("A1:A10", fDefaultRange.String());
	fArgsBox->SetText(args.String());
}

bool FunctionWizardWindow::QuitRequested() {
	if (fPicking) {
		BMessage m(kMsgWizardRangePickRequest); m.AddBool("start", false); fTarget.SendMessage(&m);
		fPicking = false;
	}
	Hide(); return false;
}

void FunctionWizardWindow::Show() {
	BWindow::Show();
	if (Lock()) { RebuildList(); Unlock(); }
}

void FunctionWizardWindow::MessageReceived(BMessage* msg) {
	switch (msg->what) {
		case kMsgFilterChanged: RebuildList(); break;
		case kMsgFuncSelected: UpdateSelectionDetails(); break;
		case 'fwpk': {
			fPicking = true;
			BMessage req(kMsgWizardRangePickRequest);
			req.AddBool("start", true);
			req.AddMessenger("replyTo", BMessenger(this));
			fTarget.SendMessage(&req);
			Hide();
			break;
		}
		case kMsgWizardRangePicked: {
			fPicking = false;
			BString r;
			if (msg->FindString("range", &r) == B_OK)
				fArgsBox->SetText(r.String());
			if (IsHidden()) Show();
			Activate();
			break;
		}
		case kMsgInsertClicked: {
			int32 sel = fFuncList->CurrentSelection();
			if (sel < 0) break;
			int idx = ((FuncItem*)fFuncList->ItemAt(sel))->fIdx;
			BString fn(sFullCatalog[idx].name);
			for (size_t r = 0; r < sRecentFuncs.size(); r++) if (sRecentFuncs[r] == fn) { sRecentFuncs.erase(sRecentFuncs.begin() + r); break; }
			sRecentFuncs.insert(sRecentFuncs.begin(), fn);
			if (sRecentFuncs.size() > 12) sRecentFuncs.resize(12);
			BString formula("=");
			formula << fn << "(" << fArgsBox->Text() << ")";
			BMessage out(kMsgInsertFunctionFormula);
			out.AddString("formula", formula);
			fTarget.SendMessage(&out);
			Hide();
			break;
		}
		default: BWindow::MessageReceived(msg);
	}
}
