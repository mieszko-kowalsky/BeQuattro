#include <algorithm>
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
/*
	Functions.math.c
	
	Copyright 1997, Hekkelman Programmatuur
	
	Part of Sum-It for the BeBox version 1.1.

*/

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Container.h"
#include "CellIterator.h"
#include "FunctionUtils.h"
#include "Functions.h"
#include "Globals.h"
#include "Round.h"


void ABSFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d;

	if (GetDoubleArgument(stack, argCnt, 1, &d))
	{
		stack[0] = fabs(d);
	}
	else
	{
		stack[0] = gValueNan;
	}
}

void SUMFunction(Value *stack, int argCnt, CContainer *cells)
{
	double theResult = 0.0, tmp;
	int i;
	range cRange;
	cell c;
	Value val;

	for (i = 1; i <= argCnt; i++)
	{
		if (GetDoubleArgument(stack, argCnt, i, &tmp))
		{
			theResult += tmp;
		}
		else if (GetRangeArgument(stack, argCnt, i, &cRange))
		{
			if (!cRange.IsValid())
			{
				theResult = gRefNan;
				break;
			}
			
			// Fase 16: se l'intervallo e' stato risolto su un
			// altro foglio (es. "SUM(Foglio!A:A)"),
			// GetRangeContainer restituisce quel documento invece
			// di "cells" -- vedi il commento su
			// Value::fRangeContainer in Value.h.
			CContainer *rangeCells = GetRangeContainer(stack, i, cells);
			CCellIterator iter(rangeCells, &cRange);
			while (iter.NextExisting(c))
			{
				rangeCells->GetValue(c, val);
				if (val.fType == eNumData)
					theResult += val.fDouble;
			}
		}
	}

	stack[0] = theResult;
}

void ACOSFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d;

	if (GetDoubleArgument(stack, argCnt, 1, &d)) 
		stack[0] = acos(d);
	else
		stack[0] = gRefNan;
}

void ASINFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d;

	if (GetDoubleArgument(stack, argCnt, 1, &d))
		stack[0] = asin(d);
	else
		stack[0] = gRefNan;
}

void ATANFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d;

	if (GetDoubleArgument(stack, argCnt, 1, &d)) 
		stack[0] = atan(d);
	else
		stack[0] = gRefNan;
}

void ATAN2Function(Value *stack, int argCnt, CContainer *cells)
{
	double x, y;
	
	if (GetDoubleArgument(stack, argCnt, 1, &x) &&
		GetDoubleArgument(stack, argCnt, 2, &y))
	{
		if (x==0 && y==0)
			stack[0] = gDivNan;
		else
			stack[0] = atan2(y,x);
	}		
	else
		stack[0] = gValueNan;
}

void COSFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d;

	if (GetDoubleArgument(stack, argCnt, 1, &d)) 
		stack[0] = cos(d);
	else
		stack[0] = gRefNan;
}

void COTFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d;

	if (GetDoubleArgument(stack, argCnt, 1, &d)) 
		stack[0] = 1 / tan(d);
	else
		stack[0] = gRefNan;
}

void EXPFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d;

	if (GetDoubleArgument(stack, argCnt, 1, &d)) 
		stack[0] = exp(d);
	else
		stack[0] = gRefNan;
}

void FRACFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d, h;

	if (GetDoubleArgument(stack, argCnt, 1, &d))
		stack[0] = modf(d, &h);
	else
		stack[0] = gRefNan;
}

void INTFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d;

	if (GetDoubleArgument(stack, argCnt, 1, &d)) 
		stack[0] = rint(d);
	else
		stack[0] = gRefNan;
}

void LNFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d;

	if (GetDoubleArgument(stack, argCnt, 1, &d)) 
		stack[0] = log(d);
	else
		stack[0] = gRefNan;
}

void LOGFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d;

	if (GetDoubleArgument(stack, argCnt, 1, &d)) 
		stack[0] = log10(d);
	else
		stack[0] = gRefNan;
}

void MODFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d1, d2;

	if (GetDoubleArgument(stack, argCnt, 1, &d1) &&
		GetDoubleArgument(stack, argCnt, 2, &d2))
		stack[0] = fmod(d1, d2);
	else
		stack[0] = gRefNan;
}

void PIFunction(Value *stack, int, CContainer *)
{
//	stack[0] = PI; //3.141592653589793239;
	stack[0] = 3.141592653589793239;
}

void POWERFunction(Value *stack, int argCnt, CContainer *cells)
{
	double number;
	double power;

	if (GetDoubleArgument(stack, argCnt, 1, &number) &&
		GetDoubleArgument(stack, argCnt, 2, &power))
		stack[0] = pow(number, power);
	else
		stack[0] = gRefNan;
}

void RANDOMFunction(Value *stack, int, CContainer *)
{
	stack[0] = (double)rand();
}

void SIGNFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d;

	if (GetDoubleArgument(stack, argCnt, 1, &d))
	{
		if (isnan(d))
			stack[0] = d;
		else if (d < 0)
			stack[0] = -1.0;
		else if (d > 0)
			stack[0] = 1.0;
		else
			stack[0] = 0.0;
	}
	else
		stack[0] = gRefNan;
}

void SINFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d;

	if (GetDoubleArgument(stack, argCnt, 1, &d))
		stack[0] = sin(d);
	else
		stack[0] = gRefNan;
}

void SQRTFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d;

	if (GetDoubleArgument(stack, argCnt, 1, &d))
		stack[0] = sqrt(d);
	else
		stack[0] = gRefNan;
}

void TANFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d;

	if (GetDoubleArgument(stack, argCnt, 1, &d)) 
		stack[0] = tan(d);
	else
		stack[0] = gRefNan;
}

void AVGFunction(Value *stack, int argCnt, CContainer *cells)
{
	long countedCells = 0;
	range cRange;
	int i;
	cell c;
	double theResult, tmp;
	Value val;

	theResult = 0.0;

	for (i = 1; i <= argCnt; i++)
	{

		if (GetDoubleArgument(stack, argCnt, i, &tmp))
		{
			theResult += tmp;
			countedCells++;
		}
		else if (GetRangeArgument(stack, argCnt, i, &cRange))
		{
			if (!cRange.IsValid())
			{
				theResult = gRefNan;
				break;
			}
			
			CContainer *rangeCells = GetRangeContainer(stack, i, cells);
			CCellIterator iter(rangeCells, &cRange);
			while (iter.NextExisting(c))
			{
				rangeCells->GetValue(c, val);
				if (val.fType == eNumData)
				{
					theResult += val.fDouble;
					countedCells++;
				}
// 				else if (val.fType != eNoData)
// 				{
// 					theResult = gValueNan;
// 					break;
// 				}
			}
		}
	}

	if (countedCells)
		theResult /= countedCells;
	stack[0] = theResult;
}

void CEILINGFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d;
	
	if (GetDoubleArgument(stack, argCnt, 1, &d))
		stack[0] = ceil(d);
	else
		stack[0] = gValueNan;
}

