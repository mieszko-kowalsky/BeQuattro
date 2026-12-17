#include <functional>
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
	Functions.statistics.c
	
	Copyright 1997, Hekkelman Programmatuur
	
	Part of Sum-It for the BeBox version 1.1.

*/

#include "Container.h"
#include "CellIterator.h"
#include "Formula.h"
#include "FunctionUtils.h"
#include "Functions.h"
#include "Globals.h"
#include "Set.h"

#include <algorithm>
#include <vector>

void COUNTAFunction(Value *stack, int argCnt, CContainer *cells)
{
	int i;
	long countedCells;
	range cRange;
	cell c;
	Value val;
	double d;
	bool b;
	time_t date;
	char s[256];

	countedCells = 0;

	for (i = 1; i <= argCnt; i++)
	{
		if (GetBooleanArgument(stack, argCnt, i, &b))
		{
			countedCells++;
		}
		else if (GetDoubleArgument(stack, argCnt, i, &d))
		{
			countedCells++;
		}
		else if (GetTimeArgument(stack, argCnt, i, &date))
		{
			countedCells++;
		}
		else if (GetTextArgument(stack, argCnt, i, s))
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
				if (val.fType != eNoData)
					countedCells++;
			}
		}
	}

	stack[0] = (double)countedCells;
}

void STDDEVFunction(Value *stack, int argCnt, CContainer *cells)
{
	VARIANCEFunction(stack, argCnt, cells);
//	if (stack[0].fType == eNumData && !isnan(stack[0].fDouble))
// deze if is overbodig, stack[0] is altijd een nummer, desnoods een nan
// en de sqrt van een nan is die nan zelf weer...
		stack[0].fDouble = sqrt(stack[0].fDouble);
}

void VARIANCEFunction(Value *stack, int argCnt, CContainer *cells)
{
	long countedCells = 0;
	range cRange;
	int i;
	cell c;
	double theResult, tmp, average;
	Value val;

	theResult = 0.0;
	average = 0.0;

	for (i = 1; i <= argCnt; i++)
	{

		if (GetDoubleArgument(stack, argCnt, i, &tmp))
		{
			average += tmp;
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
					average += val.fDouble;
					countedCells++;
				}
			}
		}
	}

	if (countedCells)
	{
		average /= countedCells;
		
		for (i = 1; i <= argCnt; i++)
		{
			if (GetDoubleArgument(stack, argCnt, i, &tmp))
				theResult += (tmp - average) * (tmp - average);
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
						theResult += (val.fDouble - average) * (val.fDouble - average);
				}
			}
		}
		
		theResult /= countedCells - 1;
	}

	stack[0] = theResult;
}

// MEDIAN/MODE (Fase 13): a differenza di AVG/VARIANCE sopra, che
// accumulano solo somme durante lo scorrimento, qui serve l'elenco
// completo dei valori (per ordinarli/confrontarli), quindi si
// raccolgono prima in un std::vector -- gia' usato altrove nel motore
// (Container.cpp), non un'introduzione nuova per questo file.

static void CollectNumbers(Value *stack, int argCnt, CContainer *cells,
	std::vector<double> &values, bool &invalidRange)
{
	range cRange;
	cell c;
	double tmp;
	Value val;

	invalidRange = false;
	for (int i = 1; i <= argCnt; i++)
	{
		if (GetDoubleArgument(stack, argCnt, i, &tmp))
			values.push_back(tmp);
		else if (GetRangeArgument(stack, argCnt, i, &cRange))
		{
			if (!cRange.IsValid())
			{
				invalidRange = true;
				return;
			}

			CContainer *rangeCells = GetRangeContainer(stack, i, cells);
			CCellIterator iter(rangeCells, &cRange);
			while (iter.NextExisting(c))
			{
				rangeCells->GetValue(c, val);
				if (val.fType == eNumData)
					values.push_back(val.fDouble);
			}
		}
	}
}

void MEDIANFunction(Value *stack, int argCnt, CContainer *cells)
{
	std::vector<double> values;
	bool invalidRange;

	CollectNumbers(stack, argCnt, cells, values, invalidRange);
	if (invalidRange)
	{
		stack[0] = gRefNan;
		return;
	}
	if (values.empty())
	{
		stack[0] = gValueNan;
		return;
	}

	std::sort(values.begin(), values.end());
	size_t n = values.size();
	stack[0] = (n % 2 == 0)
		? (values[n / 2 - 1] + values[n / 2]) / 2.0
		: values[n / 2];
}

void MODEFunction(Value *stack, int argCnt, CContainer *cells)
{
	std::vector<double> values;
	bool invalidRange;

	CollectNumbers(stack, argCnt, cells, values, invalidRange);
	if (invalidRange)
	{
		stack[0] = gRefNan;
		return;
	}
	if (values.empty())
	{
		stack[0] = gValueNan;
		return;
	}

	std::sort(values.begin(), values.end());

	double bestValue = values[0];
	int bestCount = 1, currentCount = 1;
	for (size_t i = 1; i < values.size(); i++)
	{
		currentCount = (values[i] == values[i - 1]) ? currentCount + 1 : 1;
		if (currentCount > bestCount)
		{
			bestCount = currentCount;
			bestValue = values[i];
		}
	}

	// Come in Excel: se nessun valore si ripete, MODE non ha una moda
	// da restituire.
	stack[0] = (bestCount >= 2) ? bestValue : gValueNan;
}

// RANK/LARGE/SMALL/AVERAGEIFS/MAXIFS/MINIFS/SUBTOTAL (Fase 26, vedi
// ROADMAP.md "v3.0 Consolidation"): assenti dalle funzioni originali
// di Sum-It, mancanti confrontando la tabella con l'elenco standard di
// Excel.

void RANKFunction(Value *stack, int argCnt, CContainer *cells)
{
	double number, orderArg = 0;
	range refRange;

	if (CheckForNanParameters(stack, argCnt))
		return;

	if (!GetDoubleArgument(stack, argCnt, 1, &number)
		|| !GetRangeArgument(stack, argCnt, 2, &refRange) || !refRange.IsValid())
	{
		stack[0] = gRefNan;
		return;
	}

	bool ascending = argCnt >= 3 && GetDoubleArgument(stack, argCnt, 3, &orderArg) && orderArg != 0;
	CContainer *refCells = GetRangeContainer(stack, 2, cells);

	bool found = false;
	int rank = 1;
	CCellIterator iter(refCells, &refRange);
	cell c;
	while (iter.NextExisting(c))
	{
		Value val;
		refCells->GetValue(c, val);
		if (val.fType != eNumData)
			continue;
		if (val.fDouble == number)
			found = true;
		if (ascending ? (val.fDouble < number) : (val.fDouble > number))
			rank++;
	}

	stack[0] = found ? (double)rank : gValueNan;
}

