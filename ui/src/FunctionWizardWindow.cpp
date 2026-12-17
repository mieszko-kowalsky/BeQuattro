#include <TextView.h>
#include "Preferences.h"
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


struct EngineFuncMeta { const char* name; const char* sig; const char* descPl; const char* descEn; };
static const EngineFuncMeta kEngineFuncMeta[] = {
	{"CHOOSECOLS", "CHOOSECOLS(array; col_num1; [col_num2]; ...)", "Zwraca wybrane kolumny z tablicy lub zakresu.", "Returns the specified columns from an array"},
	{"CHOOSEROWS", "CHOOSEROWS(array; row_num1; [row_num2]; ...)", "Zwraca wybrane wiersze z tablicy lub zakresu.", "Returns the specified rows from an array"},
	{"COMPLEX", "COMPLEX(real_num; i_num; [suffix])", "Tworzy liczbę zespoloną ze współczynnika rzeczywistego i urojonego.", "Converts real and imaginary coefficients into a complex number"},
	{"DROP", "DROP(array; rows; [columns])", "Pomija określoną liczbę wierszy lub kolumn z początku albo końca tablicy.", "Excludes a specified number of rows or columns from the start or end of an array"},
	{"HSTACK", "HSTACK(array1; array2; ...)", "Łączy tablice poziomo (obok siebie) w jedną większą tablicę.", "Appends arrays horizontally and in sequence to return a larger array"},
	{"IMABS", "IMABS(inumber)", "Zwraca moduł (wartość bezwzględną) liczby zespolonej.", "Returns the absolute value (modulus) of a complex number"},
	{"IMAGINARY", "IMAGINARY(inumber)", "Zwraca współczynnik urojony liczby zespolonej.", "Returns the imaginary coefficient of a complex number"},
	{"IMARGUMENT", "IMARGUMENT(inumber)", "Zwraca argument liczby zespolonej (kąt w radianach).", "Returns the argument theta, an angle expressed in radians"},
	{"IMCONJUGATE", "IMCONJUGATE(inumber)", "Zwraca liczbę sprzężoną do liczby zespolonej.", "Returns the complex conjugate of a complex number"},
	{"IMDIV", "IMDIV(inumber1; inumber2)", "Zwraca iloraz dwóch liczb zespolonych.", "Returns the quotient of two complex numbers"},
	{"IMEXP", "IMEXP(inumber)", "Zwraca wartość funkcji wykładniczej liczby zespolonej.", "Returns the exponential of a complex number"},
	{"IMPOWER", "IMPOWER(inumber; number)", "Podnosi liczbę zespoloną do podanej potęgi.", "Returns a complex number raised to an integer power"},
	{"IMPRODUCT", "IMPRODUCT(inumber1; inumber2; ...)", "Zwraca iloczyn liczb zespolonych.", "Returns the product of complex numbers"},
	{"IMREAL", "IMREAL(inumber)", "Zwraca część rzeczywistą liczby zespolonej.", "Returns the real coefficient of a complex number"},
	{"IMSQRT", "IMSQRT(inumber)", "Zwraca pierwiastek kwadratowy liczby zespolonej.", "Returns the square root of a complex number"},
	{"IMSUB", "IMSUB(inumber1; inumber2)", "Zwraca różnicę dwóch liczb zespolonych.", "Returns the difference of two complex numbers"},
	{"IMSUM", "IMSUM(inumber1; inumber2; ...)", "Zwraca sumę liczb zespolonych.", "Returns the sum of complex numbers"},
	{"TAKE", "TAKE(array; rows; [columns])", "Pobiera zadaną liczbę wierszy lub kolumn z początku albo końca tablicy.", "Returns a specified number of contiguous rows or columns from the start or end of an array"},
	{"TEXTSPLIT", "TEXTSPLIT(text; col_delimiter; [row_delimiter])", "Dzieli tekst na kolumny i wiersze przy użyciu ograniczników.", "Splits text strings by using column and row delimiters"},
	{"TOCOL", "TOCOL(array; [ignore])", "Spłaszcza dwuwymiarowy zakres do pojedynczej kolumny.", "Returns the array in a single column"},
	{"TOROW", "TOROW(array; [ignore])", "Spłaszcza dwuwymiarowy zakres do pojedynczego wiersza.", "Returns the array in a single row"},
	{"VSTACK", "VSTACK(array1; array2; ...)", "Łączy tablice pionowo (jedna pod drugą) w jedną większą tablicę.", "Appends arrays vertically and in sequence to return a larger array"},
	{"WRAPCOLS", "WRAPCOLS(vector; wrap_count; [pad_with])", "Zawija jednowymiarowy zakres w kolumny po zadanej liczbie elementów.", "Wraps the provided row or column of values by columns after a specified number of elements"},
	{"WRAPROWS", "WRAPROWS(vector; wrap_count; [pad_with])", "Zawija jednowymiarowy zakres w wiersze po zadanej liczbie elementów.", "Wraps the provided row or column of values by rows after a specified number of elements"},
	{"DAVERAGE", "DAVERAGE(database; field; criteria)", "Oblicza średnią wartości w kolumnie bazy danych spełniających kryteria.", "Averages the values in a field column of records in a database that match criteria"},
	{"DCOUNT", "DCOUNT(database; field; criteria)", "Zlicza komórki z liczbami w kolumnie bazy danych spełniające kryteria.", "Counts the cells that contain numbers in a field column of records that match criteria"},
	{"DCOUNTA", "DCOUNTA(database; field; criteria)", "Zlicza niepuste komórki w kolumnie bazy danych spełniające kryteria.", "Counts nonblank cells in a field column of records that match criteria"},
	{"DGET", "DGET(database; field; criteria)", "Wyodrębnia z bazy danych pojedynczy rekord spełniający kryteria.", "Extracts from a database a single record that matches the specified criteria"},
	{"DMAX", "DMAX(database; field; criteria)", "Zwraca największą liczbę w kolumnie bazy danych spełniającą kryteria.", "Returns the largest number in a field column of records that match criteria"},
	{"DMIN", "DMIN(database; field; criteria)", "Zwraca najmniejszą liczbę w kolumnie bazy danych spełniającą kryteria.", "Returns the smallest number in a field column of records that match criteria"},
	{"DPRODUCT", "DPRODUCT(database; field; criteria)", "Mnoży wartości w kolumnie bazy danych spełniające kryteria.", "Multiplies the values in a particular field of records that match the criteria"},
	{"DSTDEV", "DSTDEV(database; field; criteria)", "Szacuje odchylenie standardowe na podstawie próbki rekordów bazy danych.", "Estimates standard deviation based on a sample of selected database entries"},
	{"DSUM", "DSUM(database; field; criteria)", "Sumuje liczby w kolumnie bazy danych spełniające podane kryteria.", "Adds the numbers in a field column of records in a database that match criteria"},
	{"DVAR", "DVAR(database; field; criteria)", "Szacuje wariancję na podstawie próbki rekordów bazy danych.", "Estimates variance based on a sample of selected database entries"},
	{"GAMMA.DIST", "GAMMA.DIST(x; alpha; beta; cumulative)", "Zwraca rozkład gamma.", "Returns the gamma distribution"},
	{"NETWORKDAYS.INTL", "NETWORKDAYS.INTL(start_date; end_date; weekend; holidays)", "Zwraca liczbę dni roboczych z niestandardowymi dniami weekendu.", "Returns the number of whole workdays between two dates using parameters to indicate weekend days"},
	{"PEARSON", "PEARSON(array1; array2)", "Zwraca współczynnik korelacji liniowej Pearsona.", "Returns the Pearson product moment correlation coefficient"},
	{"STEYX", "STEYX(known_y's; known_x's)", "Zwraca błąd standardowy przewidywanej wartości Y w regresji.", "Returns the standard error of the predicted y-value for each x in the regression"},
	{"WORKDAY.INTL", "WORKDAY.INTL(start_date; days; weekend; holidays)", "Zwraca datę oddaloną o liczbę dni roboczych z własnym weekendem.", "Returns the date before or after a specified number of workdays with custom weekend parameters"},
	{"ABS", "ABS(number)", "Zwraca wartość bezwzględną liczby.", "Absolute Value"},
	{"ACOS", "ACOS(number)", "Zwraca arcus cosinus liczby (w radianach).", "Arccosine"},
	{"ACOSH", "ACOSH(number)", "Returns the inverse hyperbolic cosine of a number", "Returns the inverse hyperbolic cosine of a number"},
	{"ACOT", "ACOT(number)", "Zwraca arcus cotangens liczby.", "Returns the arccotangent of a number"},
	{"ACOTH", "ACOTH(number)", "Zwraca odwrotny cotangens hiperboliczny liczby.", "Returns the inverse hyperbolic cotangent of a number"},
	{"ADDRESS", "ADDRESS(row_num; column_num; abs_num; a1; sheet_text)", "Tworzy adres komórki jako tekst na podstawie numeru wiersza i kolumny.", "Creates a cell reference as text from row/column numbers"},
	{"AND", "AND(list)", "Zwraca PRAWDA, jeśli wszystkie argumenty są prawdziwe.", "Logical And"},
	{"ANNUITY", "ANNUITY(rate; #periods)", "Współczynnik renty kapitałowej dla zadanej stopy i liczby okresów.", "Annuity"},
	{"ARABIC", "ARABIC(text)", "Konwertuje liczbę rzymską na liczbę arabską.", "Converts a Roman numeral to Arabic, as a number"},
	{"ARRAYTOTEXT", "ARRAYTOTEXT(array; format)", "Zwraca tablicę wartości tekstowych z podanego zakresu.", "Returns an array of text values from any specified range"},
	{"ASIN", "ASIN(number)", "Zwraca arcus sinus liczby (w radianach).", "Arcsine"},
	{"ASINH", "ASINH(number)", "Zwraca odwrotny sinus hiperboliczny liczby.", "Returns the inverse hyperbolic sine of a number"},
	{"ATAN", "ATAN(number)", "Zwraca arcus tangens liczby (w radianach).", "Arctangent"},
	{"ATAN2", "ATAN2(x; y)", "Zwraca arcus tangens ze współrzędnych X i Y.", "Principal arctangent of y/x"},
	{"ATANH", "ATANH(number)", "Zwraca odwrotny tangens hiperboliczny liczby.", "Returns the inverse hyperbolic tangent of a number"},
	{"AVEDEV", "AVEDEV(number1; number2; ...)", "Zwraca średnią odchyleń bezwzględnych punktów danych od ich średniej.", "Returns the average of the absolute deviations from the mean"},
	{"AVERAGE", "AVERAGE(number1; number2; ...)", "Oblicza średnią arytmetyczną argumentów.", "Oblicza średnią arytmetyczną argumentów."},
	{"AVERAGEIF", "AVERAGEIF(range; criteria; avg_range)", "Oblicza średnią komórek spełniających kryterium.", "Average of cells matching a criteria"},
	{"AVERAGEIFS", "AVERAGEIFS(average_range; criteria_range1; criteria1; ...)", "Oblicza średnią komórek spełniających wiele kryteriów.", "Averages cells that meet multiple criteria"},
	{"BAHTTEXT", "BAHTTEXT(number)", "Konwertuje liczbę na tekst kwotowy.", "Converts a number to text"},
	{"BASE", "BASE(number; radix; min_length)", "Konwertuje liczbę na reprezentację tekstową o podanej podstawie (2–36).", "Converts a number into a text representation with the given radix"},
	{"BIN2DEC", "BIN2DEC(number)", "Konwertuje liczbę dwójkową na dziesiętną.", "Converts a binary number to decimal"},
	{"BIN2HEX", "BIN2HEX(number; places)", "Konwertuje liczbę dwójkową na szesnastkową.", "Converts a binary number to hexadecimal"},
	{"BINOM.DIST", "BINOM.DIST(number_s; trials; probability_s; cumulative)", "Zwraca prawdopodobieństwo rozkładu dwumianowego.", "Returns the individual term binomial distribution probability"},
	{"BITAND", "BITAND(number1; number2)", "Zwraca bitowe I (AND) dwóch liczb.", "Returns a bitwise 'And' of two numbers"},
	{"BITLSHIFT", "BITLSHIFT(number; shift_amount)", "Przesuwa liczbę bitowo w lewo o zadaną liczbę bitów.", "Returns a value number shifted left by shift_amount bits"},
	{"BITOR", "BITOR(number1; number2)", "Zwraca bitowe LUB (OR) dwóch liczb.", "Returns a bitwise 'Or' of two numbers"},
	{"BITRSHIFT", "BITRSHIFT(number; shift_amount)", "Przesuwa liczbę bitowo w prawo o zadaną liczbę bitów.", "Returns a value number shifted right by shift_amount bits"},
	{"BITXOR", "BITXOR(number1; number2)", "Zwraca bitową alternatywę rozłączną (XOR) dwóch liczb.", "Returns a bitwise 'Exclusive Or' of two numbers"},
	{"CEILING", "CEILING(number)", "Zaokrągla liczbę w górę do najbliższej wielokrotności.", "Ceiling Value"},
	{"CEILING.MATH", "CEILING.MATH(...)", "Zaokrągla liczbę w górę do najbliższej wielokrotności.", "Zaokrągla liczbę w górę do najbliższej wielokrotności."},
	{"CEILING.PRECISE", "CEILING.PRECISE(number; significance)", "Zaokrągla liczbę w górę niezależnie od znaku.", "Rounds a number up to the nearest integer or multiple"},
	{"CELL", "CELL(column; row)", "Zwraca informację o formatowaniu, położeniu lub zawartości komórki.", "Cell"},
	{"CHAR", "CHAR(number)", "Zwraca znak odpowiadający podanemu numerowi kodu.", "Zwraca znak odpowiadający podanemu numerowi kodu."},
	{"CHIDIST", "CHIDIST(...)", "CHIDIST", "CHIDIST"},
	{"CHISQ.DIST", "CHISQ.DIST(x; deg_freedom; cumulative)", "Zwraca skumulowany rozkład chi-kwadrat.", "Returns the cumulative chi-squared distribution"},
	{"CHISQ.DIST.RT", "CHISQ.DIST.RT(x; deg_freedom)", "Zwraca prawostronny rozkład chi-kwadrat.", "Returns the right-tailed chi-squared distribution"},
	{"CHOOSE", "CHOOSE(index; list)", "Wybiera wartość z listy argumentów na podstawie indeksu.", "Choose"},
	{"CODE", "CODE(text)", "Zwraca kod numeryczny pierwszego znaku tekstu.", "Zwraca kod numeryczny pierwszego znaku tekstu."},
	{"COLUMN", "COLUMN(range)", "Zwraca numer kolumny odwołania.", "Column"},
	{"COLUMNS", "COLUMNS(array)", "Zwraca liczbę kolumn w tablicy lub odwołaniu.", "Zwraca liczbę kolumn w tablicy lub odwołaniu."},
	{"COMBIN", "COMBIN(number; number_chosen)", "Zwraca liczbę kombinacji dla danej liczby elementów.", "Returns the number of combinations for a given number of objects"},
	{"COMPOUND", "COMPOUND(rate; #periods)", "Oblicza wartość procentu składanego.", "Compound Interest"},
	{"CONCAT", "CONCAT(text; ...)", "Łączy kilka ciągów tekstowych w jeden ciąg.", "Joins two or more text values into one"},
	{"CONCATENATE", "CONCATENATE(...)", "Łączy kilka ciągów tekstowych w jeden ciąg.", "Łączy kilka ciągów tekstowych w jeden ciąg."},
	{"CONFIDENCE", "CONFIDENCE(...)", "CONFIDENCE", "CONFIDENCE"},
	{"CONFIDENCE.NORM", "CONFIDENCE.NORM(alpha; standard_dev; size)", "Zwraca przedział ufności dla średniej populacji.", "Returns the confidence interval for a population mean"},
	{"CORREL", "CORREL(array1; array2)", "Zwraca współczynnik korelacji Pearsona między dwoma zbiorami danych.", "Returns the correlation coefficient between two data sets"},
	{"COS", "COS(angle)", "Zwraca cosinus kąta (w radianach).", "Cosine"},
	{"COSH", "COSH(number)", "Zwraca cosinus hiperboliczny liczby.", "Returns the hyperbolic cosine of a number"},
	{"COT", "COT(angle)", "Zwraca cotangens kąta (w radianach).", "Cotangent"},
	{"COTH", "COTH(number)", "Zwraca cotangens hiperboliczny liczby.", "Returns the hyperbolic cotangent of a number"},
	{"COUNT", "COUNT(list)", "Zlicza komórki zawierające liczby.", "Count of Values"},
	{"COUNTA", "COUNTA(list)", "Zlicza wszystkie niepuste komórki w zakresie.", "Number of cells that are not empty also number of arguments that contain values"},
	{"COUNTBLANK", "COUNTBLANK(range)", "Zlicza puste komórki w podanym zakresie.", "Counts empty cells within a specified range"},
	{"COUNTIF", "COUNTIF(range; criteria)", "Zlicza komórki spełniające podane kryterium.", "Count of cells matching a criteria"},
	{"COUNTIFS", "COUNTIFS(range; criteria; ...)", "Zlicza komórki spełniające wiele kryteriów.", "Counts cells that meet multiple criteria"},
	{"COVAR", "COVAR(...)", "COVAR", "COVAR"},
	{"COVARIANCE.P", "COVARIANCE.P(array1; array2)", "Zwraca kowariancję populacji.", "Returns population covariance"},
	{"COVARIANCE.S", "COVARIANCE.S(array1; array2)", "Zwraca kowariancję próbki.", "Returns sample covariance"},
	{"CSC", "CSC(number)", "Zwraca cosecans kąta (w radianach).", "Returns the cosecant of an angle"},
	{"CSCH", "CSCH(number)", "Zwraca cosecans hiperboliczny liczby.", "Returns the hyperbolic cosecant of an angle"},
	{"CUMIPMT", "CUMIPMT(rate; nper; pv; start_period; end_period; type)", "Zwraca skumulowane odsetki zapłacone między okresami.", "Returns the cumulative interest paid between two periods"},
	{"CUMPRINC", "CUMPRINC(rate; nper; pv; start_period; end_period; type)", "Zwraca skumulowany kapitał spłacony między okresami.", "Returns the cumulative principal paid on a loan between two periods"},
	{"DATE", "DATE(year; month; day)", "Tworzy datę z roku, miesiąca i dnia.", "Date"},
	{"DATEDIF", "DATEDIF(start_date; end_date; unit)", "Oblicza różnicę między dwiema datami w dniach, miesiącach lub latach.", "Difference between two dates in the given unit (Y, M, D, MD, YM or YD)"},
	{"DAY", "DAY(date)", "Zwraca dzień miesiąca (1–31) dla podanej daty.", "Day of the Month"},
	{"DAYS", "DAYS(end_date; start_date)", "Zwraca liczbę dni między dwiema datami.", "Returns the number of days between two dates"},
	{"DAYS360", "DAYS360(start_date; end_date; method)", "Oblicza liczbę dni na podstawie roku 360-dniowego.", "Calculates the number of days between two dates based on a 360-day year"},
	{"DB", "DB(inv; term; mult; period)", "Oblicza amortyzację metodą degresywną.", "Declining Balance Depreciation"},
	{"DDB", "DDB(cost; salvage; life; period; factor)", "Oblicza amortyzację metodą podwójnie degresywną.", "Returns the depreciation of an asset using double-declining balance"},
	{"DEC2BIN", "DEC2BIN(number; places)", "Konwertuje liczbę dziesiętną na dwójkową.", "Converts a decimal number to binary"},
	{"DEC2HEX", "DEC2HEX(number; places)", "Konwertuje liczbę dziesiętną na szesnastkową.", "Decimal to hexadecimal"},
	{"DEC2OCT", "DEC2OCT(number; places)", "Konwertuje liczbę dziesiętną na ósemkową.", "Converts a decimal number to octal"},
	{"DECIMAL", "DECIMAL(text; radix)", "Konwertuje tekstową reprezentację liczby o zadanej podstawie na dziesiętną.", "Converts a text representation of a number in a given base into a decimal number"},
	{"DEGREES", "DEGREES(angle)", "Konwertuje radiany na stopnie.", "Converts radians into degrees"},
	{"DELTA", "DELTA(number1; number2)", "Sprawdza, czy dwie wartości są równe (1 lub 0).", "Tests whether two values are equal"},
	{"DEVSQ", "DEVSQ(number1; number2; ...)", "Zwraca sumę kwadratów odchyleń od średniej.", "Returns the sum of squares of deviations"},
	{"DISC", "DISC(settlement; maturity; pr; redemption; basis)", "Zwraca stopę dyskonta papieru wartościowego.", "Returns the discount rate for a security"},
	{"DOCUMENT", "DOCUMENT()", "Zwraca nazwę bieżącego dokumentu.", "Document Name"},
	{"DOLLAR", "DOLLAR(number; decimals)", "Konwertuje liczbę na tekst w formacie walutowym.", "Converts a number to text, using currency format"},
	{"DOLLARDE", "DOLLARDE(fractional_dollar; fraction)", "Konwertuje cenę ułamkową na liczbę dziesiętną.", "Converts a dollar price expressed as a fraction into a decimal number"},
	{"DOLLARFR", "DOLLARFR(decimal_dollar; fraction)", "Konwertuje cenę dziesiętną na zapis ułamkowy.", "Converts a dollar price expressed as a decimal number into a fraction"},
	{"EDATE", "EDATE(start_date; months)", "Zwraca datę przesuniętą o zadaną liczbę miesięcy.", "Date a given number of months before/after a start date"},
	{"EFFECT", "EFFECT(nominal_rate; npery)", "Zwraca efektywną roczną stopę procentową.", "Returns the effective annual interest rate"},
	{"EOMONTH", "EOMONTH(start_date; months)", "Zwraca ostatni dzień miesiąca po zadanej liczbie miesięcy.", "Last day of the month a given number of months before/after a start date"},
	{"ERF", "ERF(lower_limit; upper_limit)", "Zwraca funkcję błędu Gaussa.", "Returns the error function"},
	{"ERFC", "ERFC(x)", "Zwraca dopełniającą funkcję błędu Gaussa.", "Returns the complementary error function"},
	{"ERR", "ERR()", "Zwraca wartość błędu.", "User Error"},
	{"ERROR", "ERROR(number)", "Zwraca określony kod błędu.", "Error Code"},
	{"EVEN", "EVEN(number)", "Zaokrągla liczbę w górę do najbliższej liczby parzystej.", "Rounds a number up to the nearest even integer"},
	{"EXACT", "EXACT(text1; text2)", "Sprawdza identyczność tekstów (wielkość liter).", "Checks whether two text values are exactly the same (case-sensitive)"},
	{"EXP", "EXP(number)", "Zwraca wartość e podniesioną do potęgi liczby.", "Exponentiation of e"},
	{"EXPON.DIST", "EXPON.DIST(x; lambda; cumulative)", "Zwraca rozkład wykładniczy.", "Returns the exponential distribution"},
	{"F.DIST", "F.DIST(x; deg_freedom1; deg_freedom2; cumulative)", "Zwraca rozkład prawdopodobieństwa F.", "Returns the F probability distribution"},
	{"F.DIST.RT", "F.DIST.RT(x; deg_freedom1; deg_freedom2)", "Zwraca prawostronny rozkład prawdopodobieństwa F.", "Returns the right-tailed F probability distribution"},
	{"FACT", "FACT(number)", "Zwraca silnię liczby.", "Returns the factorial of a number"},
	{"FALSE", "FALSE()", "Zwraca wartość logiczną FAŁSZ.", "Logical False"},
	{"FDIST", "FDIST(...)", "FDIST", "FDIST"},
	{"FILTER", "FILTER(array; include; if_empty)", "Filtruje zakres danych na podstawie warunku.", "Returns only the rows of an array that satisfy a condition"},
	{"FIND", "FIND(find_text; within_text; start_num)", "Znajduje pozycję tekstu w innym tekście.", "Position of find_text within within_text, case-sensitive"},
	{"FISHER", "FISHER(x)", "Zwraca transformację Fishera.", "Returns the Fisher transformation"},
	{"FISHERINV", "FISHERINV(y)", "Zwraca odwrotność transformacji Fishera.", "Returns the inverse of the Fisher transformation"},
	{"FIXED", "FIXED(number; decimals; no_commas)", "Formatuje liczbę jako tekst ze stałą liczbą miejsc dziesiętnych.", "Formats a number as text with a fixed number of decimals"},
	{"FLOOR", "FLOOR(number)", "Zaokrągla liczbę w dół do najbliższej wielokrotności.", "Floor Value"},
	{"FLOOR.PRECISE", "FLOOR.PRECISE(number; significance)", "Zaokrągla liczbę w dół niezależnie od znaku.", "Rounds a number down to the nearest integer or multiple"},
	{"FORECAST", "FORECAST(x; known_y's; known_x's)", "Przewiduje przyszłą wartość wzdłuż trendu liniowego.", "Predicts a future value along a linear trend"},
	{"FORECAST.LINEAR", "FORECAST.LINEAR(x; known_y's; known_x's)", "Przewiduje wartość wzdłuż trendu liniowego.", "Przewiduje wartość wzdłuż trendu liniowego."},
	{"FRAC", "FRAC(number)", "Zwraca część ułamkową liczby.", "Fractional Portion"},
	{"FV", "FV(pmt; rate; #payments)", "Oblicza przyszłą wartość inwestycji.", "Future Value"},
	{"FVSCHEDULE", "FVSCHEDULE(principal; schedule)", "Oblicza przyszłą wartość kapitału przy zmiennych stopach.", "Returns the future value of an initial principal after compound interest rates"},
	{"GAMMALN", "GAMMALN(x)", "Zwraca logarytm naturalny funkcji gamma.", "Returns the natural logarithm of the gamma function"},
	{"GCD", "GCD(number1; number2; ...)", "Zwraca największy wspólny dzielnik.", "Returns the greatest common divisor"},
	{"GEOMEAN", "GEOMEAN(number1; number2; ...)", "Zwraca średnią geometryczną liczb dodatnich.", "Returns the geometric mean of positive numbers"},
	{"GESTEP", "GESTEP(number; step)", "Sprawdza, czy liczba jest większa lub równa wartości progowej.", "Tests whether a number is greater than a threshold value"},
	{"HARMEAN", "HARMEAN(number1; number2; ...)", "Zwraca średnią harmoniczną zbioru danych.", "Returns the harmonic mean of a data set"},
	{"HEX2BIN", "HEX2BIN(number; places)", "Konwertuje liczbę szesnastkową na dwójkową.", "Converts a hexadecimal number to binary"},
	{"HEX2DEC", "HEX2DEC(number)", "Konwertuje liczbę szesnastkową na dziesiętną.", "Converts a hexadecimal number to decimal"},
	{"HINDEX", "HINDEX(value; row)", "Zwraca wartość z wiersza w tabeli poziomej.", "Horizontal Index Lookup"},
	{"HLOOKUP", "HLOOKUP(value; row; offset)", "Wyszukuje wartość w górnym wierszu tabeli.", "Horizontal Value Lookup"},
	{"HOUR", "HOUR(time)", "Zwraca godzinę (0–23) z wartości czasu.", "Hour of the Day"},
	{"HYPERLINK", "HYPERLINK(link_location; friendly_name)", "Tworzy klikalny odnośnik URL.", "Creates a shortcut or jump to a document or URL"},
	{"HYPGEOM.DIST", "HYPGEOM.DIST(sample_s; number_sample; population_s; number_pop; cumulative)", "Zwraca rozkład hipergeometryczny.", "Returns the hypergeometric distribution"},
	{"IF", "IF(condition; trueval; falseval)", "Sprawdza warunek logiczny i zwraca jedną z dwóch wartości.", "Condition Evaluation"},
	{"IFERROR", "IFERROR(value; value_if_error)", "Zwraca wartość zastępczą, gdy formuła zwraca błąd.", "Returns a fallback value if the formula evaluates to an error"},
	{"IFNA", "IFNA(value; value_if_na)", "Zwraca wartość zastępczą, gdy formuła zwraca #N/D.", "Returns a fallback value if the formula evaluates to #N/A"},
	{"IFS", "IFS(condition; value; ...)", "Sprawdza wiele warunków po kolei.", "Checks multiple conditions and returns the value for the first one that is true"},
	{"INDEX", "INDEX(range; row; column)", "Zwraca wartość z tabeli na przecięciu wiersza i kolumny.", "Value at the given row/column position within a range"},
	{"INDIRECT", "INDIRECT(ref_text; a1)", "Zwraca odwołanie określone tekstem.", "Returns the reference described by a text string"},
	{"INT", "INT(number)", "Zaokrągla liczbę w dół do najbliższej liczby całkowitej.", "Integer Value"},
	{"INTERCEPT", "INTERCEPT(known_y's; known_x's)", "Zwraca punkt przecięcia linii regresji z osią Y.", "Returns the intercept of the linear regression line"},
	{"INTRATE", "INTRATE(settlement; maturity; investment; redemption; basis)", "Zwraca stopę procentową papieru wartościowego.", "Returns the interest rate for a fully invested security"},
	{"IPMT", "IPMT(rate; per; nper; pv; fv; type)", "Zwraca część odsetkową raty dla okresu.", "Returns the interest payment for an investment for a given period"},
	{"IRR", "IRR(estimate; flows)", "Oblicza wewnętrzną stopę zwrotu.", "Internal Rate of Return"},
	{"ISBLANK", "ISBLANK(value)", "Sprawdza, czy komórka jest pusta.", "TRUE if the referenced cell is empty"},
	{"ISERROR", "ISERROR(value)", "Sprawdza, czy wartość jest błędem.", "TRUE if the value is any error"},
	{"ISEVEN", "ISEVEN(number)", "Zwraca PRAWDA, jeśli liczba jest parzysta.", "Returns TRUE if the number is even"},
	{"ISFORMULA", "ISFORMULA(reference:reference)", "Sprawdza, czy komórka zawiera formułę.", "TRUE if the referenced cell contains a formula"},
	{"ISLOGICAL", "ISLOGICAL(value)", "Sprawdza, czy wartość jest logiczna.", "Returns TRUE if the value is a logical value"},
	{"ISNA", "ISNA(value)", "Sprawdza, czy wartość jest błędem #N/D.", "TRUE if the value is #N/A"},
	{"ISNONTEXT", "ISNONTEXT(value)", "Sprawdza, czy wartość nie jest tekstem.", "Returns TRUE if the value is not text"},
	{"ISNUMBER", "ISNUMBER(value)", "Sprawdza, czy komórka zawiera liczbę.", "Sprawdza, czy komórka zawiera liczbę."},
	{"ISO.CEILING", "ISO.CEILING(number; [significance])", "Zaokrągla liczbę w górę (standard ISO).", "Zaokrągla liczbę w górę (standard ISO)."},
	{"ISODD", "ISODD(number)", "Zwraca PRAWDA, jeśli liczba jest nieparzysta.", "Returns TRUE if the number is odd"},
	{"ISOWEEKNUM", "ISOWEEKNUM(date)", "Zwraca numer tygodnia ISO w roku.", "Zwraca numer tygodnia ISO w roku."},
	{"ISTEXT", "ISTEXT(expression)", "Sprawdza, czy komórka zawiera tekst.", "Text Value Test"},
	{"KURT", "KURT(number1; number2; ...)", "Zwraca kurtozę zbioru danych.", "Returns the kurtosis of a distribution"},
	{"LARGE", "LARGE(array; k)", "Zwraca k-tą co do wielkości wartość w zbiorze.", "K-th largest value in a data set"},
	{"LCM", "LCM(number1; number2; ...)", "Zwraca najmniejszą wspólną wielokrotność.", "Returns the least common multiple"},
	{"LEFT", "LEFT(string; numchars)", "Zwraca znaki od początku tekstu.", "Left Substring"},
	{"LEN", "LEN(text)", "Zwraca długość ciągu tekstowego.", "Zwraca długość ciągu tekstowego."},
	{"LN", "LN(number)", "Zwraca logarytm naturalny liczby.", "Natural Log"},
	{"LOG", "LOG(number)", "Zwraca logarytm liczby.", "Log Base 10"},
	{"LOG10", "LOG10(...)", "Zwraca logarytm dziesiętny liczby.", "Zwraca logarytm dziesiętny liczby."},
	{"LOGNORM.DIST", "LOGNORM.DIST(x; mean; standard_dev; cumulative)", "Zwraca rozkład logarytmiczno-normalny.", "Returns the cumulative lognormal distribution"},
	{"LOGNORMDIST", "LOGNORMDIST(...)", "LOGNORMDIST", "LOGNORMDIST"},
	{"LOWER", "LOWER(text)", "Zamienia litery w tekście na małe.", "Converts text to lower case"},
	{"MATCH", "MATCH(value; range; match_type)", "Zwraca względną pozycję elementu w zakresie.", "Relative position of a value within a range"},
	{"MAX", "MAX(list)", "Zwraca największą wartość ze zbioru.", "Maximum Value"},
	{"MAXIFS", "MAXIFS(max_range; criteria_range1; criteria1; ...)", "Zwraca największą wartość spełniającą wiele kryteriów.", "Largest value among cells that meet multiple criteria"},
	{"MEDIAN", "MEDIAN(list)", "Zwraca medianę (wartość środkową) podanych liczb.", "Median (middle value) of a list of numbers"},
	{"MID", "MID(string; startchar; numchars)", "Wyciąga fragment tekstu ze środka.", "Extract a Substring"},
	{"MIN", "MIN(list)", "Zwraca najmniejszą wartość ze zbioru.", "Minimum Value"},
	{"MINIFS", "MINIFS(min_range; criteria_range1; criteria1; ...)", "Zwraca najmniejszą wartość spełniającą wiele kryteriów.", "Smallest value among cells that meet multiple criteria"},
	{"MINUTE", "MINUTE(time)", "Zwraca minutę (0–59) z wartości czasu.", "Minute of the Hour"},
	{"MIRR", "MIRR(values; finance_rate; reinvest_rate)", "Zwraca zmodyfikowaną wewnętrzną stopę zwrotu.", "Returns the modified internal rate of return"},
	{"MOD", "MOD(number; base)", "Zwraca resztę z dzielenia.", "Numeric Modulus"},
	{"MODE", "MODE(list)", "Zwraca najczęściej występującą wartość w zbiorze.", "Most frequently occurring value in a list of numbers"},
	{"MODE.SNGL", "MODE.SNGL(number1; number2; ...)", "Zwraca najczęściej występującą wartość w zbiorze.", "Zwraca najczęściej występującą wartość w zbiorze."},
	{"MONTH", "MONTH(date)", "Zwraca miesiąc (1–12) dla podanej daty.", "Month of the Year"},
	{"MROUND", "MROUND(number; multiple)", "Zaokrągla liczbę do żądanej wielokrotności.", "Returns a number rounded to the desired multiple"},
	{"MULTINOMIAL", "MULTINOMIAL(number1; number2; ...)", "Zwraca współczynnik wielomianowy zbioru liczb.", "Returns the multinomial of a set of numbers"},
	{"N", "N(value)", "Konwertuje wartość na liczbę.", "Returns a value converted to a number"},
	{"NA", "NA()", "Zwraca wartość błędu #N/D (niedostępne).", "Not Available Value"},
	{"NEGBINOM.DIST", "NEGBINOM.DIST(number_f; number_s; probability_s; cumulative)", "Zwraca ujemny rozkład dwumianowy.", "Returns the negative binomial distribution"},
	{"NETWORKDAYS", "NETWORKDAYS(start_date; end_date; holidays)", "Zwraca liczbę pełnych dni roboczych między datami.", "Number of whole working days between two dates, excluding weekends and optional holidays"},
	{"NOMINAL", "NOMINAL(effect_rate; npery)", "Zwraca roczną nominalną stopę procentową.", "Returns the annual nominal interest rate"},
	{"NORM.DIST", "NORM.DIST(x; mean; standard_dev; cumulative)", "Zwraca skumulowany rozkład normalny.", "Returns the normal cumulative distribution"},
	{"NORM.INV", "NORM.INV(probability; mean; standard_dev)", "Zwraca odwrotność rozkładu normalnego.", "Returns the inverse of the normal cumulative distribution"},
	{"NORM.S.DIST", "NORM.S.DIST(z; cumulative)", "Zwraca standardowy rozkład normalny.", "Returns the standard normal cumulative distribution"},
	{"NORM.S.INV", "NORM.S.INV(probability)", "Zwraca odwrotność standardowego rozkładu normalnego.", "Returns the inverse of the standard normal cumulative distribution"},
	{"NOT", "NOT(logical)", "Odwraca wartość logiczną argumentu.", "Reverses the logical value of its argument"},
	{"NOW", "NOW()", "Zwraca bieżącą datę i godzinę.", "Current Date and Time"},
	{"NPER", "NPER(rate; pmt; pv; fv; type)", "Zwraca liczbę okresów dla inwestycji lub pożyczki.", "Returns the number of periods for an investment"},
	{"NPV", "NPV(rate; flows)", "Oblicza wartość bieżącą netto przepływów pieniężnych.", "Net Present Value"},
	{"NUM2C", "NUM2C(number)", "Konwertuje liczbę na tekst.", "Number to Text String"},
	{"NUMBERVALUE", "NUMBERVALUE(text; decimal_separator; group_separator)", "Konwertuje tekst na liczbę niezależnie od ustawień regionalnych.", "Converts text to number in a locale-independent manner"},
	{"NUMPAGES", "NUMPAGES()", "Zwraca łączną liczbę stron dokumentu.", "Number of Pages"},
	{"OCT2DEC", "OCT2DEC(number)", "Konwertuje liczbę ósemkową na dziesiętną.", "Converts an octal number to decimal"},
	{"ODD", "ODD(number)", "Zaokrągla liczbę w górę do najbliższej liczby nieparzystej.", "Rounds a number up to the nearest odd integer"},
	{"OFFSET", "OFFSET(range; voffset; hoffset)", "Zwraca odwołanie przesunięte o zadaną liczbę wierszy i kolumn.", "Cell Offset"},
	{"OR", "OR(list)", "Zwraca PRAWDA, jeśli dowolny argument jest prawdziwy.", "Logical Or"},
	{"PAGE", "PAGE()", "Zwraca numer bieżącej strony.", "Page Number"},
	{"PDURATION", "PDURATION(rate; pv; fv)", "Zwraca liczbę okresów potrzebnych inwestycji do osiągnięcia wartości.", "Returns the number of periods required by an investment to reach a specified value"},
	{"PERCENTILE", "PERCENTILE(array; k)", "Zwraca k-ty percentyl wartości w zakresie.", "Returns the k-th percentile of values in a range"},
	{"PERCENTILE.EXC", "PERCENTILE.EXC(array; k)", "Zwraca k-ty percentyl wartości (wyłącznie).", "Returns the k-th percentile of values in a range (exclusive)"},
	{"PERCENTILE.INC", "PERCENTILE.INC(array; k)", "Zwraca k-ty percentyl wartości (włącznie).", "Zwraca k-ty percentyl wartości (włącznie)."},
	{"PERCENTRANK", "PERCENTRANK(...)", "PERCENTRANK", "PERCENTRANK"},
	{"PERCENTRANK.INC", "PERCENTRANK.INC(array; x; significance)", "Zwraca rangę procentową wartości w zbiorze.", "Returns the percentage rank of a value in a data set"},
	{"PERMUT", "PERMUT(number; number_chosen)", "Zwraca liczbę permutacji dla danej liczby obiektów.", "Returns the number of permutations for a given number of objects"},
	{"PI", "PI()", "Zwraca wartość liczby Pi (3,14159265358979).", "π (Pi)"},
	{"PMT", "PMT(principal; rate; term)", "Oblicza stałą ratę kredytu lub pożyczki.", "Payment"},
	{"POISSON.DIST", "POISSON.DIST(x; mean; cumulative)", "Zwraca rozkład Poissona.", "Returns the Poisson distribution"},
	{"POWER", "POWER(number; power)", "Podnosi liczbę do podanej potęgi.", "Number raised to a power"},
	{"PPMT", "PPMT(rate; per; nper; pv; fv; type)", "Zwraca część kapitałową raty dla zadanego okresu.", "Returns the payment on the principal for an investment"},
	{"PROPER", "PROPER(text)", "Zamienia pierwszą literę każdego słowa na wielką.", "Capitalizes the first letter of each word"},
	{"PV", "PV(pmt; rate; #payments)", "Oblicza wartość bieżącą inwestycji.", "Present Value"},
	{"QUARTILE", "QUARTILE(array; quart)", "Zwraca kwartyl zbioru danych.", "Returns the quartile of a data set"},
	{"QUARTILE.EXC", "QUARTILE.EXC(array; quart)", "Zwraca kwartyl zbioru danych (wyłącznie).", "Returns the quartile of a data set (exclusive)"},
	{"QUARTILE.INC", "QUARTILE.INC(array; quart)", "Zwraca kwartyl zbioru danych (włącznie).", "Zwraca kwartyl zbioru danych (włącznie)."},
	{"QUOTIENT", "QUOTIENT(numerator; denominator)", "Zwraca część całkowitą dzielenia.", "Returns the integer portion of a division"},
	{"RADIANS", "RADIANS(angle)", "Konwertuje stopnie na radiany.", "Converts degrees into radians"},
	{"RAND", "RAND()", "Zwraca losową liczbę z przedziału od 0 do 1.", "Zwraca losową liczbę z przedziału od 0 do 1."},
	{"RANDBETWEEN", "RANDBETWEEN(bottom; top)", "Zwraca losową liczbę całkowitą z podanego zakresu.", "Returns a random integer between the numbers you specify"},
	{"RANK", "RANK(number; ref; order)", "Zwraca pozycję liczby na liście.", "Rank of a number within a list of numbers"},
	{"RANK.AVG", "RANK.AVG(number; ref; order)", "Zwraca średnią pozycję liczby na liście (przy remisach).", "Returns the average rank of a number in a list"},
	{"RANK.EQ", "RANK.EQ(number; ref; [order])", "Zwraca pozycję liczby na liście.", "Zwraca pozycję liczby na liście."},
	{"RATE", "RATE(nper; pmt; pv; fv; type)", "Zwraca stopę procentową na okres dla renty.", "Interest rate per period of an annuity"},
	{"REPLACE", "REPLACE(old_text; start_num; num_chars; new_text)", "Zastępuje część ciągu tekstowego innym tekstem.", "Replaces part of a text string, based on position, with another text string"},
	{"REPT", "REPT(text; number_times)", "Powtarza tekst zadaną liczbę razy.", "Repeats text a given number of times"},
	{"RIGHT", "RIGHT(string; numchars)", "Zwraca określoną liczbę znaków od końca tekstu.", "Right Substring"},
	{"ROMAN", "ROMAN(number; form)", "Konwertuje liczbę arabską na rzymską.", "Converts an arabic numeral to roman, as text"},
	{"ROUND", "ROUND(number; #digits)", "Zaokrągla liczbę do określonej liczby miejsc po przecinku.", "Rounded Value"},
	{"ROUNDDOWN", "ROUNDDOWN(number; num_digits)", "Zaokrągla liczbę w dół (w kierunku zera).", "Rounds a number toward zero to the given number of digits"},
	{"ROUNDUP", "ROUNDUP(number; num_digits)", "Zaokrągla liczbę w górę (od zera).", "Rounds a number away from zero to the given number of digits"},
	{"ROW", "ROW(range)", "Zwraca numer wiersza odwołania.", "Row"},
	{"ROWS", "ROWS(array)", "Zwraca liczbę wierszy w tablicy lub odwołaniu.", "Zwraca liczbę wierszy w tablicy lub odwołaniu."},
	{"RRI", "RRI(nper; pv; fv)", "Zwraca równoważną stopę procentową dla wzrostu inwestycji.", "Returns an equivalent interest rate for the growth of an investment"},
	{"RSQ", "RSQ(known_y's; known_x's)", "Zwraca kwadrat współczynnika korelacji Pearsona (R²).", "Returns the square of the Pearson correlation coefficient"},
	{"SEARCH", "SEARCH(find_text; within_text; start_num)", "Znajduje pozycję tekstu w innym tekście (bez wielkości liter).", "Position of find_text within within_text, case-insensitive"},
	{"SEC", "SEC(number)", "Zwraca secans kąta (w radianach).", "Returns the secant of an angle"},
	{"SECH", "SECH(number)", "Zwraca secans hiperboliczny liczby.", "Returns the hyperbolic secant of an angle"},
	{"SECOND", "SECOND(time)", "Zwraca sekundę (0–59) z wartości czasu.", "Second of the Minute"},
	{"SEQUENCE", "SEQUENCE(rows; columns; start; step)", "Generuje dynamiczną sekwencję kolejnych liczb.", "Generates a sequence of numbers, spilling into a block of cells"},
	{"SERIESSUM", "SERIESSUM(x; n; m; coefficients)", "Zwraca sumę szeregu potęgowego.", "Returns the sum of a power series"},
	{"SIGN", "SIGN(number)", "Zwraca znak liczby (1, 0 lub -1).", "Sign"},
	{"SIN", "SIN(number)", "Zwraca sinus kąta (w radianach).", "Sine"},
	{"SINH", "SINH(number)", "Zwraca sinus hiperboliczny liczby.", "Returns the hyperbolic sine of a number"},
	{"SKEW", "SKEW(number1; number2; ...)", "Zwraca skośność rozkładu.", "Returns the skewness of a distribution"},
	{"SLN", "SLN(cost; salvage; life)", "Oblicza amortyzację liniową na jeden okres.", "Returns the straight-line depreciation of an asset for one period"},
	{"SLOPE", "SLOPE(known_y's; known_x's)", "Zwraca nachylenie linii regresji liniowej.", "Returns the slope of the linear regression line"},
	{"SMALL", "SMALL(array; k)", "Zwraca k-tą najmniejszą wartość w zbiorze.", "K-th smallest value in a data set"},
	{"SORT", "SORT(array; sort_index; sort_order)", "Sortuje zawartość zakresu lub tablicy.", "Sorts the rows of a range by a given column"},
	{"SORTBY", "SORTBY(array; by_array; sort_order)", "Sortuje zakres według wartości z innego zakresu.", "Sorts the rows of a range by the values of a separate array"},
	{"SOYD", "SOYD(inv; residual; term; period)", "Oblicza amortyzację metodą sumy cyfr lat.", "Sum of the Years' Digits"},
	{"SQRT", "SQRT(number)", "Zwraca pierwiastek kwadratowy liczby.", "Square Root"},
	{"SQRTPI", "SQRTPI(number)", "Zwraca pierwiastek kwadratowy iloczynu (liczba * pi).", "Returns the square root of (number * pi)"},
	{"STANDARDIZE", "STANDARDIZE(x; mean; standard_dev)", "Zwraca wartość znormalizowaną (Z-score).", "Returns a normalized value"},
	{"STDEV", "STDEV(number1; number2; ...)", "Szacuje odchylenie standardowe na podstawie próbki.", "Szacuje odchylenie standardowe na podstawie próbki."},
	{"STDEV.P", "STDEV.P(number1; number2; ...)", "Oblicza odchylenie standardowe dla całej populacji.", "Calculates standard deviation based on the entire population"},
	{"STDEV.S", "STDEV.S(number1; number2; ...)", "Szacuje odchylenie standardowe na podstawie próbki.", "Estimates standard deviation based on a sample"},
	{"SUBSTITUTE", "SUBSTITUTE(text; old_text; new_text; instance_num)", "Zastępuje wystąpienia starego tekstu nowym tekstem.", "Replaces occurrences of a given text with another text"},
	{"SUBTOTAL", "SUBTOTAL(function_num; ref1; ...)", "Zwraca sumę częściową z listy lub bazy danych.", "Aggregate (sum, average, count, max or min) of one or more ranges"},
	{"SUM", "SUM(list)", "Dodaje wszystkie liczby w zakresie komórek.", "Sum"},
	{"SUMIF", "SUMIF(range; criteria; sum_range)", "Sumuje komórki spełniające podane kryterium.", "Sum of cells matching a criteria"},
	{"SUMIFS", "SUMIFS(sum_range; criteria_range1; criteria1; ...)", "Sumuje komórki spełniające wiele kryteriów.", "Adds cells specified by a given set of conditions or criteria"},
	{"SUMPRODUCT", "SUMPRODUCT(array1; array2; ...)", "Zwraca sumę iloczynów odpowiadających sobie elementów.", "Sums the products of corresponding ranges or arrays"},
	{"SUMSQ", "SUMSQ(number1; number2; ...)", "Zwraca sumę kwadratów argumentów.", "Returns the sum of the squares of the arguments"},
	{"SUMX2MY2", "SUMX2MY2(array_x; array_y)", "Zwraca sumę różnic kwadratów odpowiadających wartości.", "Returns the sum of the difference of squares of corresponding values"},
	{"SUMX2PY2", "SUMX2PY2(array_x; array_y)", "Zwraca sumę sum kwadratów odpowiadających wartości.", "Returns the sum of the sum of squares of corresponding values"},
	{"SUMXMY2", "SUMXMY2(array_x; array_y)", "Zwraca sumę kwadratów różnic odpowiadających wartości.", "Returns the sum of squares of differences of corresponding values"},
	{"SWITCH", "SWITCH(expression; value1; result1; ...)", "Porównuje wyrażenie z listą wartości i zwraca wynik.", "Compares an expression against a list of values and returns the matching result"},
	{"SYD", "SYD(cost; salvage; life; per)", "Oblicza amortyzację metodą sumy cyfr lat.", "Returns the sum-of-years' digits depreciation of an asset"},
	{"T", "T(value)", "Zwraca tekst, jeśli argument jest tekstem.", "Converts its arguments to text"},
	{"T.DIST", "T.DIST(x; deg_freedom; cumulative)", "Zwraca rozkład t-Studenta.", "Returns the Student's t-distribution"},
	{"T.DIST.2T", "T.DIST.2T(x; deg_freedom)", "Zwraca dwustronny rozkład t-Studenta.", "Returns the two-tailed Student's t-distribution"},
	{"T.DIST.RT", "T.DIST.RT(x; deg_freedom)", "Zwraca prawostronny rozkład t-Studenta.", "Returns the right-tailed Student's t-distribution"},
	{"TAN", "TAN(angle)", "Zwraca tangens kąta (w radianach).", "Tangent"},
	{"TANH", "TANH(number)", "Zwraca tangens hiperboliczny liczby.", "Returns the hyperbolic tangent of a number"},
	{"TDIST", "TDIST(...)", "TDIST", "TDIST"},
	{"TEXT", "TEXT(value; format)", "Formatuje liczbę i konwertuje ją na tekst.", "Formats a number as text using the given format"},
	{"TEXTAFTER", "TEXTAFTER(text; delimiter; instance_num)", "Zwraca tekst po podanym ograniczniku.", "Returns text that occurs after a given character or string"},
	{"TEXTBEFORE", "TEXTBEFORE(text; delimiter; instance_num)", "Zwraca tekst przed podanym ogranicznikiem.", "Returns text that occurs before a given character or string"},
	{"TEXTJOIN", "TEXTJOIN(delimiter; ignore_empty; text1; ...)", "Łączy teksty z zakresu z użyciem separatora.", "Joins two or more text values with a delimiter between them"},
	{"TIME", "TIME(hour; minute; second)", "Tworzy czas z godziny, minuty i sekundy.", "Time"},
	{"TIME2C", "TIME2C(time)", "Konwertuje czas na tekst.", "Date & Time to Text String"},
	{"TODAY", "TODAY()", "Zwraca bieżącą datę systemową.", "Current date"},
	{"TRIM", "TRIM(text)", "Usuwa zbędne spacje z tekstu.", "Removes leading/trailing spaces and collapses internal runs of spaces"},
	{"TRIMMEAN", "TRIMMEAN(array; percent)", "Zwraca średnią wnętrza zbioru danych.", "Returns the mean of the interior of a data set"},
	{"TRUE", "TRUE()", "Zwraca wartość logiczną PRAWDA.", "Logical True"},
	{"TRUNC", "TRUNC(number; num_digits)", "Obcina liczbę do części całkowitej.", "Truncates a number to an integer"},
	{"UNICHAR", "UNICHAR(number)", "Zwraca znak Unicode odpowiadający kodowi.", "Returns the Unicode character referenced by the given numeric value"},
	{"UNICODE", "UNICODE(text)", "Zwraca kod Unicode pierwszego znaku tekstu.", "Returns the number (code point) corresponding to the first character"},
	{"UNIQUE", "UNIQUE(array)", "Zwraca listę unikatowych wartości z zakresu.", "Returns the distinct values from an array, in order of first appearance"},
	{"UPPER", "UPPER(text)", "Zamienia litery w tekście na wielkie.", "Converts text to upper case"},
	{"VALUE", "VALUE(text)", "Konwertuje tekst reprezentujący liczbę na liczbę.", "Converts a text string that represents a number to a number"},
	{"VALUETOTEXT", "VALUETOTEXT(value; format)", "Konwertuje dowolną wartość na tekst.", "Returns text from any specified value"},
	{"VAR", "VAR(number1; number2; ...)", "Szacuje wariancję na podstawie próbki.", "Szacuje wariancję na podstawie próbki."},
	{"VAR.P", "VAR.P(number1; number2; ...)", "Oblicza wariancję dla całej populacji.", "Calculates variance based on the entire population"},
	{"VAR.S", "VAR.S(number1; number2; ...)", "Szacuje wariancję na podstawie próbki.", "Estimates variance based on a sample"},
	{"VDB", "VDB(cost; salvage; life; start_period; end_period; factor; no_switch)", "Oblicza amortyzację metodą zmiennej degresywnej.", "Returns depreciation using variable declining balance"},
	{"VINDEX", "VINDEX(value; column)", "Zwraca wartość z kolumny w tabeli pionowej.", "Vertical Index Lookup"},
	{"VLOOKUP", "VLOOKUP(value; column; offset)", "Wyszukuje wartość w pierwszej kolumnie tabeli.", "Vertical Value Lookup"},
	{"WEEKDAY", "WEEKDAY(date)", "Zwraca dzień tygodnia dla podanej daty.", "Zwraca dzień tygodnia dla podanej daty."},
	{"WEEKNUM", "WEEKNUM(date; return_type)", "Zwraca numer tygodnia w roku (21 = ISO-8601).", "Returns the week number of a specific date"},
	{"WEIBULL.DIST", "WEIBULL.DIST(x; alpha; beta; cumulative)", "Zwraca rozkład Weibulla.", "Returns the Weibull distribution"},
	{"WORKDAY", "WORKDAY(start_date; days; holidays)", "Zwraca datę oddaloną o zadaną liczbę dni roboczych.", "Date that is a given number of working days before/after a start date, excluding weekends and optional holidays"},
	{"XLOOKUP", "XLOOKUP(lookup_value; lookup_array; return_array)", "Nowoczesne wyszukiwanie w dowolnej kolumnie lub wierszu.", "Searches a range for a match and returns the corresponding value from another range"},
	{"XMATCH", "XMATCH(lookup_value; lookup_array; match_mode; search_mode)", "Zwraca względną pozycję elementu w zakresie.", "Searches a range for a match and returns its relative position"},
	{"XNPV", "XNPV(rate; values; dates)", "Zwraca wartość bieżącą netto dla nieregularnych przepływów.", "Returns the net present value for a schedule of cash flows"},
	{"XOR", "XOR(logical1; ...)", "Zwraca logiczną alternatywę rozłączną (XOR).", "TRUE if an odd number of arguments are TRUE"},
	{"YEAR", "YEAR(date)", "Zwraca rok dla podanej daty.", "Year"},
	{"YEARFRAC", "YEARFRAC(start_date; end_date; basis)", "Zwraca ułamek roku między dwiema datami.", "Returns the year fraction representing the number of whole days between dates"},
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
	bool isPl = (BString(B_TRANSLATE("Cerca:")).FindFirst("Szukaj") >= 0);
	struct { const char* a; const char* b; } kCompat[] = {
		{"FDIST","F.DIST.RT"},{"TDIST","T.DIST.RT"},{"CHIDIST","CHISQ.DIST.RT"},
		{"COVAR","COVARIANCE.P"},{"CONFIDENCE","CONFIDENCE.NORM"},{"LOGNORMDIST","LOGNORM.DIST"},{"PERCENTRANK","PERCENTRANK.INC"}
	};
	for (size_t i = 0; i < sizeof(kEngineFuncMeta)/sizeof(kEngineFuncMeta[0]); i++) {
		const char* raw = kEngineFuncMeta[i].name;
		bool exists = false;
		for (size_t k = 0; k < sFullCatalog.size(); k++) {
			if (sFullCatalog[k].name.ICompare(raw) == 0) { exists = true; break; }
		}
		if (exists) continue;
		FullFuncEntry e;
		e.name = raw;
		e.cat = GuessFuncCategory(e.name);
		e.sig = kEngineFuncMeta[i].sig;
		BString inner(e.sig);
		int32 lp = inner.FindFirst('('), rp = inner.FindLast(')');
		if (lp >= 0 && rp > lp + 1) inner.CopyInto(e.argsDefault, lp + 1, rp - lp - 1);
		const char* dPl = kEngineFuncMeta[i].descPl; const char* dEn = kEngineFuncMeta[i].descEn;
		for (size_t c = 0; c < sizeof(kCompat)/sizeof(kCompat[0]); c++) {
			if (strcasecmp(raw, kCompat[c].a) == 0) {
				for (size_t m = 0; m < sizeof(kEngineFuncMeta)/sizeof(kEngineFuncMeta[0]); m++)
					if (strcasecmp(kEngineFuncMeta[m].name, kCompat[c].b) == 0) {
						e.sig = kEngineFuncMeta[m].sig; e.sig.ReplaceFirst(kCompat[c].b, raw);
						dPl = kEngineFuncMeta[m].descPl; dEn = kEngineFuncMeta[m].descEn; break;
					}
			}
		}
		e.desc = isPl ? dPl : dEn;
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

class WrapTextView : public BTextView {
public:
	WrapTextView(const char* name) : BTextView(name) {}
	virtual void FrameResized(float w, float h) { BTextView::FrameResized(w, h); SetTextRect(BRect(0, 0, w, h)); }
};

FunctionWizardWindow::FunctionWizardWindow(BMessenger target, const char* defaultRange)
	: BWindow(BRect(180, 140, 720, 530), B_TRANSLATE("Inserisci funzione (fx)"),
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
	scroll->SetExplicitMinSize(BSize(500, 160));

	fSignatureView = new BStringView("sig", "");
	fSignatureView->SetFont(be_bold_font);
	fSignatureView->SetTruncation(B_TRUNCATE_END);
	fSignatureView->SetExplicitMinSize(BSize(100, B_SIZE_UNSET));
	fSignatureView->SetExplicitMaxSize(BSize(500, B_SIZE_UNSET));

	BView* descHolder = new BView("descHolder", 0);
	descHolder->SetViewColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	descHolder->SetExplicitPreferredSize(BSize(500, 38));
	descHolder->SetExplicitMinSize(BSize(500, 38));
	descHolder->SetExplicitMaxSize(BSize(500, 38));
	BTextView* tv = new WrapTextView("desc");
	tv->MoveTo(0, 0); tv->ResizeTo(500, 38);
	tv->MakeEditable(false); tv->MakeSelectable(false); tv->SetWordWrap(true);
	tv->SetViewColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	rgb_color tc = ui_color(B_PANEL_TEXT_COLOR); tv->SetFontAndColor(be_plain_font, B_FONT_ALL, &tc);
	tv->SetTextRect(BRect(0, 0, 500, 38));
	descHolder->AddChild(tv);
	fDescView = (BStringView*)tv;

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
		.Add(descHolder)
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
	if (sel < 0) { fSignatureView->SetText(""); ((BTextView*)fDescView)->SetText(""); fArgsBox->SetText(""); return; }
	int idx = ((FuncItem*)fFuncList->ItemAt(sel))->fIdx;
	fSignatureView->SetText(sFullCatalog[idx].sig);
	((BTextView*)fDescView)->SetText(sFullCatalog[idx].desc.String());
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