void COUNTFunction(Value *stack, int argCnt, CContainer *cells)
{
	int i;
	long countedCells;
	range cRange;
	cell c;
	Value val;

	countedCells = 0;

	for (i = 1; i <= argCnt; i++)
	{

		if (GetDoubleArgument(stack, argCnt, i, &val.fDouble))
		{
			countedCells++;
		}
		else if (GetRangeArgument(stack, argCnt, i, &cRange))
		{
			if (!cRange.IsValid())
			{
				stack[0] = gRefNan;
				return;
			}
			
			CContainer *rangeCells = GetRangeContainer(stack, i, cells);
			CCellIterator iter(rangeCells, &cRange);
			while (iter.NextExisting(c))
			{
				rangeCells->GetValue(c, val);
				if (val.fType == eNumData)
					countedCells++;
			}
		}
	}

	stack[0] = (double)countedCells;
}

void FLOORFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d;
	
	if (GetDoubleArgument(stack, argCnt, 1, &d))
		stack[0] = floor(d);
	else
		stack[0] = gValueNan;
}

void MAXFunction(Value *stack, int argCnt, CContainer *cells)
{
	double theResult = 0.0;
	int i;
	range cRange;
	cell c;
	Value val;
	bool foundFirst = false;

	for (i = 1; i <= argCnt; i++)
	{

		if (GetDoubleArgument(stack, argCnt, i, &val.fDouble))
		{
			if (!foundFirst || theResult < val.fDouble)
			{
				theResult = val.fDouble;
				foundFirst = true;
			}
		}
		else if (GetRangeArgument(stack, argCnt, i, &cRange))
		{
			if (!cRange.IsValid())
			{
				theResult = gRefNan;
				break;
			}
			
			CContainer *rangeCells = GetRangeContainer(stack, i, cells);
			CCellIterator iter(rangeCells, &cRange);
			while (iter.NextExisting(c))
			{
				rangeCells->GetValue(c, val);
				if (val.fType == eNumData)
					if (!foundFirst || theResult < val.fDouble)
					{
						theResult = val.fDouble;
						foundFirst = true;
					}
			}
		}
	}

	stack[0] = theResult;
}

void MINFunction(Value *stack, int argCnt, CContainer *cells)
{
	double theResult = 0.0;
	int i;
	range cRange;
	cell c;
	Value val;
	bool foundFirst = false;

	for (i = 1; i <= argCnt; i++)
	{

		if (GetDoubleArgument(stack, argCnt, i, &val.fDouble))
		{
			if (!foundFirst || theResult > val.fDouble)
			{
				theResult = val.fDouble;
				foundFirst = true;
			}
		}
		else if (GetRangeArgument(stack, argCnt, i, &cRange))
		{
			if (!cRange.IsValid())
			{
				theResult = gRefNan;
				break;
			}
			
			CContainer *rangeCells = GetRangeContainer(stack, i, cells);
			CCellIterator iter(rangeCells, &cRange);
			while (iter.NextExisting(c))
			{
				rangeCells->GetValue(c, val);
				if (val.fType == eNumData)
					if (!foundFirst || theResult > val.fDouble)
					{
						theResult = val.fDouble;
						foundFirst = true;
					}
			}
		}
	}

	stack[0] = theResult;
}

// Delegates to Round(double,int) (Utils/Round.cpp), which already
// handles the sign correctly (fabs/modf) and the scale factor (uses
// log10 instead of multiplying/dividing by pow(10,n) directly, for
// large numbers where pow(10,n) would lose precision) -- found a real
// bug here while investigating agile-kanban-board.xlsx (ROUND(H35*G2,0)
// with H35*G2 exactly 3.5): the old duplicated implementation computed
// "d = heel / factor" BEFORE deciding whether to round up, then added
// 1.0 to the already-divided result instead of to "heel" before
// dividing (wrong for any digits!=0), and the condition "deel > 0.5"
// (instead of "deel >= 0.5") excluded every exact-halfway value from
// the rounding check entirely, always rounding down -- ROUND(3.5,0)
// gave 3 instead of 4.
// Un secondo argomento PRESENTE ma vuoto (es. "ROUND(F6*G6,)", una
// virgola scritta ma senza valore dopo -- bug reale trovato importando
// un vero file XLSX, centinaia di formule con questa identica forma,
// prima ancora rifiutate del tutto dal parser: vedi il commento su
// CParser::ParamList in parser.cpp) vale 0 in Excel, come una cella
// vuota usata in un contesto numerico -- num_digits di ROUND/ROUNDUP/
// ROUNDDOWN e' sempre obbligatorio in Excel, quindi questo non e' un
// argomento OMESSO ma un valore BIANCO. GetDoubleArgument da solo
// richiede eNumData esatto e fallirebbe (eNoData per l'argomento vuoto,
// vedi CFormula::Calculate/valNil), quindi qui si tratta esplicitamente
// eNoData come 0.0 prima di delegare a GetDoubleArgument per il caso
// normale.
static bool GetRoundDigitsArgument(Value *stack, int argCnt, int argNr, double *outDigits)
{
	if (argNr <= argCnt && stack[argNr - 1].fType == eNoData)
	{
		*outDigits = 0.0;
		return true;
	}
	return GetDoubleArgument(stack, argCnt, argNr, outDigits);
}

void ROUNDFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d, n;

	if (GetDoubleArgument(stack, argCnt, 1, &d) &&
		GetRoundDigitsArgument(stack, argCnt, 2, &n))
	{
		if (isnan(d))
			;
		else if (isnan(n))
			d = n;
		else if (n > 15 || n < -15)
			d = gValueNan;
		else
			d = Round(d, static_cast<int>(n));
		stack[0] = d;
	}
	else
		stack[0] = gValueNan;
}

// ROUNDUP/ROUNDDOWN (Phase 14): unlike ROUND above (rounds to the
// nearest, halfway always goes away from zero), the discarded digit
// doesn't matter here -- ROUNDUP always rounds away from zero,
// ROUNDDOWN always toward zero (truncates). Same validation as ROUND
// (num_digits between -15 and 15, NaN propagated).
void ROUNDUPFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d, n;

	if (GetDoubleArgument(stack, argCnt, 1, &d) &&
		GetRoundDigitsArgument(stack, argCnt, 2, &n))
	{
		if (isnan(d))
			;
		else if (isnan(n))
			d = n;
		else if (n > 15 || n < -15)
			d = gValueNan;
		else
		{
			double factor = pow(10.0, n);
			d = (d >= 0) ? ceil(d * factor) / factor : floor(d * factor) / factor;
		}
		stack[0] = d;
	}
	else
		stack[0] = gValueNan;
}

void ROUNDDOWNFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d, n;

	if (GetDoubleArgument(stack, argCnt, 1, &d) &&
		GetRoundDigitsArgument(stack, argCnt, 2, &n))
	{
		if (isnan(d))
			;
		else if (isnan(n))
			d = n;
		else if (n > 15 || n < -15)
			d = gValueNan;
		else
		{
			double factor = pow(10.0, n);
			d = (d >= 0) ? floor(d * factor) / factor : ceil(d * factor) / factor;
		}
		stack[0] = d;
	}
	else
		stack[0] = gValueNan;
}