// LARGE/SMALL(intervallo,k): k-esimo valore piu' grande/piccolo --
// "intervallo" e' un SOLO argomento (a differenza di MEDIAN/MODE sopra
// che ne accettano quanti se ne vuole tramite CollectNumbers): "k"
// stesso e' un numero semplice, non parte dei dati da ordinare, quindi
// CollectNumbers (che tratterebbe anche "k" come un altro valore da
// raccogliere) non e' la funzione giusta qui.
void LARGEFunction(Value *stack, int argCnt, CContainer *cells)
{
	range dataRange;
	double kArg;

	if (CheckForNanParameters(stack, argCnt))
		return;

	if (!GetRangeArgument(stack, argCnt, 1, &dataRange) || !dataRange.IsValid()
		|| !GetDoubleArgument(stack, argCnt, 2, &kArg))
	{
		stack[0] = gValueNan;
		return;
	}

	int k = static_cast<int>(rint(kArg));
	if (k < 1)
	{
		stack[0] = gValueNan;
		return;
	}

	CContainer *dataCells = GetRangeContainer(stack, 1, cells);
	std::vector<double> values;
	CCellIterator iter(dataCells, &dataRange);
	cell c;
	while (iter.NextExisting(c))
	{
		Value val;
		dataCells->GetValue(c, val);
		if (val.fType == eNumData)
			values.push_back(val.fDouble);
	}

	if (k > (int)values.size())
	{
		stack[0] = gValueNan;
		return;
	}

	std::sort(values.begin(), values.end(), std::greater<double>());
	stack[0] = values[k - 1];
}

void SMALLFunction(Value *stack, int argCnt, CContainer *cells)
{
	range dataRange;
	double kArg;

	if (CheckForNanParameters(stack, argCnt))
		return;

	if (!GetRangeArgument(stack, argCnt, 1, &dataRange) || !dataRange.IsValid()
		|| !GetDoubleArgument(stack, argCnt, 2, &kArg))
	{
		stack[0] = gValueNan;
		return;
	}

	int k = static_cast<int>(rint(kArg));
	if (k < 1)
	{
		stack[0] = gValueNan;
		return;
	}

	CContainer *dataCells = GetRangeContainer(stack, 1, cells);
	std::vector<double> values;
	CCellIterator iter(dataCells, &dataRange);
	cell c;
	while (iter.NextExisting(c))
	{
		Value val;
		dataCells->GetValue(c, val);
		if (val.fType == eNumData)
			values.push_back(val.fDouble);
	}

	if (k > (int)values.size())
	{
		stack[0] = gValueNan;
		return;
	}

	std::sort(values.begin(), values.end());
	stack[0] = values[k - 1];
}

// AVERAGEIFS/MAXIFS/MINIFS(intervallo_valori,intervallo_criterio1,
// criterio1,...): a differenza di AVERAGEIF/SUMIF/COUNTIF/COUNTIFS in
// Functions.math.cpp (dove l'intervallo dati e' l'ULTIMO argomento,
// opzionale), qui l'intervallo dati e' sempre il PRIMO -- stessa
// differenza gia' presente nella vera Excel fra le forme "IF" (Fase
// 13/14) e le piu' recenti "IFS" a piu' criteri. MatchesCriteria e'
// dichiarata "static" in Functions.math.cpp (non visibile qui): una
// copia identica locale, nessun modo pulito di condividerla fra i due
// file senza un header apposta solo per questo, fuori scope qui.
static bool MatchesCriteriaLocal(const Value &val, const Value &criteria)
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

	char *end = NULL;
	double critNum = strtod(crit, &end);
	if (end != crit && *end == 0)
		return val.fType == eNumData && val.fDouble == critNum;

	return val.fType == eTextData && strcasecmp(val.fText, crit) == 0;
}

// Comune a AVERAGEIFS/MAXIFS/MINIFS sotto: risolve l'intervallo valori
// (arg 1) e le coppie intervallo/criterio (arg 2+), poi chiama
// "visit(valueVal)" per ogni posizione dove TUTTE le coppie
// corrispondono -- ogni funzione decide da sola cosa farne (media,
// massimo, minimo).
template <typename Visitor>
static bool VisitIfsMatches(Value *stack, int argCnt, CContainer *cells, Visitor visit)
{
	const int kMaxPairs = 12; // vedi kMaxStackHeight in Formula.h

	if (argCnt < 3 || (argCnt - 1) % 2 != 0 || (argCnt - 1) / 2 > kMaxPairs)
		return false;

	range valueRange;
	if (!GetRangeArgument(stack, argCnt, 1, &valueRange) || !valueRange.IsValid())
		return false;
	CContainer *valueCells = GetRangeContainer(stack, 1, cells);

	int pairCount = (argCnt - 1) / 2;
	range ranges[kMaxPairs];
	CContainer *rangeCells[kMaxPairs];
	for (int p = 0; p < pairCount; p++)
	{
		int rangeArgNr = 2 + 2 * p;
		if (!GetRangeArgument(stack, argCnt, rangeArgNr, &ranges[p]) || !ranges[p].IsValid())
			return false;
		rangeCells[p] = GetRangeContainer(stack, rangeArgNr, cells);
	}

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
			int critArgNr = 3 + 2 * p;
			if (!MatchesCriteriaLocal(val, stack[critArgNr - 1]))
				allMatch = false;
		}
		if (!allMatch)
			continue;

		cell target(valueRange.left + (c.h - ranges[0].left),
			valueRange.top + (c.v - ranges[0].top));
		Value valueVal;
		valueCells->GetValue(target, valueVal);
		if (valueVal.fType == eNumData)
			visit(valueVal.fDouble);
	}

	return true;
}

// AVERAGEIFS (10 caratteri) non entra nel campo funcName[10] a
// lunghezza fissa della risorsa 'Func': registrata internamente come
// "AVGIFS" (vedi funcs_by_nr.r), alias in GetFunctionNr (Utils.cpp)
// verso lo stesso funcNr, identico principio di
// SUBSTITUTE/NETWORKDAYS/CEILING.MATH/CONCATENATE/LOG10.
void AVERAGEIFSFunction(Value *stack, int argCnt, CContainer *cells)
{
	double sum = 0.0;
	long count = 0;
	bool ok = VisitIfsMatches(stack, argCnt, cells, [&](double v) { sum += v; count++; });
	stack[0] = (ok && count > 0) ? sum / count : gRefNan;
}

void MAXIFSFunction(Value *stack, int argCnt, CContainer *cells)
{
	double best = 0.0;
	bool found = false;
	bool ok = VisitIfsMatches(stack, argCnt, cells, [&](double v) {
		if (!found || v > best) { best = v; found = true; }
	});
	stack[0] = (ok && found) ? best : (ok ? 0.0 : gRefNan);
}

void MINIFSFunction(Value *stack, int argCnt, CContainer *cells)
{
	double best = 0.0;
	bool found = false;
	bool ok = VisitIfsMatches(stack, argCnt, cells, [&](double v) {
		if (!found || v < best) { best = v; found = true; }
	});
	stack[0] = (ok && found) ? best : (ok ? 0.0 : gRefNan);
}

