/*
	Copyright 1996, 1997, 1998, 2000
	        Hekkelman Programmatuur B.V.  All rights reserved.
	
	Redistribution and use in source and binary forms, with or without
	modification, are permitted provided that the following conditions are met:
	1. Redistributions of source code must retain the above copyright notice,
	   this list of conditions and the following disclaimer.
	2. Redistributions in binary form must reproduce the above copyright notice,
	   this list of conditions and the following disclaimer in the documentation
	   and/or other materials provided with the distribution.
	3. All advertising materials mentioning features or use of this software
	   must display the following acknowledgement:
	   
	    This product includes software developed by Hekkelman Programmatuur B.V.
	
	4. The name of Hekkelman Programmatuur B.V. may not be used to endorse or
	   promote products derived from this software without specific prior
	   written permission.
	
	THIS SOFTWARE IS PROVIDED ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES,
	INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND
	FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL
	AUTHORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
	EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
	PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
	OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
	WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
	OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
	ADVISED OF THE POSSIBILITY OF SUCH DAMAGE. 
*/

type 'Func'
{
	array {
		cstring[10];
		integer;
		integer;
		integer;
	}
};

resource 'Func' (128, "Functions")
{
	{
		"ABS", 1, 0, 4,
		"ACOS", 1, 1, 4,
		"ANNUITY", 2, 2, 3,
		"ASC", 1, 3, 6,
		"ASIN", 1, 4, 4,
		"ATAN", 1, 5, 4,
		"AVG", 65535, 6, 5,
		"CEILING", 1, 7, 5,
		"CELL", 2, 8, 1,
		"CHOOSE", 65534, 9, 7,
		"CHR", 1, 10, 6,
		"COLUMN", 1, 11, 1,
		"COMPOUND", 2, 12, 3,
		"COS", 1, 13, 4,
		"COT", 1, 14, 4,
		"COUNT", 65535, 15, 5,
		"DATE", 3, 16, 2,
		"DAY", 1, 17, 2,
		"DB", 4, 18, 3,
		"DOCUMENT", 0, 19, 1,
		"DOW", 1, 20, 2,
		"ERR", 0, 21, 7,
		"ERROR", 1, 22, 7,
		"EXP", 1, 23, 4,
		"FALSE", 0, 24, 7,
		"FLOOR", 1, 25, 5,
		"FRAC", 1, 26, 4,
		"FV", 3, 27, 3,
		"HINDEX", 2, 28, 1,
		"HLOOKUP", 65535, 29, 1, // 65535 = quarto argomento (corrispondenza esatta) opzionale, Fase 13
		"HOUR", 1, 30, 2,
		"IF", 65535, 31, 7, // 65535 = terzo argomento (valore_se_falso) opzionale, come in Excel -- IFFunction (Fase 13/14, Functions.spreadsheet.cpp) gestisce gia' argCnt==2 correttamente, era gia' pronta in attesa di questo cambiamento
		"IFERR", 65535, 32, 7, // 65535 = secondo/terzo argomento gestiti entrambi da IFERRFunction, Fase 13
		"INT", 1, 33, 4,
		"IRR", 2, 34, 3,
		"ISNULL", 1, 35, 7,
		"ISNUM", 1, 36, 7,
		"ISTEXT", 1, 37, 7,
		"LEFT", 2, 38, 6,
		"LENGTH", 1, 39, 6,
		"LN", 1, 40, 4,
		"LOG", 1, 41, 4,
		"MAX", 65535, 42, 5,
		"MID", 3, 43, 6,
		"MIN", 65535, 44, 5,
		"MINUTE", 1, 45, 2,
		"MOD", 2, 46, 4,
		"MONTH", 1, 47, 2,
		"NA", 0, 48, 7,
		"NCOLS", 1, 49, 1,
		"NOW", 0, 50, 2,
		"NPV", 2, 51, 3,
		"NROWS", 1, 52, 1,
		"NUM2C", 1, 53, 6,
		"NUMPAGES", 0, 54, 1,
		"OFFSET", 65535, 55, 1, // 65535 = 4o/5o argomento (altezza/larghezza) opzionale, come in Excel -- OFFSETFunction (Functions.spreadsheet.cpp) gia' aggiornata per gestirli
		"PAGE", 0, 56, 1,
		"PI", 0, 57, 4,
		"PMT", 3, 58, 3,
		"PV", 3, 59, 3,
		"RANDOM", 1, 60, 4,
		"RIGHT", 2, 61, 6,
		"ROUND", 2, 62, 5,
		"ROW", 1, 63, 1,
		"SECOND", 1, 64, 2,
		"SIGN", 1, 65, 4,
		"SIN", 1, 66, 4,
		"SL", 3, 67, 3,
		"SOYD", 4, 68, 3,
		"SQRT", 1, 69, 4,
		"STDDEV", 65535, 70, 5,
		"SUM", 65535, 71, 5,
		"TAN", 1, 72, 4,
		"TIME", 3, 73, 2,
		"TIME2C", 1, 74, 6,
		"VARIANCE", 65535, 75, 5,
		"VINDEX", 2, 76, 1,
		"VLOOKUP", 65535, 77, 1, // 65535 = quarto argomento (corrispondenza esatta) opzionale, Fase 13
		"YEAR", 1, 78, 2,
		"TRUE", 0, 79, 7,
		"OR", 65535, 80, 7,
		"AND", 65535, 81, 7,
		"POWER", 2, 82, 4,
		"DEC2HEX", 2, 83, 8,
		"ATAN2", 2, 84, 4,
		"COUNTA", 65535, 85, 5, //check max argument quantity !!!
		"SUMIF", 65535, 86, 5,
		"COUNTIF", 2, 87, 5,
		"AVERAGEIF", 65535, 88, 5,
		"TRIM", 1, 89, 6,
		"UPPER", 1, 90, 6,
		"LOWER", 1, 91, 6,
		"PROPER", 1, 92, 6,
		"FIND", 65535, 93, 6,
		"SEARCH", 65535, 94, 6,
		"CONCAT", 65535, 95, 6,
		"MEDIAN", 65535, 96, 5,
		"MODE", 65535, 97, 5,
		// Nome standard Excel (IFERR sopra e' quello storico di Sum-It,
		// mai usato da un file XLSX vero): stessa IFERRFunction, non una
		// nuova implementazione -- vedi Functions.h/FunctionUtils.cpp.
		// Bug reale scoperto su un file reale: ogni cella con IFERROR(...)
		// veniva mostrata come testo grezzo della formula invece del
		// valore calcolato, perche' "IFERROR" non esisteva affatto nella
		// tabella (l'analisi grammaticale falliva con "funzione sconosciuta").
		"IFERROR", 65535, 98, 7,
		// INDEX/MATCH (Fase 13): non HINDEX/VINDEX sopra, che
		// nonostante il nome fanno una ricerca in stile MATCH
		// approssimato -- vedi il commento su INDEXFunction in
		// Functions.spreadsheet.cpp.
		"INDEX", 65535, 99, 1,
		"MATCH", 65535, 100, 1,
		// XLOOKUP/IFS (Fase 14): vedi il commento su kXLOOKUPFuncNr in
		// Functions.h. 65535 = numero di argomenti variabile, come
		// VLOOKUP/HLOOKUP sopra -- XLOOKUP accetta da 3 a 6 argomenti
		// (gli ultimi tre opzionali), IFS da 2 in su (coppie
		// condizione/valore).
		"XLOOKUP", 65535, 101, 1,
		"IFS", 65535, 102, 7,
		// COUNTIFS (Fase 14): vedi il commento su kCOUNTIFSFuncNr in
		// Functions.h. 65535 = numero di coppie intervallo/criterio
		// variabile, come SUMIF/COUNTIF sopra.
		"COUNTIFS", 65535, 103, 5,
		// ROUNDUP/ROUNDDOWN/TEXT (Fase 14): vedi il commento su
		// kROUNDUPFuncNr in Functions.h. Due argomenti esatti (numero,
		// cifre), come ROUND gia' esistente.
		"ROUNDUP", 2, 104, 5,
		"ROUNDDOWN", 2, 105, 5,
		"TEXT", 2, 106, 6,
		// NOT/XOR/SWITCH/IFNA/ISBLANK/ISERROR/ISNA/ISFORMULA (Fase 26,
		// vedi ROADMAP.md "v3.0 Consolidation"): assenti dalle funzioni
		// originali di Sum-It, mancanti confrontando la tabella con
		// l'elenco standard di Excel. 65535 = numero di argomenti
		// variabile (XOR da 1 in su, SWITCH da 3 in su).
		"NOT", 1, 107, 7,
		"XOR", 65535, 108, 7,
		"SWITCH", 65535, 109, 7,
		"IFNA", 2, 110, 7,
		"ISBLANK", 1, 111, 7,
		"ISERROR", 1, 112, 7,
		"ISNA", 1, 113, 7,
		"ISFORMULA", 1, 114, 7,
		// SUBSTITUTE/REPLACE/REPT/TEXTJOIN/VALUE/EXACT (Fase 26, vedi
		// ROADMAP.md "v3.0 Consolidation"). "SUBST" (non "SUBSTITUTE",
		// 10 caratteri, non entra nel campo a lunghezza fissa): alias
		// diretto in GetFunctionNr (Utils.cpp), stesso principio di
		// CEILING.MATH/CONCATENATE/LOG10 -- funziona anche digitato
		// come "SUBST()" direttamente, non solo come alias, ma non e'
		// un nome Excel vero quindi non e' un problema.
		"SUBST", 65535, 115, 6,
		"REPLACE", 4, 116, 6,
		"REPT", 2, 117, 6,
		"TEXTJOIN", 65535, 118, 6,
		"VALUE", 1, 119, 6,
		"EXACT", 2, 120, 6,
		// TODAY/NETWORKDAYS/WORKDAY/EDATE/EOMONTH/DATEDIF (Fase 26, vedi
		// ROADMAP.md "v3.0 Consolidation"). "NETDAYS" (non
		// "NETWORKDAYS", 11 caratteri, non entra nel campo a lunghezza
		// fissa): alias diretto in GetFunctionNr (Utils.cpp), stesso
		// principio di SUBSTITUTE/"SUBST" sopra.
		"TODAY", 0, 121, 2,
		"NETDAYS", 65535, 122, 2,
		"WORKDAY", 65535, 123, 2,
		"EDATE", 2, 124, 2,
		"EOMONTH", 2, 125, 2,
		"DATEDIF", 3, 126, 2,
		// SUMPRODUCT/AVERAGEIFS/MAXIFS/MINIFS/RANK/LARGE/SMALL/SUBTOTAL
		// (Fase 26, vedi ROADMAP.md "v3.0 Consolidation"). "SUMPROD"/
		// "AVGIFS" (non "SUMPRODUCT"/"AVERAGEIFS", 10 caratteri
		// entrambi, non entrano nel campo a lunghezza fissa): alias
		// diretti in GetFunctionNr (Utils.cpp), stesso principio di
		// SUBSTITUTE/NETWORKDAYS sopra.
		"SUMPROD", 65535, 127, 4,
		"AVGIFS", 65535, 128, 5,
		"MAXIFS", 65535, 129, 5,
		"MINIFS", 65535, 130, 5,
		"RANK", 65535, 131, 5,
		"LARGE", 2, 132, 5,
		"SMALL", 2, 133, 5,
		"SUBTOTAL", 65535, 134, 5,
		// INDIRECT/ADDRESS/XMATCH (Fase 26, vedi ROADMAP.md "v3.0
		// Consolidation"), ultima infornata di funzioni mancanti.
		// Nessun alias necessario: tutti e tre entrano nel campo a
		// lunghezza fissa.
		"INDIRECT", 65535, 135, 1,
		"ADDRESS", 65535, 136, 1,
		"XMATCH", 65535, 137, 1,
		// SEQUENCE (Fase 29, vedi ROADMAP.md "v3.0 Consolidation"):
		// ultimo elemento del backlog, unica funzione "spill" di
		// questa prima versione -- vedi CContainer::ApplySpill in
		// Container.h.
		"SEQUENCE", 65535, 138, 1,
		// RATE (Fase 30, vedi ROADMAP.md "Path to full Excel parity"
		// Tier 1): l'unica delle sei funzioni finanziarie elencate nel
		// roadmap che mancava davvero -- NPV/IRR/PMT/FV/PV erano gia'
		// tutte implementate. 65535 (argCnt variabile): fv e type sono
		// opzionali, come per SEQUENCE/ADDRESS/XMATCH sopra.
		"RATE", 65535, 139, 3,
		// UNIQUE (Fase 34, "Path to full Excel parity" Tier 2): seconda
		// funzione "spill" di Atomo123 dopo SEQUENCE.
		"UNIQUE", 65535, 140, 1,
		// SORT (Fase 34, stesso gruppo di UNIQUE sopra): terza funzione
		// "spill".
		"SORT", 65535, 141, 1,
		// SORTBY (Fase 34, stesso gruppo di SORT sopra): quarta
		// funzione "spill".
		"SORTBY", 65535, 142, 1,
		// FILTER (Fase 34, stesso gruppo di SORTBY sopra): quinta e
		// ultima funzione "spill" di questo gruppo.
		"FILTER", 65535, 143, 1,
		// SUMIFS: genuinamente mancante (nessuna implementazione sotto
		// nessun nome, a differenza di COLUMNS/ROWS che erano solo un
		// alias mancante) -- trovato analizzando un file utente reale
		// (money-manager-2.xlsx, foglio YearlyReport). 65535 (argCnt
		// variabile): l'intervallo da sommare piu' un numero variabile
		// di coppie intervallo/criterio, come COUNTIFS sopra.
		"SUMIFS", 65535, 144, 5,
		// HYPERLINK: genuinamente mancante (nessuna implementazione ne'
		// alias sotto nessun nome) -- trovato analizzando un file utente
		// reale (content-calendar.xlsx). 65535 (argCnt variabile): il
		// secondo argomento (nome descrittivo) e' facoltativo, stesso
		// principio del quarto argomento di HLOOKUP sopra.
		"HYPERLINK", 65535, 145, 6,
		"COUNTBLAN", 1, 146, 5,
		"RANDBETWE", 2, 147, 4,
		"WEEKNUM", 65535, 148, 2,
		"FACT", 1, 149, 4,
		"MROUND", 2, 150, 4,
		"STDEVS", 65535, 151, 5,
		"STDEVP", 65535, 152, 5,
		"VARS", 65535, 153, 5,
		"VARP", 65535, 154, 5,
		"GEOMEAN", 65535, 155, 5,
		"HARMEAN", 65535, 156, 5,
		"DEVSQ", 65535, 157, 5,
		"AVEDEV", 65535, 158, 5,
		"PERCENTIL", 2, 159, 5,
		"QUARTILE", 2, 160, 5,
		"CORREL", 2, 161, 5,
		"SLOPE", 2, 162, 5,
		"INTERCEPT", 2, 163, 5,
		"RSQ", 2, 164, 5,
		"FORECAST", 3, 165, 5,
		"NPER", 65535, 166, 3,
		"IPMT", 65535, 167, 3,
		"PPMT", 65535, 168, 3,
		"EFFECT", 2, 169, 3,
		"NOMINAL", 2, 170, 3,
		"MIRR", 3, 171, 3,
		"XNPV", 3, 172, 3,
		"DAYS", 2, 173, 2,
		"DAYS360", 65535, 174, 2,
		"YEARFRAC", 65535, 175, 2,
		"DEGREES", 1, 176, 4,
		"RADIANS", 1, 177, 4,
		"EVEN", 1, 178, 4,
		"ODD", 1, 179, 4,
		"GCD", 65535, 180, 4,
		"LCM", 65535, 181, 4,
		"COMBIN", 2, 182, 4,
		"PERMUT", 2, 183, 4,
		"TRUNC", 65535, 184, 4,
		"QUOTIENT", 2, 185, 4,
		"SINH", 1, 186, 4,
		"COSH", 1, 187, 4,
		"TANH", 1, 188, 4,
		"ASINH", 1, 189, 4,
		"ACOSH", 1, 190, 4,
		"ATANH", 1, 191, 4,
		"TEXTBEFOR", 65535, 192, 6,
		"TEXTAFTER", 65535, 193, 6,
		"NUMBERVAL", 65535, 194, 6,
		"ISEVEN", 1, 195, 8,
		"ISODD", 1, 196, 8,
		"ISLOGICAL", 1, 197, 8,
		"ISNONTEXT", 1, 198, 8,
		"BIN2DEC", 1, 199, 4,
		"DEC2BIN", 65535, 200, 4,
		"NORMDIST", 4, 201, 5,
		"NORMSDIST", 65535, 202, 5,
		"NORMINV", 3, 203, 5,
		"NORMSINV", 1, 204, 5,
		"EXPONDIST", 3, 205, 5,
		"POISSON", 3, 206, 5,
		"BINOMDIST", 4, 207, 5,
		"WEIBULL", 4, 208, 5,
		"LOGNORMD", 65535, 209, 5,
		"GAMMALN", 1, 210, 5,
		"FISHER", 1, 211, 5,
		"FISHERINV", 1, 212, 5,
		"STANDARDI", 3, 213, 5,
		"CONFIDENC", 3, 214, 5,
		"HEX2DEC", 1, 215, 4,
		"OCT2DEC", 1, 216, 4,
		"DEC2OCT", 65535, 217, 4,
		"BIN2HEX", 65535, 218, 4,
		"HEX2BIN", 65535, 219, 4,
		"CUMIPMT", 6, 220, 3,
		"CUMPRINC", 6, 221, 3,
		"ERF", 65535, 222, 4,
		"ERFC", 1, 223, 4,
		"CHISQDIST", 3, 224, 5, "CHISQRT", 2, 225, 5,
		"TDIST", 3, 226, 5, "TDIST2T", 2, 227, 5, "TDISTRT", 2, 228, 5,
		"FDIST", 4, 229, 5, "FDISTRT", 3, 230, 5,
		"NEGBINOM", 4, 231, 5, "HYPGEOM", 5, 232, 5,
		"PCTEXC", 2, 233, 5, "QUARTEXC", 2, 234, 5, "PCTRANK", 65535, 235, 5,
		"COVARP", 2, 236, 5, "COVARS", 2, 237, 5,
		"SKEW", 65535, 238, 5, "KURT", 65535, 239, 5, "TRIMMEAN", 2, 240, 5,
		"RANKAVG", 65535, 241, 5,
		"CSC", 1, 242, 4, "SEC", 1, 243, 4, "CSCH", 1, 244, 4, "SECH", 1, 245, 4, "COTH", 1, 246, 4,
		"ACOT", 1, 247, 4, "ACOTH", 1, 248, 4, "MULTINOM", 65535, 249, 4,
		"SERIESSUM", 4, 250, 4, "SQRTPI", 1, 251, 4, "BASE", 65535, 252, 4, "DECIMAL", 2, 253, 4,
		"UNICHAR", 1, 254, 6, "UNICODE", 1, 255, 6, "VALTOTXT", 65535, 256, 6, "ARRTOTXT", 65535, 257, 6,
		"T", 1, 258, 6, "N", 1, 259, 8, "DOLLAR", 65535, 260, 6, "FIXED", 65535, 261, 6, "BAHTTEXT", 1, 262, 6,
		"SUMSQ", 65535, 263, 4, "SUMX2MY2", 2, 264, 4, "SUMX2PY2", 2, 265, 4, "SUMXMY2", 2, 266, 4,
		"ROMAN", 65535, 267, 4, "ARABIC", 1, 268, 4, "CEILPREC", 65535, 269, 4, "FLRPREC", 65535, 270, 4,
		"BITAND", 2, 271, 4, "BITOR", 2, 272, 4, "BITXOR", 2, 273, 4, "BITLSHFT", 2, 274, 4, "BITRSHFT", 2, 275, 4,
		"DELTA", 65535, 276, 4, "GESTEP", 65535, 277, 4,
		"SLN", 3, 278, 3, "SYD", 4, 279, 3, "DDB", 65535, 280, 3, "VDB", 65535, 281, 3,
		"FVSCHED", 2, 282, 3, "PDURATION", 3, 283, 3, "RRI", 3, 284, 3,
		"DOLLARDE", 2, 285, 3, "DOLLARFR", 2, 286, 3, "DISC", 65535, 287, 3, "INTRATE", 65535, 288, 3,
		"DSUM", 3, 289, 5, "DAVERAGE", 3, 290, 5, "DCOUNT", 3, 291, 5, "DCOUNTA", 3, 292, 5,
		"DMIN", 3, 293, 5, "DMAX", 3, 294, 5, "DGET", 3, 295, 5, "DSTDEV", 3, 296, 5,
		"DVAR", 3, 297, 5, "DPRODUCT", 3, 298, 5,
		"WRKDYINTL", 65535, 299, 2, "NETWKINTL", 65535, 300, 2,
		"PEARSON", 2, 301, 5, "STEYX", 2, 302, 5, "GAMMADIST", 4, 303, 5,
		"TOCOL", 65535, 304, 1, "TOROW", 65535, 305, 1, "CHOOSECOL", 65535, 306, 1, "CHOOSEROW", 65535, 307, 1,
		"TAKE", 65535, 308, 1, "DROP", 65535, 309, 1, "VSTACK", 65535, 310, 1, "HSTACK", 65535, 311, 1,
		"WRAPROWS", 65535, 312, 1, "WRAPCOLS", 65535, 313, 1, "TEXTSPLIT", 65535, 314, 6,
		"COMPLEX", 65535, 315, 4, "IMABS", 1, 316, 4, "IMREAL", 1, 317, 4, "IMAGINARY", 1, 318, 4,
		"IMARGUMEN", 1, 319, 4, "IMCONJUGA", 1, 320, 4, "IMSUM", 65535, 321, 4, "IMSUB", 2, 322, 4,
		"IMPRODUCT", 65535, 323, 4, "IMDIV", 2, 324, 4, "IMPOWER", 2, 325, 4, "IMSQRT", 1, 326, 4, "IMEXP", 1, 327, 4
	}
};