// TEXT(numero, formato) (Fase 14): solo il caso comune visto in file
// reali finora (TEXT(L36,"000"), zero-riempimento a N cifre) -- un
// formato fatto SOLO di placeholder di cifra ('0'/'#'), al massimo un
// punto decimale. Formati con separatore delle migliaia, percentuale,
// valuta o data (tutt'altra sintassi in Excel) non sono riconosciuti:
// restituiscono il numero cosi' com'e' senza applicare alcun formato
// (comportamento sicuro, non un errore bloccante) invece di un
// crash o un risultato silenziosamente sbagliato.
void TEXTFunction(Value *stack, int argCnt, CContainer *cells)
{
	double d;
	char fmt[256];

	if (!GetDoubleArgument(stack, argCnt, 1, &d) || !GetTextArgument(stack, argCnt, 2, fmt))
	{
		stack[0] = gValueNan;
		return;
	}
	if (isnan(d))
	{
		stack[0] = d;
		return;
	}

	int intDigits = 0, decDigits = 0;
	bool afterDot = false;
	bool recognized = true;
	for (const char *p = fmt; *p; p++)
	{
		if (*p == '.' && !afterDot)
			afterDot = true;
		else if (*p == '0' || *p == '#')
		{
			if (afterDot)
				decDigits++;
			else
				intDigits++;
		}
		else
		{
			recognized = false;
			break;
		}
	}

	char out[64];
	if (!recognized || (intDigits == 0 && decDigits == 0))
		snprintf(out, sizeof(out), "%.10g", d);
	else
	{
		int width = intDigits + (decDigits > 0 ? decDigits + 1 : 0);
		snprintf(out, sizeof(out), "%0*.*f", width, decDigits, d);
	}
	stack[0] = out;
}

// SUMIF/COUNTIF/AVERAGEIF: assenti dalle funzioni originali di
// Sum-It (le 86 della risorsa 'Func' storica), aggiunte perche'
// mancava proprio l'aggregazione condizionata, fra le piu' usate in
// un foglio di calcolo moderno. "criteria" accetta un numero (o del
// testo numerico) per un confronto esatto, del testo per un
// confronto letterale (senza distinguere maiuscole/minuscole, come
// Excel), oppure un operatore di confronto stile Excel in testa
// (">10", "<=5", "<>0", "=10") seguito da un numero.
static bool MatchesCriteria(const Value &val, const Value &criteria)
{
	if (criteria.fType == eNumData)
		return val.fType == eNumData && val.fDouble == criteria.fDouble;

	if (criteria.fType != eTextData)
		return false;

	const char *crit = criteria.fText;
	enum { eEQ, eNE, eGE, eLE, eGT, eLT } op = eEQ;
	const char *rest = crit;

	if (strncmp(crit, ">=", 2) == 0) { op = eGE; rest = crit + 2; }
	else if (strncmp(crit, "<=", 2) == 0) { op = eLE; rest = crit + 2; }
	else if (strncmp(crit, "<>", 2) == 0) { op = eNE; rest = crit + 2; }
	else if (crit[0] == '>') { op = eGT; rest = crit + 1; }
	else if (crit[0] == '<') { op = eLT; rest = crit + 1; }
	else if (crit[0] == '=') { op = eEQ; rest = crit + 1; }

	if (rest != crit)
	{
		// Un operatore e' stato riconosciuto: il resto deve essere un
		// numero valido, altrimenti il criterio non seleziona nessuna
		// cella (comportamento sicuro, non un errore bloccante).
		char *end = NULL;
		double num = strtod(rest, &end);
		if (end == rest || val.fType != eNumData)
			return false;

		switch (op)
		{
			case eGE: return val.fDouble >= num;
			case eLE: return val.fDouble <= num;
			case eGT: return val.fDouble > num;
			case eLT: return val.fDouble < num;
			case eNE: return val.fDouble != num;
			default: return val.fDouble == num;
		}
	}

	// Nessun operatore: se il criterio si legge per intero come
	// numero, confronto numerico esatto (accetta sia SUMIF(A:A,10,..)
	// che SUMIF(A:A,"10",..), come Excel); altrimenti confronto
	// testuale esatto.
	char *end = NULL;
	double critNum = strtod(crit, &end);
	if (end != crit && *end == 0)
		return val.fType == eNumData && val.fDouble == critNum;

	return val.fType == eTextData && strcasecmp(val.fText, crit) == 0;
} /* MatchesCriteria */

void SUMIFFunction(Value *stack, int argCnt, CContainer *cells)
{
	range criteriaRange, sumRange;

	if (argCnt < 2 || !GetRangeArgument(stack, argCnt, 1, &criteriaRange)
		|| !criteriaRange.IsValid())
	{
		stack[0] = gRefNan;
		return;
	}

	// L'intervallo da sommare e' il terzo argomento, se presente;
	// altrimenti lo stesso intervallo dei criteri (come in Excel).
	if (argCnt >= 3)
	{
		if (!GetRangeArgument(stack, argCnt, 3, &sumRange) || !sumRange.IsValid())
		{
			stack[0] = gRefNan;
			return;
		}
	}
	else
		sumRange = criteriaRange;

	// Fase 16: i due intervalli possono vivere su fogli diversi
	// (es. "SUMIF(Foglio1!A:A,">5",Foglio2!B:B)"), ciascuno risolto
	// per conto proprio -- vedi il commento su Value::fRangeContainer
	// in Value.h.
	CContainer *criteriaCells = GetRangeContainer(stack, 1, cells);
	CContainer *sumCells = (argCnt >= 3) ? GetRangeContainer(stack, 3, cells) : criteriaCells;

	double result = 0.0;
	CCellIterator iter(criteriaCells, &criteriaRange);
	cell c;
	while (iter.NextExisting(c))
	{
		Value val;
		criteriaCells->GetValue(c, val);
		if (!MatchesCriteria(val, stack[1]))
			continue;

		// stessa posizione relativa dentro l'intervallo da sommare
		cell target(sumRange.left + (c.h - criteriaRange.left),
			sumRange.top + (c.v - criteriaRange.top));
		Value sumVal;
		sumCells->GetValue(target, sumVal);
		if (sumVal.fType == eNumData)
			result += sumVal.fDouble;
	}

	stack[0] = result;
} /* SUMIFFunction */

void COUNTIFFunction(Value *stack, int argCnt, CContainer *cells)
{
	range criteriaRange;

	if (argCnt < 2 || !GetRangeArgument(stack, argCnt, 1, &criteriaRange)
		|| !criteriaRange.IsValid())
	{
		stack[0] = gRefNan;
		return;
	}

	CContainer *criteriaCells = GetRangeContainer(stack, 1, cells);

	long count = 0;
	CCellIterator iter(criteriaCells, &criteriaRange);
	cell c;
	while (iter.NextExisting(c))
	{
		Value val;
		criteriaCells->GetValue(c, val);
		if (MatchesCriteria(val, stack[1]))
			count++;
	}

	stack[0] = (double)count;
} /* COUNTIFFunction */