// SUBTOTAL(numero_funzione,intervallo1,...): solo le sei aggregazioni
// piu' comuni (AVERAGE/COUNT/COUNTA/MAX/MIN/SUM, codici 1-5 e 9, o
// 101-105/109 per la variante "ignora le righe nascoste" -- questo
// motore non tiene traccia di quali righe siano nascoste a livello di
// CContainer/funzione, solo SheetView lo sa, quindi la variante 100+
// si comporta esattamente come quella base, non ignora nulla in piu').
// PRODUCT/STDEV/STDEVP/VAR/VARP (6,7,8,10,11) non sono supportate.
// Excludes cells whose OWN formula is itself a SUBTOTAL call (real
// Excel behavior, to avoid double-counting a subtotal that's already
// included in another total over the same column) -- found by
// analyzing a real XLSX file (agile-kanban-board.xlsx, Vertex42): 5
// chained SUBTOTAL cells (H11/H15/H18/H22/H25) where the last one sums
// the whole H11:H24, including the 4 earlier SUBTOTAL cells on top of
// the raw data those same cells already total -- without this
// exclusion the final total was doubled (16 instead of 8), halving
// any percentage computed from it (12.5% instead of the correct 25%).
static bool IsNestedSubtotal(CContainer *rangeCells, cell c)
{
	void *formula = rangeCells->GetCellFormula(c);
	if (!formula)
		return false;
	CFormula form(formula);
	CSet funcs;
	form.CollectFunctionNrs(funcs);
	return funcs[kSUBTOTALFuncNr];
}

void SUBTOTALFunction(Value *stack, int argCnt, CContainer *cells)
{
	double funcNumArg;

	if (argCnt < 2 || !GetDoubleArgument(stack, argCnt, 1, &funcNumArg))
	{
		stack[0] = gValueNan;
		return;
	}

	int funcNum = static_cast<int>(rint(funcNumArg));
	if (funcNum > 100)
		funcNum -= 100;

	double sum = 0.0, maxVal = 0.0, minVal = 0.0;
	long count = 0, countA = 0;
	bool foundFirst = false;

	for (int i = 2; i <= argCnt; i++)
	{
		range r;
		if (!GetRangeArgument(stack, argCnt, i, &r) || !r.IsValid())
			continue;
		CContainer *rangeCells = GetRangeContainer(stack, i, cells);
		CCellIterator iter(rangeCells, &r);
		cell c;
		while (iter.NextExisting(c))
		{
			if (IsNestedSubtotal(rangeCells, c))
				continue;
			Value val;
			rangeCells->GetValue(c, val);
			if (val.fType != eNoData)
				countA++;
			if (val.fType == eNumData)
			{
				sum += val.fDouble;
				count++;
				if (!foundFirst || val.fDouble > maxVal)
					maxVal = val.fDouble;
				if (!foundFirst || val.fDouble < minVal)
					minVal = val.fDouble;
				foundFirst = true;
			}
		}
	}

	switch (funcNum)
	{
		case 1: stack[0] = count > 0 ? sum / count : gValueNan; break; // AVERAGE
		case 2: stack[0] = (double)count; break;                       // COUNT
		case 3: stack[0] = (double)countA; break;                      // COUNTA
		case 4: stack[0] = foundFirst ? maxVal : 0.0; break;           // MAX
		case 5: stack[0] = foundFirst ? minVal : 0.0; break;           // MIN
		case 9: stack[0] = sum; break;                                 // SUM
		default: stack[0] = gValueNan; break; // aggregazione non supportata
	}
}


static void CollectNumericArgs(Value* stack, int argCnt, CContainer* cells, std::vector<double>& out) {
	for (int i = 0; i < argCnt; i++) {
		if (stack[i].fType == eNumData && !stack[i].IsNan()) out.push_back(stack[i].fDouble);
		else if (stack[i].fType == eRangeData) {
			range r = stack[i].fRange; CContainer* src = GetRangeContainer(stack, i, cells);
			for (int row = r.top; row <= r.bottom; row++)
				for (int col = r.left; col <= r.right; col++) {
					Value v; src->GetValue(cell(col, row), v);
					if (v.fType == eNumData && !v.IsNan()) out.push_back(v.fDouble);
				}
		}
	}
}
static void CollectPairRanges(Value* stack, int argCnt, CContainer* cells, int idxY, int idxX, std::vector<double>& ys, std::vector<double>& xs) {
	if (argCnt <= std::max(idxY, idxX)) return;
	auto readSeq = [&](int idx, std::vector<double>& dst) {
		if (stack[idx].fType == eNumData && !stack[idx].IsNan()) dst.push_back(stack[idx].fDouble);
		else if (stack[idx].fType == eRangeData) {
			range r = stack[idx].fRange; CContainer* src = GetRangeContainer(stack, idx, cells);
			for (int row = r.top; row <= r.bottom; row++)
				for (int col = r.left; col <= r.right; col++) {
					Value v; src->GetValue(cell(col, row), v);
					dst.push_back((v.fType == eNumData && !v.IsNan()) ? v.fDouble : NAN);
				}
		}
	};
	std::vector<double> ry, rx; readSeq(idxY, ry); readSeq(idxX, rx);
	size_t n = std::min(ry.size(), rx.size());
	for (size_t i = 0; i < n; i++) if (!isnan(ry[i]) && !isnan(rx[i])) { ys.push_back(ry[i]); xs.push_back(rx[i]); }
}
void STDEVSFunction(Value* stack, int argCnt, CContainer* cells) {
	std::vector<double> v; CollectNumericArgs(stack, argCnt, cells, v);
	if (v.size() < 2) { stack[0] = gDivNan; return; }
	double m = 0, s = 0; for (double x : v) m += x; m /= v.size();
	for (double x : v) s += (x - m) * (x - m);
	stack[0] = sqrt(s / (v.size() - 1));
}
void STDEVPFunction(Value* stack, int argCnt, CContainer* cells) {
	std::vector<double> v; CollectNumericArgs(stack, argCnt, cells, v);
	if (v.empty()) { stack[0] = gDivNan; return; }
	double m = 0, s = 0; for (double x : v) m += x; m /= v.size();
	for (double x : v) s += (x - m) * (x - m);
	stack[0] = sqrt(s / v.size());
}
void VARSFunction(Value* stack, int argCnt, CContainer* cells) {
	std::vector<double> v; CollectNumericArgs(stack, argCnt, cells, v);
	if (v.size() < 2) { stack[0] = gDivNan; return; }
	double m = 0, s = 0; for (double x : v) m += x; m /= v.size();
	for (double x : v) s += (x - m) * (x - m);
	stack[0] = s / (v.size() - 1);
}
void VARPFunction(Value* stack, int argCnt, CContainer* cells) {
	std::vector<double> v; CollectNumericArgs(stack, argCnt, cells, v);
	if (v.empty()) { stack[0] = gDivNan; return; }
	double m = 0, s = 0; for (double x : v) m += x; m /= v.size();
	for (double x : v) s += (x - m) * (x - m);
	stack[0] = s / v.size();
}
void GEOMEANFunction(Value* stack, int argCnt, CContainer* cells) {
	std::vector<double> v; CollectNumericArgs(stack, argCnt, cells, v);
	if (v.empty()) { stack[0] = gValueNan; return; }
	double lsum = 0; for (double x : v) { if (x <= 0) { stack[0] = gValueNan; return; } lsum += log(x); }
	stack[0] = exp(lsum / v.size());
}
void HARMEANFunction(Value* stack, int argCnt, CContainer* cells) {
	std::vector<double> v; CollectNumericArgs(stack, argCnt, cells, v);
	if (v.empty()) { stack[0] = gValueNan; return; }
	double rsum = 0; for (double x : v) { if (x <= 0) { stack[0] = gValueNan; return; } rsum += 1.0 / x; }
	stack[0] = v.size() / rsum;
}
void DEVSQFunction(Value* stack, int argCnt, CContainer* cells) {
	std::vector<double> v; CollectNumericArgs(stack, argCnt, cells, v);
	if (v.empty()) { stack[0] = 0.0; return; }
	double m = 0, s = 0; for (double x : v) m += x; m /= v.size();
	for (double x : v) s += (x - m) * (x - m);
	stack[0] = s;
}
void AVEDEVFunction(Value* stack, int argCnt, CContainer* cells) {
	std::vector<double> v; CollectNumericArgs(stack, argCnt, cells, v);
	if (v.empty()) { stack[0] = gValueNan; return; }
	double m = 0, s = 0; for (double x : v) m += x; m /= v.size();
	for (double x : v) s += fabs(x - m);
	stack[0] = s / v.size();
}
void PERCENTILEFunction(Value* stack, int argCnt, CContainer* cells) {
	double k = 0; if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 1, &k) || k < 0.0 || k > 1.0) { stack[0] = gValueNan; return; }
	std::vector<double> v; CollectNumericArgs(stack, 1, cells, v);
	if (v.empty()) { stack[0] = gValueNan; return; }
	std::sort(v.begin(), v.end());
	double idx = k * (v.size() - 1); size_t lo = (size_t)floor(idx), hi = (size_t)ceil(idx);
	stack[0] = v[lo] + (idx - lo) * (v[hi] - v[lo]);
}
void QUARTILEFunction(Value* stack, int argCnt, CContainer* cells) {
	double q = 0; if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 1, &q) || q < 0 || q > 4) { stack[0] = gValueNan; return; }
	stack[1] = floor(q) * 0.25; PERCENTILEFunction(stack, 2, cells);
}
static bool CalcLinReg(const std::vector<double>& ys, const std::vector<double>& xs, double& slope, double& intercept, double& r) {
	size_t n = ys.size(); if (n < 2) return false;
	double mx = 0, my = 0; for (size_t i = 0; i < n; i++) { mx += xs[i]; my += ys[i]; } mx /= n; my /= n;
	double sxx = 0, syy = 0, sxy = 0;
	for (size_t i = 0; i < n; i++) { double dx = xs[i] - mx, dy = ys[i] - my; sxx += dx * dx; syy += dy * dy; sxy += dx * dy; }
	if (sxx == 0.0) return false;
	slope = sxy / sxx; intercept = my - slope * mx;
	r = (syy == 0.0) ? 0.0 : (sxy / sqrt(sxx * syy));
	return true;
}
void CORRELFunction(Value* stack, int argCnt, CContainer* cells) {
	std::vector<double> ys, xs; CollectPairRanges(stack, argCnt, cells, 0, 1, ys, xs);
	double sl, ic, r; if (!CalcLinReg(ys, xs, sl, ic, r) || r == 0.0) { stack[0] = gDivNan; return; }
	stack[0] = r;
}
void SLOPEFunction(Value* stack, int argCnt, CContainer* cells) {
	std::vector<double> ys, xs; CollectPairRanges(stack, argCnt, cells, 0, 1, ys, xs);
	double sl, ic, r; if (!CalcLinReg(ys, xs, sl, ic, r)) { stack[0] = gDivNan; return; }
	stack[0] = sl;
}
void INTERCEPTFunction(Value* stack, int argCnt, CContainer* cells) {
	std::vector<double> ys, xs; CollectPairRanges(stack, argCnt, cells, 0, 1, ys, xs);
	double sl, ic, r; if (!CalcLinReg(ys, xs, sl, ic, r)) { stack[0] = gDivNan; return; }
	stack[0] = ic;
}
void RSQFunction(Value* stack, int argCnt, CContainer* cells) {
	std::vector<double> ys, xs; CollectPairRanges(stack, argCnt, cells, 0, 1, ys, xs);
	double sl, ic, r; if (!CalcLinReg(ys, xs, sl, ic, r) || r == 0.0) { stack[0] = gDivNan; return; }
	stack[0] = r * r;
}
void FORECASTFunction(Value* stack, int argCnt, CContainer* cells) {
	double x = 0; if (argCnt != 3 || !GetDoubleArgument(stack, argCnt, 0, &x)) { stack[0] = gValueNan; return; }
	std::vector<double> ys, xs; CollectPairRanges(stack, argCnt, cells, 1, 2, ys, xs);
	double sl, ic, r; if (!CalcLinReg(ys, xs, sl, ic, r)) { stack[0] = gDivNan; return; }
	stack[0] = ic + sl * x;
}