// COUNTIFS(intervallo1, criterio1, [intervallo2, criterio2], ...): a
// differenza di COUNTIF sopra (un solo intervallo/criterio), conta le
// posizioni dove OGNI coppia intervallo/criterio corrisponde -- un AND
// fra tutte le coppie, non una somma separata. Stesso MatchesCriteria
// gia' usato da SUMIF/COUNTIF/AVERAGEIF, applicato a ogni intervallo
// alla STESSA posizione relativa del primo (Excel richiede che tutti
// gli intervalli abbiano la stessa forma -- non verificato
// esplicitamente qui: una forma diversa semplicemente non trova mai
// nulla alla posizione corrispondente, comportamento sicuro invece di
// un errore bloccante).
void COUNTIFSFunction(Value *stack, int argCnt, CContainer *cells)
{
	const int kMaxPairs = 12; // vedi kMaxStackHeight in Formula.h: mai piu' di ~12 coppie in una formula reale
	if (argCnt < 2 || argCnt % 2 != 0 || argCnt / 2 > kMaxPairs)
	{
		stack[0] = gRefNan;
		return;
	}

	int pairCount = argCnt / 2;
	range ranges[kMaxPairs];
	CContainer *rangeCells[kMaxPairs];
	for (int p = 0; p < pairCount; p++)
	{
		if (!GetRangeArgument(stack, argCnt, 2 * p + 1, &ranges[p]) || !ranges[p].IsValid())
		{
			stack[0] = gRefNan;
			return;
		}
		// Fase 16: ogni coppia intervallo/criterio puo' vivere su un
		// foglio diverso dalle altre, risolta per conto proprio.
		rangeCells[p] = GetRangeContainer(stack, 2 * p + 1, cells);
	}

	long count = 0;
	CCellIterator iter(rangeCells[0], &ranges[0]);
	cell c;
	while (iter.NextExisting(c))
	{
		bool allMatch = true;
		for (int p = 0; p < pairCount && allMatch; p++)
		{
			cell target(ranges[p].left + (c.h - ranges[0].left),
				ranges[p].top + (c.v - ranges[0].top));
			Value val;
			rangeCells[p]->GetValue(target, val);
			if (!MatchesCriteria(val, stack[2 * p + 1]))
				allMatch = false;
		}
		if (allMatch)
			count++;
	}

	stack[0] = (double)count;
} /* COUNTIFSFunction */

// SUMIFS(intervallo_da_sommare, intervallo1, criterio1, [intervallo2,
// criterio2], ...): a differenza di SUMIF sopra (un solo intervallo/
// criterio, intervallo da sommare FACOLTATIVO in terza posizione),
// l'intervallo da sommare qui e' SEMPRE il primo argomento, seguito da
// un AND fra piu' coppie intervallo/criterio -- stesso schema di
// COUNTIFSFunction sopra (stessa iterazione su ranges[0], stesso
// MatchesCriteria), con l'aggiunta di sommare il valore alla stessa
// posizione relativa nell'intervallo da sommare quando tutte le coppie
// corrispondono.
void SUMIFSFunction(Value *stack, int argCnt, CContainer *cells)
{
	const int kMaxPairs = 12; // vedi kMaxStackHeight in Formula.h: mai piu' di ~12 coppie in una formula reale

	// argCnt = 1 (intervallo da sommare) + 2 * numero di coppie -- deve
	// essere dispari e almeno 3 (un intervallo da sommare + una coppia).
	if (argCnt < 3 || argCnt % 2 == 0 || (argCnt - 1) / 2 > kMaxPairs)
	{
		stack[0] = gRefNan;
		return;
	}

	range sumRange;
	if (!GetRangeArgument(stack, argCnt, 1, &sumRange) || !sumRange.IsValid())
	{
		stack[0] = gRefNan;
		return;
	}
	CContainer *sumCells = GetRangeContainer(stack, 1, cells);

	int pairCount = (argCnt - 1) / 2;
	range ranges[kMaxPairs];
	CContainer *rangeCells[kMaxPairs];
	for (int p = 0; p < pairCount; p++)
	{
		int rangeArgNr = 2 + 2 * p; // 1-based: intervallo1=arg2, intervallo2=arg4, ...
		if (!GetRangeArgument(stack, argCnt, rangeArgNr, &ranges[p]) || !ranges[p].IsValid())
		{
			stack[0] = gRefNan;
			return;
		}
		// Fase 16: ogni coppia intervallo/criterio (e l'intervallo da
		// sommare) puo' vivere su un foglio diverso dalle altre,
		// risolta per conto proprio -- stesso principio di SUMIF/
		// COUNTIFS sopra.
		rangeCells[p] = GetRangeContainer(stack, rangeArgNr, cells);
	}

	double result = 0.0;
	CCellIterator iter(rangeCells[0], &ranges[0]);
	cell c;
	while (iter.NextExisting(c))
	{
		bool allMatch = true;
		for (int p = 0; p < pairCount && allMatch; p++)
		{
			cell target(ranges[p].left + (c.h - ranges[0].left),
				ranges[p].top + (c.v - ranges[0].top));
			Value val;
			rangeCells[p]->GetValue(target, val);
			int critArgNr = 3 + 2 * p; // 1-based: criterio1=arg3, criterio2=arg5, ...
			if (!MatchesCriteria(val, stack[critArgNr - 1]))
				allMatch = false;
		}
		if (!allMatch)
			continue;

		cell target(sumRange.left + (c.h - ranges[0].left),
			sumRange.top + (c.v - ranges[0].top));
		Value sumVal;
		sumCells->GetValue(target, sumVal);
		if (sumVal.fType == eNumData)
			result += sumVal.fDouble;
	}

	stack[0] = result;
} /* SUMIFSFunction */

void AVERAGEIFFunction(Value *stack, int argCnt, CContainer *cells)
{
	range criteriaRange, sumRange;

	if (argCnt < 2 || !GetRangeArgument(stack, argCnt, 1, &criteriaRange)
		|| !criteriaRange.IsValid())
	{
		stack[0] = gRefNan;
		return;
	}

	if (argCnt >= 3)
	{
		if (!GetRangeArgument(stack, argCnt, 3, &sumRange) || !sumRange.IsValid())
		{
			stack[0] = gRefNan;
			return;
		}
	}
	else
		sumRange = criteriaRange;

	CContainer *criteriaCells = GetRangeContainer(stack, 1, cells);
	CContainer *sumCells = (argCnt >= 3) ? GetRangeContainer(stack, 3, cells) : criteriaCells;

	double sum = 0.0;
	long count = 0;
	CCellIterator iter(criteriaCells, &criteriaRange);
	cell c;
	while (iter.NextExisting(c))
	{
		Value val;
		criteriaCells->GetValue(c, val);
		if (!MatchesCriteria(val, stack[1]))
			continue;

		cell target(sumRange.left + (c.h - criteriaRange.left),
			sumRange.top + (c.v - criteriaRange.top));
		Value sumVal;
		sumCells->GetValue(target, sumVal);
		if (sumVal.fType == eNumData)
		{
			sum += sumVal.fDouble;
			count++;
		}
	}

	stack[0] = count > 0 ? sum / count : gRefNan;
} /* AVERAGEIFFunction */