static double StdNormPdf(double z) { return exp(-0.5 * z * z) / sqrt(2.0 * M_PI); }
static double StdNormCdf(double z) { return 0.5 * erfc(-z / sqrt(2.0)); }
static double StdNormInv(double p) {
	if (p <= 0.0 || p >= 1.0) return NAN;
	double z = 0.0;
	if (p < 0.5) z = -sqrt(-2.0 * log(p)); else z = sqrt(-2.0 * log(1.0 - p));
	for (int i = 0; i < 8; i++) {
		double err = StdNormCdf(z) - p;
		double pdf = StdNormPdf(z);
		if (pdf < 1e-15) break;
		z -= err / pdf;
	}
	return z;
}
void NORMDISTFunction(Value* stack, int argCnt, CContainer*) {
	double x, mean, sd; bool cum = true;
	if (argCnt != 4 || !GetDoubleArgument(stack, argCnt, 1, &x) || !GetDoubleArgument(stack, argCnt, 2, &mean) || !GetDoubleArgument(stack, argCnt, 3, &sd) || !GetBooleanArgument(stack, argCnt, 4, &cum) || sd <= 0.0) { stack[0] = gValueNan; return; }
	double z = (x - mean) / sd;
	stack[0] = cum ? StdNormCdf(z) : (StdNormPdf(z) / sd);
}
void NORMSDISTFunction(Value* stack, int argCnt, CContainer*) {
	double z; bool cum = true;
	if (argCnt < 1 || !GetDoubleArgument(stack, argCnt, 1, &z)) { stack[0] = gValueNan; return; }
	if (argCnt >= 2) GetBooleanArgument(stack, argCnt, 2, &cum);
	stack[0] = cum ? StdNormCdf(z) : StdNormPdf(z);
}
void NORMINVFunction(Value* stack, int argCnt, CContainer*) {
	double p, mean, sd;
	if (argCnt != 3 || !GetDoubleArgument(stack, argCnt, 1, &p) || !GetDoubleArgument(stack, argCnt, 2, &mean) || !GetDoubleArgument(stack, argCnt, 3, &sd) || sd <= 0.0 || p <= 0.0 || p >= 1.0) { stack[0] = gValueNan; return; }
	stack[0] = mean + sd * StdNormInv(p);
}
void NORMSINVFunction(Value* stack, int argCnt, CContainer*) {
	double p; if (argCnt != 1 || !GetDoubleArgument(stack, argCnt, 1, &p) || p <= 0.0 || p >= 1.0) { stack[0] = gValueNan; return; }
	stack[0] = StdNormInv(p);
}
void EXPONDISTFunction(Value* stack, int argCnt, CContainer*) {
	double x, lam; bool cum = true;
	if (argCnt != 3 || !GetDoubleArgument(stack, argCnt, 1, &x) || !GetDoubleArgument(stack, argCnt, 2, &lam) || !GetBooleanArgument(stack, argCnt, 3, &cum) || x < 0.0 || lam <= 0.0) { stack[0] = gValueNan; return; }
	stack[0] = cum ? (1.0 - exp(-lam * x)) : (lam * exp(-lam * x));
}
void POISSONFunction(Value* stack, int argCnt, CContainer*) {
	double x, mean; bool cum = true;
	if (argCnt != 3 || !GetDoubleArgument(stack, argCnt, 1, &x) || !GetDoubleArgument(stack, argCnt, 2, &mean) || !GetBooleanArgument(stack, argCnt, 3, &cum) || x < 0.0 || mean < 0.0) { stack[0] = gValueNan; return; }
	int k = (int)floor(x);
	auto pmf = [&](int j) { return exp(-mean + j * log(mean > 0 ? mean : 1e-300) - lgamma(j + 1.0)); };
	if (!cum) { stack[0] = (mean == 0.0) ? (k == 0 ? 1.0 : 0.0) : pmf(k); return; }
	double s = 0.0; for (int j = 0; j <= k; j++) s += (mean == 0.0 ? (j == 0 ? 1.0 : 0.0) : pmf(j));
	stack[0] = s;
}
void BINOMDISTFunction(Value* stack, int argCnt, CContainer*) {
	double ns, tr, pr; bool cum = true;
	if (argCnt != 4 || !GetDoubleArgument(stack, argCnt, 1, &ns) || !GetDoubleArgument(stack, argCnt, 2, &tr) || !GetDoubleArgument(stack, argCnt, 3, &pr) || !GetBooleanArgument(stack, argCnt, 4, &cum)) { stack[0] = gValueNan; return; }
	int k = (int)floor(ns), n = (int)floor(tr);
	if (k < 0 || k > n || pr < 0.0 || pr > 1.0) { stack[0] = gValueNan; return; }
	auto pmf = [&](int j) {
		if (pr == 0.0) return j == 0 ? 1.0 : 0.0;
		if (pr == 1.0) return j == n ? 1.0 : 0.0;
		double lc = lgamma(n + 1.0) - lgamma(j + 1.0) - lgamma(n - j + 1.0);
		return exp(lc + j * log(pr) + (n - j) * log(1.0 - pr));
	};
	if (!cum) { stack[0] = pmf(k); return; }
	double s = 0.0; for (int j = 0; j <= k; j++) s += pmf(j);
	stack[0] = s;
}
void WEIBULLFunction(Value* stack, int argCnt, CContainer*) {
	double x, a, b; bool cum = true;
	if (argCnt != 4 || !GetDoubleArgument(stack, argCnt, 1, &x) || !GetDoubleArgument(stack, argCnt, 2, &a) || !GetDoubleArgument(stack, argCnt, 3, &b) || !GetBooleanArgument(stack, argCnt, 4, &cum) || x < 0.0 || a <= 0.0 || b <= 0.0) { stack[0] = gValueNan; return; }
	double t = pow(x / b, a);
	stack[0] = cum ? (1.0 - exp(-t)) : ((a / pow(b, a)) * pow(x, a - 1.0) * exp(-t));
}
void LOGNORMDFunction(Value* stack, int argCnt, CContainer*) {
	double x, mean, sd; bool cum = true;
	if (argCnt < 3 || !GetDoubleArgument(stack, argCnt, 1, &x) || !GetDoubleArgument(stack, argCnt, 2, &mean) || !GetDoubleArgument(stack, argCnt, 3, &sd) || x <= 0.0 || sd <= 0.0) { stack[0] = gValueNan; return; }
	if (argCnt >= 4) GetBooleanArgument(stack, argCnt, 4, &cum);
	double z = (log(x) - mean) / sd;
	stack[0] = cum ? StdNormCdf(z) : (StdNormPdf(z) / (x * sd));
}
void GAMMALNFunction(Value* stack, int argCnt, CContainer*) { double x; stack[0] = (argCnt == 1 && GetDoubleArgument(stack, argCnt, 1, &x) && x > 0.0) ? lgamma(x) : gValueNan; }
void FISHERFunction(Value* stack, int argCnt, CContainer*) { double x; stack[0] = (argCnt == 1 && GetDoubleArgument(stack, argCnt, 1, &x) && x > -1.0 && x < 1.0) ? (0.5 * log((1.0 + x) / (1.0 - x))) : gValueNan; }
void FISHERINVFunction(Value* stack, int argCnt, CContainer*) { double y; stack[0] = (argCnt == 1 && GetDoubleArgument(stack, argCnt, 1, &y)) ? tanh(y) : gValueNan; }
void STANDARDIFunction(Value* stack, int argCnt, CContainer*) {
	double x, mean, sd;
	if (argCnt != 3 || !GetDoubleArgument(stack, argCnt, 1, &x) || !GetDoubleArgument(stack, argCnt, 2, &mean) || !GetDoubleArgument(stack, argCnt, 3, &sd) || sd <= 0.0) { stack[0] = gValueNan; return; }
	stack[0] = (x - mean) / sd;
}
void CONFIDENCFunction(Value* stack, int argCnt, CContainer*) {
	double alpha, sd, sz;
	if (argCnt != 3 || !GetDoubleArgument(stack, argCnt, 1, &alpha) || !GetDoubleArgument(stack, argCnt, 2, &sd) || !GetDoubleArgument(stack, argCnt, 3, &sz) || alpha <= 0.0 || alpha >= 1.0 || sd <= 0.0 || sz < 1.0) { stack[0] = gValueNan; return; }
	stack[0] = StdNormInv(1.0 - alpha * 0.5) * sd / sqrt(floor(sz));
}