// SUMPRODUCT(array1,[array2],...) (Fase 26, vedi ROADMAP.md "v3.0
// Consolidation"): assente dalle funzioni originali di Sum-It. Ogni
// intervallo deve avere la STESSA forma (righe x colonne) di
// array1, come nella vera Excel -- una forma diversa restituisce
// #VALORE!, non un risultato calcolato su un sottoinsieme.
// SUMPRODUCT (10 caratteri) non entra nel campo funcName[10] a
// lunghezza fissa della risorsa 'Func': registrata internamente come
// "SUMPROD" (vedi funcs_by_nr.r), alias in GetFunctionNr (Utils.cpp)
// verso lo stesso funcNr, identico principio di
// SUBSTITUTE/NETWORKDAYS/AVERAGEIFS/CEILING.MATH/CONCATENATE/LOG10.
void SUMPRODUCTFunction(Value *stack, int argCnt, CContainer *cells)
{
	const int kMaxArrays = 12; // vedi kMaxStackHeight in Formula.h

	if (argCnt < 1 || argCnt > kMaxArrays)
	{
		stack[0] = gValueNan;
		return;
	}

	range ranges[kMaxArrays];
	CContainer *rangeCells[kMaxArrays];
	for (int i = 0; i < argCnt; i++)
	{
		if (!GetRangeArgument(stack, argCnt, i + 1, &ranges[i]) || !ranges[i].IsValid())
		{
			stack[0] = gValueNan;
			return;
		}
		rangeCells[i] = GetRangeContainer(stack, i + 1, cells);
	}

	int width = ranges[0].right - ranges[0].left + 1;
	int height = ranges[0].bottom - ranges[0].top + 1;
	for (int i = 1; i < argCnt; i++)
	{
		if (ranges[i].right - ranges[i].left + 1 != width
			|| ranges[i].bottom - ranges[i].top + 1 != height)
		{
			stack[0] = gValueNan;
			return;
		}
	}

	double total = 0.0;
	for (int row = 0; row < height; row++)
	{
		for (int col = 0; col < width; col++)
		{
			double product = 1.0;
			for (int i = 0; i < argCnt; i++)
			{
				cell c(ranges[i].left + col, ranges[i].top + row);
				Value val;
				rangeCells[i]->GetValue(c, val);
				product *= (val.fType == eNumData) ? val.fDouble : 0.0;
			}
			total += product;
		}
	}

	stack[0] = total;
} /* SUMPRODUCTFunction */


void COUNTBLANKFunction(Value *stack, int argCnt, CContainer *cells)
{
	range r;
	if (argCnt != 1 || !GetRangeArgument(stack, argCnt, 1, &r))
		{ stack[0] = gValueNan; return; }
	CContainer* rc = GetRangeContainer(stack, 1, cells);
	long count = 0;
	for (int row = r.top; row <= r.bottom; row++) {
		for (int col = r.left; col <= r.right; col++) {
			Value v;
			rc->GetValue(cell(col, row), v);
			if (v.fType == eNoData || (v.fType == eTextData && (!v.fText || v.fText[0] == '\0')))
				count++;
		}
	}
	stack[0] = (double)count;
}

void RANDBETWEENFunction(Value *stack, int argCnt, CContainer *cells)
{
	double lo, hi;
	if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 1, &lo) || !GetDoubleArgument(stack, argCnt, 2, &hi))
		{ stack[0] = gValueNan; return; }
	long a = (long)ceil(lo), b = (long)floor(hi);
	if (a > b) { stack[0] = gValueNan; return; }
	stack[0] = (double)(a + (rand() % (b - a + 1)));
}

void FACTFunction(Value *stack, int argCnt, CContainer *cells)
{
	double n;
	if (argCnt != 1 || !GetDoubleArgument(stack, argCnt, 1, &n))
		{ stack[0] = gValueNan; return; }
	if (n < 0 || n > 170) { stack[0] = gValueNan; return; }
	double res = 1.0;
	for (int i = 2; i <= (int)floor(n); i++) res *= i;
	stack[0] = res;
}

void MROUNDFunction(Value *stack, int argCnt, CContainer *cells)
{
	double num, mult;
	if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 1, &num) || !GetDoubleArgument(stack, argCnt, 2, &mult))
		{ stack[0] = gValueNan; return; }
	if (mult == 0.0) { stack[0] = 0.0; return; }
	if ((num > 0 && mult < 0) || (num < 0 && mult > 0)) { stack[0] = gValueNan; return; }
	stack[0] = round(num / mult) * mult;
}