static double SimpInt(std::function<double(double)> f, double a, double b, int steps = 400) {
	if (b <= a) return 0.0;
	double h = (b - a) / steps, s = f(a) + f(b);
	for (int i = 1; i < steps; i++) s += (i % 2 == 0 ? 2.0 : 4.0) * f(a + i * h);
	return s * h / 3.0;
}
static double ChiSqPdf(double x, double k) {
	if (x <= 0.0) return 0.0;
	return exp((0.5 * k - 1.0) * log(x) - 0.5 * x - 0.5 * k * log(2.0) - lgamma(0.5 * k));
}
void CHISQDISTFunction(Value* stack, int argCnt, CContainer*) {
	double x, k; bool cum = true;
	if (argCnt != 3 || !GetDoubleArgument(stack, argCnt, 1, &x) || !GetDoubleArgument(stack, argCnt, 2, &k) || !GetBooleanArgument(stack, argCnt, 3, &cum) || x < 0.0 || k < 1.0) { stack[0] = gValueNan; return; }
	k = floor(k);
	stack[0] = cum ? std::min(1.0, SimpInt([&](double t) { return ChiSqPdf(t, k); }, 1e-9, x, 600)) : ChiSqPdf(x, k);
}
void CHISQRTFunction(Value* stack, int argCnt, CContainer*) {
	double x, k; if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 1, &x) || !GetDoubleArgument(stack, argCnt, 2, &k) || x < 0.0 || k < 1.0) { stack[0] = gValueNan; return; }
	k = floor(k); stack[0] = std::max(0.0, 1.0 - SimpInt([&](double t) { return ChiSqPdf(t, k); }, 1e-9, x, 600));
}
static double StudentPdf(double t, double v) {
	return exp(lgamma(0.5 * (v + 1.0)) - lgamma(0.5 * v) - 0.5 * log(v * M_PI) - 0.5 * (v + 1.0) * log(1.0 + (t * t) / v));
}
void TDISTFunction(Value* stack, int argCnt, CContainer*) {
	double x, v; bool cum = true;
	if (argCnt != 3 || !GetDoubleArgument(stack, argCnt, 1, &x) || !GetDoubleArgument(stack, argCnt, 2, &v) || !GetBooleanArgument(stack, argCnt, 3, &cum) || v < 1.0) { stack[0] = gValueNan; return; }
	v = floor(v);
	if (!cum) { stack[0] = StudentPdf(x, v); return; }
	double half = SimpInt([&](double t) { return StudentPdf(t, v); }, 0.0, fabs(x), 500);
	stack[0] = (x >= 0.0) ? std::min(1.0, 0.5 + half) : std::max(0.0, 0.5 - half);
}
void TDIST2TFunction(Value* stack, int argCnt, CContainer*) {
	double x, v; if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 1, &x) || !GetDoubleArgument(stack, argCnt, 2, &v) || x < 0.0 || v < 1.0) { stack[0] = gValueNan; return; }
	v = floor(v); stack[0] = std::max(0.0, 1.0 - 2.0 * SimpInt([&](double t) { return StudentPdf(t, v); }, 0.0, x, 500));
}
void TDISTRTFunction(Value* stack, int argCnt, CContainer*) {
	double x, v; if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 1, &x) || !GetDoubleArgument(stack, argCnt, 2, &v) || v < 1.0) { stack[0] = gValueNan; return; }
	v = floor(v); double half = SimpInt([&](double t) { return StudentPdf(t, v); }, 0.0, fabs(x), 500);
	stack[0] = (x >= 0.0) ? std::max(0.0, 0.5 - half) : std::min(1.0, 0.5 + half);
}
static double FisherFPdf(double x, double d1, double d2) {
	if (x <= 0.0) return 0.0;
	double lb = lgamma(0.5 * d1) + lgamma(0.5 * d2) - lgamma(0.5 * (d1 + d2));
	return exp(0.5 * d1 * log(d1) + 0.5 * d2 * log(d2) + (0.5 * d1 - 1.0) * log(x) - 0.5 * (d1 + d2) * log(d2 + d1 * x) - lb);
}
void FDISTFunction(Value* stack, int argCnt, CContainer*) {
	double x, d1, d2; bool cum = true;
	if (argCnt != 4 || !GetDoubleArgument(stack, argCnt, 1, &x) || !GetDoubleArgument(stack, argCnt, 2, &d1) || !GetDoubleArgument(stack, argCnt, 3, &d2) || !GetBooleanArgument(stack, argCnt, 4, &cum) || x < 0.0 || d1 < 1.0 || d2 < 1.0) { stack[0] = gValueNan; return; }
	d1 = floor(d1); d2 = floor(d2);
	stack[0] = cum ? std::min(1.0, SimpInt([&](double t) { return FisherFPdf(t, d1, d2); }, 1e-9, x, 600)) : FisherFPdf(x, d1, d2);
}
void FDISTRTFunction(Value* stack, int argCnt, CContainer*) {
	double x, d1, d2; if (argCnt != 3 || !GetDoubleArgument(stack, argCnt, 1, &x) || !GetDoubleArgument(stack, argCnt, 2, &d1) || !GetDoubleArgument(stack, argCnt, 3, &d2) || x < 0.0 || d1 < 1.0 || d2 < 1.0) { stack[0] = gValueNan; return; }
	d1 = floor(d1); d2 = floor(d2); stack[0] = std::max(0.0, 1.0 - SimpInt([&](double t) { return FisherFPdf(t, d1, d2); }, 1e-9, x, 600));
}
void NEGBINOMFunction(Value* stack, int argCnt, CContainer*) {
	double nf, ns, p; bool cum = true;
	if (argCnt != 4 || !GetDoubleArgument(stack, argCnt, 1, &nf) || !GetDoubleArgument(stack, argCnt, 2, &ns) || !GetDoubleArgument(stack, argCnt, 3, &p) || !GetBooleanArgument(stack, argCnt, 4, &cum) || nf < 0 || ns < 1 || p <= 0 || p > 1) { stack[0] = gValueNan; return; }
	int k = (int)floor(nf), r = (int)floor(ns);
	auto pmf = [&](int j) { double lc = lgamma(j + r) - lgamma(r) - lgamma(j + 1); return exp(lc + r * log(p) + j * log(std::max(1e-300, 1.0 - p))); };
	if (!cum) { stack[0] = pmf(k); return; }
	double s = 0; for (int j = 0; j <= k; j++) s += pmf(j); stack[0] = s;
}
void HYPGEOMFunction(Value* stack, int argCnt, CContainer*) {
	double ss, ns, ps, np; bool cum = true;
	if (argCnt != 5 || !GetDoubleArgument(stack, argCnt, 1, &ss) || !GetDoubleArgument(stack, argCnt, 2, &ns) || !GetDoubleArgument(stack, argCnt, 3, &ps) || !GetDoubleArgument(stack, argCnt, 4, &np) || !GetBooleanArgument(stack, argCnt, 5, &cum)) { stack[0] = gValueNan; return; }
	int k = (int)floor(ss), n = (int)floor(ns), M = (int)floor(ps), N = (int)floor(np);
	if (k < 0 || n <= 0 || M < 0 || N <= 0 || n > N || M > N || k > n || k > M) { stack[0] = gValueNan; return; }
	auto lcomb = [](int a, int b) { return lgamma(a + 1.0) - lgamma(b + 1.0) - lgamma(a - b + 1.0); };
	auto pmf = [&](int j) { return exp(lcomb(M, j) + lcomb(N - M, n - j) - lcomb(N, n)); };
	if (!cum) { stack[0] = pmf(k); return; }
	double s = 0; for (int j = std::max(0, n - (N - M)); j <= k; j++) s += pmf(j); stack[0] = s;
}

void PCTEXCFunction(Value* stack, int argCnt, CContainer* cells) {
	double k = 0; if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 2, &k)) { stack[0] = gValueNan; return; }
	std::vector<double> v; CollectNumericArgs(stack, 1, cells, v);
	double n = (double)v.size(); if (n < 1 || k <= 1.0 / (n + 1.0) || k >= n / (n + 1.0)) { stack[0] = gValueNan; return; }
	std::sort(v.begin(), v.end()); double idx = k * (n + 1.0) - 1.0; size_t lo = (size_t)floor(idx), hi = (size_t)ceil(idx);
	stack[0] = v[lo] + (idx - lo) * (v[hi] - v[lo]);
}
void QUARTEXCFunction(Value* stack, int argCnt, CContainer* cells) {
	double q = 0; if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 2, &q) || q < 1 || q > 3) { stack[0] = gValueNan; return; }
	stack[1] = floor(q) * 0.25; PCTEXCFunction(stack, 2, cells);
}
void PCTRANKFunction(Value* stack, int argCnt, CContainer* cells) {
	double x = 0, sig = 3; if (argCnt < 2 || !GetDoubleArgument(stack, argCnt, 2, &x)) { stack[0] = gValueNan; return; }
	if (argCnt >= 3) GetDoubleArgument(stack, argCnt, 3, &sig);
	std::vector<double> v; CollectNumericArgs(stack, 1, cells, v);
	if (v.empty()) { stack[0] = gValueNan; return; }
	std::sort(v.begin(), v.end()); if (x < v.front() || x > v.back()) { stack[0] = gValueNan; return; }
	int less = 0; for (double a : v) if (a < x) less++;
	double r = (v.size() == 1) ? 1.0 : ((double)less / (v.size() - 1));
	double p = pow(10.0, floor(sig)); stack[0] = trunc(r * p) / p;
}
void COVARPFunction(Value* stack, int argCnt, CContainer* cells) {
	std::vector<double> ys, xs; CollectPairRanges(stack, argCnt, cells, 0, 1, ys, xs);
	if (ys.empty()) { stack[0] = gDivNan; return; }
	double mx = 0, my = 0, s = 0; for (size_t i = 0; i < ys.size(); i++) { mx += xs[i]; my += ys[i]; } mx /= ys.size(); my /= ys.size();
	for (size_t i = 0; i < ys.size(); i++)
		s += (xs[i] - mx) * (ys[i] - my);
	stack[0] = s / ys.size();
}
void COVARSFunction(Value* stack, int argCnt, CContainer* cells) {
	std::vector<double> ys, xs; CollectPairRanges(stack, argCnt, cells, 0, 1, ys, xs);
	if (ys.size() < 2) { stack[0] = gDivNan; return; }
	double mx = 0, my = 0, s = 0; for (size_t i = 0; i < ys.size(); i++) { mx += xs[i]; my += ys[i]; } mx /= ys.size(); my /= ys.size();
	for (size_t i = 0; i < ys.size(); i++)
		s += (xs[i] - mx) * (ys[i] - my);
	stack[0] = s / (ys.size() - 1);
}
void SKEWFunction(Value* stack, int argCnt, CContainer* cells) {
	std::vector<double> v; CollectNumericArgs(stack, argCnt, cells, v);
	size_t n = v.size(); if (n < 3) { stack[0] = gDivNan; return; }
	double m = 0, s2 = 0, s3 = 0; for (double x : v) m += x; m /= n;
	for (double x : v) { double d = x - m; s2 += d * d; s3 += d * d * d; }
	double sd = sqrt(s2 / (n - 1)); if (sd == 0.0) { stack[0] = gDivNan; return; }
	stack[0] = (n / ((double)(n - 1) * (n - 2))) * (s3 / (sd * sd * sd));
}
void KURTFunction(Value* stack, int argCnt, CContainer* cells) {
	std::vector<double> v; CollectNumericArgs(stack, argCnt, cells, v);
	size_t n = v.size(); if (n < 4) { stack[0] = gDivNan; return; }
	double m = 0, s2 = 0, s4 = 0; for (double x : v) m += x; m /= n;
	for (double x : v) { double d = x - m; s2 += d * d; s4 += d * d * d * d; }
	double sd = sqrt(s2 / (n - 1)); if (sd == 0.0) { stack[0] = gDivNan; return; }
	double c1 = (double)(n * (n + 1)) / ((n - 1) * (n - 2) * (n - 3));
	double c2 = 3.0 * (n - 1) * (n - 1) / ((double)(n - 2) * (n - 3));
	stack[0] = c1 * (s4 / (sd * sd * sd * sd)) - c2;
}
void TRIMMEANFunction(Value* stack, int argCnt, CContainer* cells) {
	double pct = 0; if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 2, &pct) || pct < 0.0 || pct >= 1.0) { stack[0] = gValueNan; return; }
	std::vector<double> v; CollectNumericArgs(stack, 1, cells, v);
	if (v.empty()) { stack[0] = gValueNan; return; }
	std::sort(v.begin(), v.end()); size_t cut = (size_t)floor(v.size() * pct * 0.5);
	double s = 0; size_t cnt = 0; for (size_t i = cut; i < v.size() - cut; i++) { s += v[i]; cnt++; }
	stack[0] = cnt > 0 ? (s / cnt) : gValueNan;
}
void RANKAVGFunction(Value* stack, int argCnt, CContainer* cells) {
	double num = 0, ord = 0; if (argCnt < 2 || !GetDoubleArgument(stack, argCnt, 1, &num) || stack[1].fType != eRangeData) { stack[0] = gValueNan; return; }
	if (argCnt >= 3) GetDoubleArgument(stack, argCnt, 3, &ord);
	range r = stack[1].fRange; CContainer* src = GetRangeContainer(stack, 1, cells);
	std::vector<double> v;
	for (int row = r.top; row <= r.bottom; row++) for (int col = r.left; col <= r.right; col++) {
		Value cv; src->GetValue(cell(col, row), cv); if (cv.fType == eNumData && !cv.IsNan()) v.push_back(cv.fDouble);
	}
	int better = 0, eq = 0;
	for (double x : v) { if (x == num) eq++; else if (ord == 0 ? (x > num) : (x < num)) better++; }
	stack[0] = eq == 0 ? gValueNan : (better + 1.0 + (eq - 1.0) * 0.5);
}