void DEGREESFunction(Value* stack, int argCnt, CContainer*) {
	double x; if (argCnt != 1 || !GetDoubleArgument(stack, argCnt, 1, &x)) { stack[0] = gValueNan; return; }
	stack[0] = x * 180.0 / M_PI;
}
void RADIANSFunction(Value* stack, int argCnt, CContainer*) {
	double x; if (argCnt != 1 || !GetDoubleArgument(stack, argCnt, 1, &x)) { stack[0] = gValueNan; return; }
	stack[0] = x * M_PI / 180.0;
}
void EVENFunction(Value* stack, int argCnt, CContainer*) {
	double x; if (argCnt != 1 || !GetDoubleArgument(stack, argCnt, 1, &x)) { stack[0] = gValueNan; return; }
	if (x == 0.0) { stack[0] = 0.0; return; }
	double s = (x >= 0) ? 1.0 : -1.0; double a = ceil(fabs(x));
	if (fmod(a, 2.0) != 0.0) a += 1.0;
	stack[0] = s * a;
}
void ODDFunction(Value* stack, int argCnt, CContainer*) {
	double x; if (argCnt != 1 || !GetDoubleArgument(stack, argCnt, 1, &x)) { stack[0] = gValueNan; return; }
	if (x == 0.0) { stack[0] = 1.0; return; }
	double s = (x >= 0) ? 1.0 : -1.0; double a = ceil(fabs(x));
	if (fmod(a, 2.0) == 0.0) a += 1.0;
	stack[0] = s * a;
}
static long long GcdPair(long long a, long long b) { a = llabs(a); b = llabs(b); while (b) { long long t = b; b = a % b; a = t; } return a; }
void GCDFunction(Value* stack, int argCnt, CContainer* cells) {
	if (argCnt < 1) { stack[0] = gValueNan; return; }
	long long res = 0; bool any = false;
	for (int i = 0; i < argCnt; i++) {
		if (stack[i].fType == eNumData && !stack[i].IsNan()) { if (stack[i].fDouble < 0) { stack[0] = gValueNan; return; } res = any ? GcdPair(res, (long long)floor(stack[i].fDouble)) : (long long)floor(stack[i].fDouble); any = true; }
		else if (stack[i].fType == eRangeData) {
			range r = stack[i].fRange; CContainer* src = GetRangeContainer(stack, i, cells);
			for (int row = r.top; row <= r.bottom; row++) for (int col = r.left; col <= r.right; col++) {
				Value v; src->GetValue(cell(col, row), v);
				if (v.fType == eNumData && !v.IsNan()) { if (v.fDouble < 0) { stack[0] = gValueNan; return; } res = any ? GcdPair(res, (long long)floor(v.fDouble)) : (long long)floor(v.fDouble); any = true; }
			}
		}
	}
	stack[0] = any ? (double)res : gValueNan;
}
void LCMFunction(Value* stack, int argCnt, CContainer* cells) {
	if (argCnt < 1) { stack[0] = gValueNan; return; }
	long long res = 1; bool any = false;
	auto step = [&](double d) -> bool {
		if (d < 0) return false;
		long long k = (long long)floor(d);
		if (!any) { res = k; any = true; return true; }
		if (res == 0 || k == 0) { res = 0; return true; }
		res = (res / GcdPair(res, k)) * k; return true;
	};
	for (int i = 0; i < argCnt; i++) {
		if (stack[i].fType == eNumData && !stack[i].IsNan()) { if (!step(stack[i].fDouble)) { stack[0] = gValueNan; return; } }
		else if (stack[i].fType == eRangeData) {
			range r = stack[i].fRange; CContainer* src = GetRangeContainer(stack, i, cells);
			for (int row = r.top; row <= r.bottom; row++) for (int col = r.left; col <= r.right; col++) {
				Value v; src->GetValue(cell(col, row), v);
				if (v.fType == eNumData && !v.IsNan() && !step(v.fDouble)) { stack[0] = gValueNan; return; }
			}
		}
	}
	stack[0] = any ? (double)res : gValueNan;
}
void COMBINFunction(Value* stack, int argCnt, CContainer*) {
	double n, k; if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 1, &n) || !GetDoubleArgument(stack, argCnt, 2, &k)) { stack[0] = gValueNan; return; }
	int ni = (int)floor(n), ki = (int)floor(k);
	if (ni < 0 || ki < 0 || ki > ni) { stack[0] = gValueNan; return; }
	if (ki > ni - ki) ki = ni - ki;
	double res = 1.0; for (int i = 1; i <= ki; i++) res = res * (ni - ki + i) / i;
	stack[0] = round(res);
}
void PERMUTFunction(Value* stack, int argCnt, CContainer*) {
	double n, k; if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 1, &n) || !GetDoubleArgument(stack, argCnt, 2, &k)) { stack[0] = gValueNan; return; }
	int ni = (int)floor(n), ki = (int)floor(k);
	if (ni < 0 || ki < 0 || ki > ni) { stack[0] = gValueNan; return; }
	double res = 1.0; for (int i = 0; i < ki; i++) res *= (ni - i);
	stack[0] = res;
}
void TRUNCFunction(Value* stack, int argCnt, CContainer*) {
	double x, d = 0; if (argCnt < 1 || !GetDoubleArgument(stack, argCnt, 1, &x)) { stack[0] = gValueNan; return; }
	if (argCnt >= 2) GetDoubleArgument(stack, argCnt, 2, &d);
	double p = pow(10.0, floor(d)); stack[0] = trunc(x * p) / p;
}
void QUOTIENTFunction(Value* stack, int argCnt, CContainer*) {
	double num, den; if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 1, &num) || !GetDoubleArgument(stack, argCnt, 2, &den)) { stack[0] = gValueNan; return; }
	if (den == 0.0) { stack[0] = gDivNan; return; }
	stack[0] = trunc(num / den);
}
void SINHFunction(Value* stack, int argCnt, CContainer*) { double x; stack[0] = (argCnt == 1 && GetDoubleArgument(stack, argCnt, 1, &x)) ? sinh(x) : gValueNan; }
void COSHFunction(Value* stack, int argCnt, CContainer*) { double x; stack[0] = (argCnt == 1 && GetDoubleArgument(stack, argCnt, 1, &x)) ? cosh(x) : gValueNan; }
void TANHFunction(Value* stack, int argCnt, CContainer*) { double x; stack[0] = (argCnt == 1 && GetDoubleArgument(stack, argCnt, 1, &x)) ? tanh(x) : gValueNan; }
void ASINHFunction(Value* stack, int argCnt, CContainer*) { double x; stack[0] = (argCnt == 1 && GetDoubleArgument(stack, argCnt, 1, &x)) ? asinh(x) : gValueNan; }
void ACOSHFunction(Value* stack, int argCnt, CContainer*) { double x; stack[0] = (argCnt == 1 && GetDoubleArgument(stack, argCnt, 1, &x) && x >= 1.0) ? acosh(x) : gValueNan; }
void ATANHFunction(Value* stack, int argCnt, CContainer*) { double x; stack[0] = (argCnt == 1 && GetDoubleArgument(stack, argCnt, 1, &x) && x > -1.0 && x < 1.0) ? atanh(x) : gValueNan; }
void BIN2DECFunction(Value* stack, int argCnt, CContainer*) {
	char buf[64]; if (argCnt != 1 || !GetTextArgument(stack, argCnt, 1, buf)) { stack[0] = gValueNan; return; }
	size_t len = strlen(buf); if (len == 0 || len > 10) { stack[0] = gValueNan; return; }
	long val = 0;
	for (size_t i = 0; i < len; i++) {
		if (buf[i] != '0' && buf[i] != '1') { stack[0] = gValueNan; return; }
		val = (val << 1) | (buf[i] - '0');
	}
	if (len == 10 && buf[0] == '1') val -= 1024;
	stack[0] = (double)val;
}
void DEC2BINFunction(Value* stack, int argCnt, CContainer*) {
	double x, places = 0; if (argCnt < 1 || !GetDoubleArgument(stack, argCnt, 1, &x)) { stack[0] = gValueNan; return; }
	if (argCnt >= 2) GetDoubleArgument(stack, argCnt, 2, &places);
	long v = (long)trunc(x); if (v < -512 || v > 511) { stack[0] = gValueNan; return; }
	unsigned int u = (v < 0) ? (unsigned int)(1024 + v) : (unsigned int)v;
	char out[16]; int pos = 0;
	if (v < 0) { for (int b = 9; b >= 0; b--) out[pos++] = ((u >> b) & 1) ? '1' : '0'; out[pos] = 0; }
	else {
		char tmp[16]; int t = 0; if (u == 0) tmp[t++] = '0'; else while (u > 0) { tmp[t++] = (u & 1) ? '1' : '0'; u >>= 1; }
		int pl = (int)floor(places); if (pl > 0 && pl < t) { stack[0] = gValueNan; return; }
		while (pos < pl - t) out[pos++] = '0';
		while (t > 0) out[pos++] = tmp[--t];
		out[pos] = 0;
	}
	stack[0] = out;
}

static bool ParseBaseStr(const char* s, int base, int maxLen, long long& out) {
	size_t len = strlen(s); if (len == 0 || (int)len > maxLen) return false;
	long long v = 0;
	for (size_t i = 0; i < len; i++) {
		char c = (char)toupper((unsigned char)s[i]);
		int d = (c >= '0' && c <= '9') ? (c - '0') : ((c >= 'A' && c <= 'F') ? (c - 'A' + 10) : -1);
		if (d < 0 || d >= base) return false;
		v = v * base + d;
	}
	long long topBit = 1LL << (maxLen * (base == 16 ? 4 : 3) - 1);
	if ((int)len == maxLen && v >= topBit) v -= (topBit << 1);
	out = v; return true;
}
void HEX2DECFunction(Value* stack, int argCnt, CContainer*) {
	char b[64]; long long v = 0;
	stack[0] = (argCnt == 1 && GetTextArgument(stack, argCnt, 1, b) && ParseBaseStr(b, 16, 10, v)) ? (double)v : gValueNan;
}
void OCT2DECFunction(Value* stack, int argCnt, CContainer*) {
	char b[64]; long long v = 0;
	stack[0] = (argCnt == 1 && GetTextArgument(stack, argCnt, 1, b) && ParseBaseStr(b, 8, 10, v)) ? (double)v : gValueNan;
}
void DEC2OCTFunction(Value* stack, int argCnt, CContainer*) {
	double x, pl = 0; if (argCnt < 1 || !GetDoubleArgument(stack, argCnt, 1, &x)) { stack[0] = gValueNan; return; }
	if (argCnt >= 2) GetDoubleArgument(stack, argCnt, 2, &pl);
	long long v = (long long)trunc(x); if (v < -536870912LL || v > 536870911LL) { stack[0] = gValueNan; return; }
	char buf[32];
	if (v < 0) snprintf(buf, sizeof(buf), "%010llo", (unsigned long long)((1LL << 30) + v));
	else { int p = std::min(10, (int)floor(pl)); if (p > 0) snprintf(buf, sizeof(buf), "%0*llo", p, (unsigned long long)v); else snprintf(buf, sizeof(buf), "%llo", (unsigned long long)v); }
	stack[0] = buf;
}
void BIN2HEXFunction(Value* stack, int argCnt, CContainer* c) {
	BIN2DECFunction(stack, 1, c); if (stack[0].IsNan()) return;
	DEC2HEXFunction(stack, argCnt, c);
}
void HEX2BINFunction(Value* stack, int argCnt, CContainer* c) {
	HEX2DECFunction(stack, 1, c); if (stack[0].IsNan()) return;
	DEC2BINFunction(stack, argCnt, c);
}
void ERFFunction(Value* stack, int argCnt, CContainer*) {
	double lo, hi = 0; if (argCnt < 1 || !GetDoubleArgument(stack, argCnt, 1, &lo)) { stack[0] = gValueNan; return; }
	if (argCnt >= 2 && GetDoubleArgument(stack, argCnt, 2, &hi)) stack[0] = erf(hi) - erf(lo);
	else stack[0] = erf(lo);
}
void ERFCFunction(Value* stack, int argCnt, CContainer*) {
	double x; stack[0] = (argCnt == 1 && GetDoubleArgument(stack, argCnt, 1, &x)) ? erfc(x) : gValueNan;
}

void CSCFunction(Value* stack, int argCnt, CContainer*) { double x; if (argCnt != 1 || !GetDoubleArgument(stack, argCnt, 1, &x) || sin(x) == 0.0) { stack[0] = gDivNan; return; } stack[0] = 1.0 / sin(x); }
void SECFunction(Value* stack, int argCnt, CContainer*) { double x; if (argCnt != 1 || !GetDoubleArgument(stack, argCnt, 1, &x) || cos(x) == 0.0) { stack[0] = gDivNan; return; } stack[0] = 1.0 / cos(x); }
void CSCHFunction(Value* stack, int argCnt, CContainer*) { double x; if (argCnt != 1 || !GetDoubleArgument(stack, argCnt, 1, &x) || sinh(x) == 0.0) { stack[0] = gDivNan; return; } stack[0] = 1.0 / sinh(x); }
void SECHFunction(Value* stack, int argCnt, CContainer*) { double x; stack[0] = (argCnt == 1 && GetDoubleArgument(stack, argCnt, 1, &x)) ? (1.0 / cosh(x)) : gValueNan; }
void COTHFunction(Value* stack, int argCnt, CContainer*) { double x; if (argCnt != 1 || !GetDoubleArgument(stack, argCnt, 1, &x) || tanh(x) == 0.0) { stack[0] = gDivNan; return; } stack[0] = 1.0 / tanh(x); }
void ACOTFunction(Value* stack, int argCnt, CContainer*) { double x; if (argCnt != 1 || !GetDoubleArgument(stack, argCnt, 1, &x)) { stack[0] = gValueNan; return; } stack[0] = (x == 0.0) ? (M_PI * 0.5) : atan(1.0 / x) + (x < 0.0 ? M_PI : 0.0); }
void ACOTHFunction(Value* stack, int argCnt, CContainer*) { double x; if (argCnt != 1 || !GetDoubleArgument(stack, argCnt, 1, &x) || fabs(x) <= 1.0) { stack[0] = gValueNan; return; } stack[0] = 0.5 * log((x + 1.0) / (x - 1.0)); }
void MULTINOMFunction(Value* stack, int argCnt, CContainer* cells) {
	if (argCnt < 1) { stack[0] = gValueNan; return; }
	double sumN = 0.0, logDen = 0.0;
	auto addVal = [&](double d) -> bool {
		if (d < 0.0) return false;
		double k = floor(d); sumN += k; logDen += lgamma(k + 1.0); return true;
	};
	for (int i = 0; i < argCnt; i++) {
		if (stack[i].fType == eNumData && !stack[i].IsNan()) { if (!addVal(stack[i].fDouble)) { stack[0] = gValueNan; return; } }
		else if (stack[i].fType == eRangeData) {
			range r = stack[i].fRange; CContainer* src = GetRangeContainer(stack, i, cells);
			for (int row = r.top; row <= r.bottom; row++) for (int col = r.left; col <= r.right; col++) {
				Value v; src->GetValue(cell(col, row), v);
				if (v.fType == eNumData && !v.IsNan() && !addVal(v.fDouble)) { stack[0] = gValueNan; return; }
			}
		}
	}
	stack[0] = round(exp(lgamma(sumN + 1.0) - logDen));
}
void SERIESSUMFunction(Value* stack, int argCnt, CContainer* cells) {
	double x, n, m;
	if (argCnt != 4 || !GetDoubleArgument(stack, argCnt, 1, &x) || !GetDoubleArgument(stack, argCnt, 2, &n) || !GetDoubleArgument(stack, argCnt, 3, &m)) { stack[0] = gValueNan; return; }
	std::vector<double> coeffs;
	if (stack[3].fType == eNumData && !stack[3].IsNan()) coeffs.push_back(stack[3].fDouble);
	else if (stack[3].fType == eRangeData) {
		range r = stack[3].fRange; CContainer* src = GetRangeContainer(stack, 3, cells);
		for (int row = r.top; row <= r.bottom; row++) for (int col = r.left; col <= r.right; col++) {
			Value v; src->GetValue(cell(col, row), v); if (v.fType == eNumData && !v.IsNan()) coeffs.push_back(v.fDouble);
		}
	}
	double res = 0.0; for (size_t i = 0; i < coeffs.size(); i++) res += coeffs[i] * pow(x, n + i * m);
	stack[0] = res;
}
void SQRTPIFunction(Value* stack, int argCnt, CContainer*) { double x; stack[0] = (argCnt == 1 && GetDoubleArgument(stack, argCnt, 1, &x) && x >= 0.0) ? sqrt(x * M_PI) : gValueNan; }
void BASEFunction(Value* stack, int argCnt, CContainer*) {
	double num, rad, minL = 0;
	if (argCnt < 2 || !GetDoubleArgument(stack, argCnt, 1, &num) || !GetDoubleArgument(stack, argCnt, 2, &rad)) { stack[0] = gValueNan; return; }
	if (argCnt >= 3) GetDoubleArgument(stack, argCnt, 3, &minL);
	long long v = (long long)trunc(num); int b = (int)floor(rad), ml = std::min(64, std::max(0, (int)floor(minL)));
	if (v < 0 || b < 2 || b > 36) { stack[0] = gValueNan; return; }
	const char* digits = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
	std::string s; if (v == 0) s = "0"; else while (v > 0) { s.push_back(digits[v % b]); v /= b; }
	while ((int)s.size() < ml) s.push_back('0');
	std::reverse(s.begin(), s.end()); stack[0] = s.c_str();
}
void DECIMALFunction(Value* stack, int argCnt, CContainer*) {
	char txt[128]; double rad;
	if (argCnt != 2 || !GetTextArgument(stack, argCnt, 1, txt) || !GetDoubleArgument(stack, argCnt, 2, &rad)) { stack[0] = gValueNan; return; }
	int b = (int)floor(rad); if (b < 2 || b > 36 || txt[0] == 0) { stack[0] = gValueNan; return; }
	char* ep = NULL; long long v = strtoll(txt, &ep, b);
	if (ep == txt || *ep != '\0') { stack[0] = gValueNan; return; }
	stack[0] = (double)v;
}