static bool MatchDbCriterion(Value cellVal, Value critVal) {
	if (critVal.fType == eNoData) return true;
	if (critVal.fType == eNumData && !critVal.IsNan())
		return (cellVal.fType == eNumData && !cellVal.IsNan() && fabs(cellVal.fDouble - critVal.fDouble) < 1e-12);
	if (critVal.fType == eBoolData)
		return (cellVal.fType == eBoolData && cellVal.fBool == critVal.fBool);
	if (critVal.fType != eTextData || !critVal.fText) return false;
	const char* s = critVal.fText;
	if (!s[0]) return true;
	int op = 0; // 0:eq, 1:ne, 2:lt, 3:le, 4:gt, 5:ge
	if (s[0] == '<' && s[1] == '>') { op = 1; s += 2; }
	else if (s[0] == '<' && s[1] == '=') { op = 3; s += 2; }
	else if (s[0] == '>' && s[1] == '=') { op = 5; s += 2; }
	else if (s[0] == '<') { op = 2; s += 1; }
	else if (s[0] == '>') { op = 4; s += 1; }
	else if (s[0] == '=') { op = 0; s += 1; }
	char* ep = NULL; double cn = strtod(s, &ep);
	if (s[0] && ep != s && *ep == '\0' && cellVal.fType == eNumData && !cellVal.IsNan()) {
		double v = cellVal.fDouble;
		switch (op) { case 0: return fabs(v - cn) < 1e-12; case 1: return fabs(v - cn) >= 1e-12; case 2: return v < cn; case 3: return v <= cn; case 4: return v > cn; case 5: return v >= cn; }
	}
	std::string cs;
	if (cellVal.fType == eTextData && cellVal.fText) cs = cellVal.fText;
	else if (cellVal.fType == eNumData && !cellVal.IsNan()) { char b[64]; snprintf(b, sizeof(b), "%g", cellVal.fDouble); cs = b; }
	else if (cellVal.fType == eBoolData) cs = cellVal.fBool ? "TRUE" : "FALSE";
	int cmp = strcasecmp(cs.c_str(), s);
	switch (op) { case 0: return cmp == 0; case 1: return cmp != 0; case 2: return cmp < 0; case 3: return cmp <= 0; case 4: return cmp > 0; case 5: return cmp >= 0; }
	return false;
}