void SUMSQFunction(Value* stack, int argCnt, CContainer* cells) {
	double s = 0.0;
	for (int i = 0; i < argCnt; i++) {
		if (stack[i].fType == eNumData && !stack[i].IsNan()) s += stack[i].fDouble * stack[i].fDouble;
		else if (stack[i].fType == eRangeData) {
			range r = stack[i].fRange; CContainer* src = GetRangeContainer(stack, i, cells);
			for (int row = r.top; row <= r.bottom; row++) for (int col = r.left; col <= r.right; col++) {
				Value v; src->GetValue(cell(col, row), v); if (v.fType == eNumData && !v.IsNan()) s += v.fDouble * v.fDouble;
			}
		}
	}
	stack[0] = s;
}
static void SumPairOp(Value* stack, int argCnt, CContainer* cells, int mode) {
	if (argCnt != 2) { stack[0] = gValueNan; return; }
	auto readV = [&](int idx, std::vector<double>& out) {
		if (stack[idx].fType == eNumData && !stack[idx].IsNan()) out.push_back(stack[idx].fDouble);
		else if (stack[idx].fType == eRangeData) {
			range r = stack[idx].fRange; CContainer* src = GetRangeContainer(stack, idx, cells);
			for (int row = r.top; row <= r.bottom; row++) for (int col = r.left; col <= r.right; col++) {
				Value v; src->GetValue(cell(col, row), v); out.push_back(v.fType == eNumData && !v.IsNan() ? v.fDouble : NAN);
			}
		}
	};
	std::vector<double> ax, ay; readV(0, ax); readV(1, ay);
	if (ax.size() != ay.size() || ax.empty()) { stack[0] = gValueNan; return; }
	double s = 0.0;
	for (size_t i = 0; i < ax.size(); i++) {
		if (isnan(ax[i]) || isnan(ay[i])) continue;
		if (mode == 0) s += ax[i] * ax[i] - ay[i] * ay[i];
		else if (mode == 1) s += ax[i] * ax[i] + ay[i] * ay[i];
		else { double d = ax[i] - ay[i]; s += d * d; }
	}
	stack[0] = s;
}
void SUMX2MY2Function(Value* stack, int argCnt, CContainer* c) { SumPairOp(stack, argCnt, c, 0); }
void SUMX2PY2Function(Value* stack, int argCnt, CContainer* c) { SumPairOp(stack, argCnt, c, 1); }
void SUMXMY2Function(Value* stack, int argCnt, CContainer* c) { SumPairOp(stack, argCnt, c, 2); }
void ROMANFunction(Value* stack, int argCnt, CContainer*) {
	double x; if (argCnt < 1 || !GetDoubleArgument(stack, argCnt, 1, &x)) { stack[0] = gValueNan; return; }
	int n = (int)trunc(x); if (n < 0 || n > 3999) { stack[0] = gValueNan; return; }
	if (n == 0) { stack[0] = ""; return; }
	static const int vals[] = {1000,900,500,400,100,90,50,40,10,9,5,4,1};
	static const char* syms[] = {"M","CM","D","CD","C","XC","L","XL","X","IX","V","IV","I"};
	std::string out; for (int i = 0; i < 13; i++) while (n >= vals[i]) { out += syms[i]; n -= vals[i]; }
	stack[0] = out.c_str();
}
void ARABICFunction(Value* stack, int argCnt, CContainer*) {
	char txt[64]; if (argCnt != 1 || !GetTextArgument(stack, argCnt, 1, txt)) { stack[0] = gValueNan; return; }
	auto rval = [](char c) -> int {
		switch (toupper((unsigned char)c)) { case 'I': return 1; case 'V': return 5; case 'X': return 10; case 'L': return 50; case 'C': return 100; case 'D': return 500; case 'M': return 1000; default: return 0; }
	};
	int res = 0, len = (int)strlen(txt);
	for (int i = 0; i < len; i++) {
		int v1 = rval(txt[i]); if (v1 == 0) { stack[0] = gValueNan; return; }
		int v2 = (i + 1 < len) ? rval(txt[i + 1]) : 0;
		if (v1 < v2) { res += (v2 - v1); i++; } else res += v1;
	}
	stack[0] = (double)res;
}
void CEILPRECFunction(Value* stack, int argCnt, CContainer*) {
	double x, sig = 1; if (argCnt < 1 || !GetDoubleArgument(stack, argCnt, 1, &x)) { stack[0] = gValueNan; return; }
	if (argCnt >= 2) GetDoubleArgument(stack, argCnt, 2, &sig);
	sig = fabs(sig); stack[0] = (sig == 0.0) ? 0.0 : (ceil(x / sig) * sig);
}
void FLRPRECFunction(Value* stack, int argCnt, CContainer*) {
	double x, sig = 1; if (argCnt < 1 || !GetDoubleArgument(stack, argCnt, 1, &x)) { stack[0] = gValueNan; return; }
	if (argCnt >= 2) GetDoubleArgument(stack, argCnt, 2, &sig);
	sig = fabs(sig); stack[0] = (sig == 0.0) ? 0.0 : (floor(x / sig) * sig);
}
void BITANDFunction(Value* stack, int argCnt, CContainer*) { double a, b; if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 1, &a) || !GetDoubleArgument(stack, argCnt, 2, &b) || a < 0 || b < 0) { stack[0] = gValueNan; return; } stack[0] = (double)((uint64_t)trunc(a) & (uint64_t)trunc(b)); }
void BITORFunction(Value* stack, int argCnt, CContainer*) { double a, b; if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 1, &a) || !GetDoubleArgument(stack, argCnt, 2, &b) || a < 0 || b < 0) { stack[0] = gValueNan; return; } stack[0] = (double)((uint64_t)trunc(a) | (uint64_t)trunc(b)); }
void BITXORFunction(Value* stack, int argCnt, CContainer*) { double a, b; if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 1, &a) || !GetDoubleArgument(stack, argCnt, 2, &b) || a < 0 || b < 0) { stack[0] = gValueNan; return; } stack[0] = (double)((uint64_t)trunc(a) ^ (uint64_t)trunc(b)); }
void BITLSHFTFunction(Value* stack, int argCnt, CContainer*) { double a, s; if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 1, &a) || !GetDoubleArgument(stack, argCnt, 2, &s) || a < 0) { stack[0] = gValueNan; return; } int sh = (int)trunc(s); stack[0] = (sh >= 0) ? (double)((uint64_t)trunc(a) << sh) : (double)((uint64_t)trunc(a) >> (-sh)); }
void BITRSHFTFunction(Value* stack, int argCnt, CContainer*) { double a, s; if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 1, &a) || !GetDoubleArgument(stack, argCnt, 2, &s) || a < 0) { stack[0] = gValueNan; return; } int sh = (int)trunc(s); stack[0] = (sh >= 0) ? (double)((uint64_t)trunc(a) >> sh) : (double)((uint64_t)trunc(a) << (-sh)); }
void DELTAFunction(Value* stack, int argCnt, CContainer*) { double a, b = 0; if (argCnt < 1 || !GetDoubleArgument(stack, argCnt, 1, &a)) { stack[0] = gValueNan; return; } if (argCnt >= 2) GetDoubleArgument(stack, argCnt, 2, &b); stack[0] = (a == b) ? 1.0 : 0.0; }
void GESTEPFunction(Value* stack, int argCnt, CContainer*) { double a, s = 0; if (argCnt < 1 || !GetDoubleArgument(stack, argCnt, 1, &a)) { stack[0] = gValueNan; return; } if (argCnt >= 2) GetDoubleArgument(stack, argCnt, 2, &s); stack[0] = (a >= s) ? 1.0 : 0.0; }