static void EvalDbFunc(Value* stack, int argCnt, CContainer* cells, int mode) {
	if (argCnt != 3 || stack[0].fType != eRangeData || stack[2].fType != eRangeData) { stack[0] = gValueNan; return; }
	range db = stack[0].fRange, cr = stack[2].fRange;
	CContainer* dbC = GetRangeContainer(stack, 0, cells); CContainer* crC = GetRangeContainer(stack, 2, cells);
	if (db.bottom <= db.top || cr.bottom <= cr.top) { stack[0] = gValueNan; return; }
	int targetCol = -1;
	if (stack[1].fType == eNumData && !stack[1].IsNan()) {
		int idx = (int)floor(stack[1].fDouble);
		if (idx >= 1 && db.left + idx - 1 <= db.right) targetCol = db.left + idx - 1;
	} else if (stack[1].fType == eTextData && stack[1].fText) {
		for (int c = db.left; c <= db.right; c++) {
			Value hv; dbC->GetValue(cell(c, db.top), hv);
			if (hv.fType == eTextData && hv.fText && strcasecmp(hv.fText, stack[1].fText) == 0) { targetCol = c; break; }
		}
	}
	if (targetCol < 0) { stack[0] = gValueNan; return; }
	std::vector<int> critCols(cr.right - cr.left + 1, -1);
	for (int cc = cr.left; cc <= cr.right; cc++) {
		Value ch; crC->GetValue(cell(cc, cr.top), ch);
		if (ch.fType != eTextData || !ch.fText) continue;
		for (int c = db.left; c <= db.right; c++) {
			Value dh; dbC->GetValue(cell(c, db.top), dh);
			if (dh.fType == eTextData && dh.fText && strcasecmp(dh.fText, ch.fText) == 0) { critCols[cc - cr.left] = c; break; }
		}
	}
	std::vector<double> nums; int nonEmpty = 0; Value lastMatch;
	for (int r = db.top + 1; r <= db.bottom; r++) {
		bool rowOk = false;
		for (int crow = cr.top + 1; crow <= cr.bottom && !rowOk; crow++) {
			bool andOk = true; bool anyCrit = false;
			for (int cc = cr.left; cc <= cr.right; cc++) {
				Value cv; crC->GetValue(cell(cc, crow), cv);
				if (cv.fType == eNoData) continue;
				anyCrit = true; int mcol = critCols[cc - cr.left];
				if (mcol < 0) { andOk = false; break; }
				Value dv; dbC->GetValue(cell(mcol, r), dv);
				if (!MatchDbCriterion(dv, cv)) { andOk = false; break; }
			}
			if (anyCrit && andOk) rowOk = true;
		}
		if (!rowOk) continue;
		Value tv; dbC->GetValue(cell(targetCol, r), tv);
		if (tv.fType != eNoData) { nonEmpty++; lastMatch = tv; }
		if (tv.fType == eNumData && !tv.IsNan()) nums.push_back(tv.fDouble);
	}
	if (mode == 0) { double s = 0; for (double x : nums) s += x; stack[0] = s; }
	else if (mode == 1) { if (nums.empty()) stack[0] = gDivNan; else { double s = 0; for (double x : nums) s += x; stack[0] = s / nums.size(); } }
	else if (mode == 2) stack[0] = (double)nums.size();
	else if (mode == 3) stack[0] = (double)nonEmpty;
	else if (mode == 4) { stack[0] = nums.empty() ? 0.0 : *std::min_element(nums.begin(), nums.end()); }
	else if (mode == 5) { stack[0] = nums.empty() ? 0.0 : *std::max_element(nums.begin(), nums.end()); }
	else if (mode == 6) { if (nonEmpty == 1) stack[0] = lastMatch; else stack[0] = gValueNan; }
	else if (mode == 7 || mode == 8) {
		if (nums.size() < 2) { stack[0] = gDivNan; return; }
		double m = 0, s = 0; for (double x : nums) m += x; m /= nums.size();
		for (double x : nums) s += (x - m) * (x - m);
		double var = s / (nums.size() - 1); stack[0] = (mode == 7) ? sqrt(var) : var;
	} else if (mode == 9) { double p = nums.empty() ? 0.0 : 1.0; for (double x : nums) p *= x; stack[0] = p; }
}
void DSUMFunction(Value* s, int a, CContainer* c) { EvalDbFunc(s, a, c, 0); }
void DAVERAGEFunction(Value* s, int a, CContainer* c) { EvalDbFunc(s, a, c, 1); }
void DCOUNTFunction(Value* s, int a, CContainer* c) { EvalDbFunc(s, a, c, 2); }
void DCOUNTAFunction(Value* s, int a, CContainer* c) { EvalDbFunc(s, a, c, 3); }
void DMINFunction(Value* s, int a, CContainer* c) { EvalDbFunc(s, a, c, 4); }
void DMAXFunction(Value* s, int a, CContainer* c) { EvalDbFunc(s, a, c, 5); }
void DGETFunction(Value* s, int a, CContainer* c) { EvalDbFunc(s, a, c, 6); }
void DSTDEVFunction(Value* s, int a, CContainer* c) { EvalDbFunc(s, a, c, 7); }
void DVARFunction(Value* s, int a, CContainer* c) { EvalDbFunc(s, a, c, 8); }
void DPRODUCTFunction(Value* s, int a, CContainer* c) { EvalDbFunc(s, a, c, 9); }
void PEARSONFunction(Value* s, int a, CContainer* c) { CORRELFunction(s, a, c); }
void STEYXFunction(Value* stack, int argCnt, CContainer* cells) {
	std::vector<double> ys, xs; CollectPairRanges(stack, argCnt, cells, 0, 1, ys, xs);
	size_t n = ys.size(); if (n < 3) { stack[0] = gDivNan; return; }
	double mx = 0, my = 0; for (size_t i = 0; i < n; i++) { mx += xs[i]; my += ys[i]; } mx /= n; my /= n;
	double sxx = 0, syy = 0, sxy = 0;
	for (size_t i = 0; i < n; i++) { double dx = xs[i] - mx, dy = ys[i] - my; sxx += dx * dx; syy += dy * dy; sxy += dx * dx * 0 + dx * dy; }
	if (sxx == 0.0) { stack[0] = gDivNan; return; }
	double sse = std::max(0.0, syy - (sxy * sxy) / sxx);
	stack[0] = sqrt(sse / (n - 2));
}
void GAMMADISTFunction(Value* stack, int argCnt, CContainer*) {
	double x, a, b; bool cum = true;
	if (argCnt != 4 || !GetDoubleArgument(stack, argCnt, 1, &x) || !GetDoubleArgument(stack, argCnt, 2, &a) || !GetDoubleArgument(stack, argCnt, 3, &b) || !GetBooleanArgument(stack, argCnt, 4, &cum) || x < 0 || a <= 0 || b <= 0) { stack[0] = gValueNan; return; }
	auto pdf = [&](double t) { return t <= 0 ? 0.0 : exp((a - 1.0) * log(t) - t / b - a * log(b) - lgamma(a)); };
	stack[0] = cum ? std::min(1.0, SimpInt(pdf, 1e-9, x, 600)) : pdf(x);
}
