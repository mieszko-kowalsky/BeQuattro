#include <algorithm>
#include <cmath>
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
	Functions.finance.c
	
	Copyright 1997, Hekkelman Programmatuur
	
	Part of Sum-It for the BeBox version 1.1.

*/

#include "Container.h"
#include "CellIterator.h"
#include "FunctionUtils.h"
#include "Functions.h"
#include "Globals.h"

double NetPresentValue(CContainer *cells, range r, double rate);


void ANNUITYFunction(Value *stack, int argCnt, CContainer *cells)
{
	double rate, periods;

	if (CheckForNanParameters(stack, argCnt))
		return;
	
	if (GetDoubleArgument(stack, argCnt, 1, &rate) &&
	   	GetDoubleArgument(stack, argCnt, 2, &periods))
		stack[0] = (1 - pow(1 + rate, -periods)) / rate;
	else
		stack[0] = gRefNan;
}

void COMPOUNDFunction(Value *stack, int argCnt, CContainer *cells)
{
	double rate, periods;

	if (CheckForNanParameters(stack, argCnt))
		return;
	
	if (GetDoubleArgument(stack, argCnt, 1, &rate) &&
	    GetDoubleArgument(stack, argCnt, 2, &periods)) 
		stack[0] = pow(1 + rate, periods);
	else
		stack[0] = gRefNan;
}

void DBFunction(Value *stack, int argCnt, CContainer *cells)
{
	double inv, term, mult, period;

	if (CheckForNanParameters(stack, argCnt))
		return;
	
	if (GetDoubleArgument(stack, argCnt, 1, &inv) &&
	   	GetDoubleArgument(stack, argCnt, 2, &term) &&
	   	GetDoubleArgument(stack, argCnt, 3, &mult) &&
	   	GetDoubleArgument(stack, argCnt, 4, &period)) 
		stack[0] = inv * mult / term * pow(1 - mult / term, period - 1);
	else
		stack[0] = gRefNan;
}

void FVFunction(Value *stack, int argCnt, CContainer *cells)
{
	double pmt, rate, payments;

	if (CheckForNanParameters(stack, argCnt))
		return;
	
	if (GetDoubleArgument(stack, argCnt, 1, &pmt) &&
	    GetDoubleArgument(stack, argCnt, 2, &rate) &&
	    GetDoubleArgument(stack, argCnt, 3, &payments)) 
		stack[0] = (pmt * (pow(1 + rate, payments) - 1)) / rate;
	else
		stack[0] = gRefNan;
}

void PMTFunction(Value *stack, int argCnt, CContainer *cells)
{
	double principal, rate, term;

	if (CheckForNanParameters(stack, argCnt))
		return;
	
	if (GetDoubleArgument(stack, argCnt, 1, &principal) &&
	    GetDoubleArgument(stack, argCnt, 2, &rate) &&
	    GetDoubleArgument(stack, argCnt, 3, &term)) 
		stack[0] = (principal * rate) / (1 - pow(1 + rate, -term));
	else
		stack[0] = gRefNan;
}

void PVFunction(Value *stack, int argCnt, CContainer *cells)
{
	double pmt, rate, payments;

	if (CheckForNanParameters(stack, argCnt))
		return;
	
	if (GetDoubleArgument(stack, argCnt, 1, &pmt) &&
	    GetDoubleArgument(stack, argCnt, 2, &rate) &&
	    GetDoubleArgument(stack, argCnt, 3, &payments))
	{
		if (rate != 0)
			stack[0] = (pmt * (1 - pow(1 + rate, -payments))) / rate;
		else
			stack[0] = gFinanceNan;
	}
	else
		stack[0] = gRefNan;
}

// RATE(nper, pmt, pv, [fv], [type]): il periodico "rate" della stessa
// equazione di flusso di cassa che PMT/PV/FV (sopra) risolvono ognuna
// per un'altra incognita -- qui pero' non esiste una formula chiusa
// (rate compare sia moltiplicato che come base di una potenza), serve
// un solutore iterativo come IRRFunction sotto. Il metodo delle
// secanti (nessuna derivata esplicita da calcolare a mano) parte da
// due ipotesi vicine (10%/11%, la stessa zona di partenza comune ai
// solutori RATE di uso pratico) e converge verso lo zero della
// funzione di flusso di cassa; fv/type (valore futuro, rendita
// anticipata vs posticipata) sono opzionali con lo stesso 0 di
// default di Excel quando assenti -- GetDoubleArgument restituisce
// false su un argomento oltre argCnt, lasciando fv/type al loro
// valore iniziale invece di un errore, esattamente il comportamento
// "opzionale" voluto.
static double RateCashFlow(double rate, double nper, double pmt, double pv,
	double fv, double type)
{
	if (rate == 0)
		return pv + pmt * nper + fv;

	double factor = pow(1 + rate, nper);
	return pv * factor + pmt * (1 + rate * type) * (factor - 1) / rate + fv;
}

void RATEFunction(Value *stack, int argCnt, CContainer *cells)
{
	double nper, pmt, pv, fv = 0.0, type = 0.0;

	if (CheckForNanParameters(stack, argCnt))
		return;

	if (!GetDoubleArgument(stack, argCnt, 1, &nper) ||
	    !GetDoubleArgument(stack, argCnt, 2, &pmt) ||
	    !GetDoubleArgument(stack, argCnt, 3, &pv))
	{
		stack[0] = gRefNan;
		return;
	}
	GetDoubleArgument(stack, argCnt, 4, &fv);
	GetDoubleArgument(stack, argCnt, 5, &type);

	try
	{
		double r0 = 0.1, r1 = 0.11;
		double f0 = RateCashFlow(r0, nper, pmt, pv, fv, type);
		double f1 = RateCashFlow(r1, nper, pmt, pv, fv, type);
		int i = 0;

		while (fabs(f1) > 0.0000001)
		{
			if (++i >= 100 || f1 == f0)
				throw gFinanceNan;

			double r2 = r1 - f1 * (r1 - r0) / (f1 - f0);
			r0 = r1;
			f0 = f1;
			r1 = r2;
			f1 = RateCashFlow(r1, nper, pmt, pv, fv, type);
		}
		stack[0] = r1;
	}
	catch (double d)
	{
		stack[0] = d;
	}
}

void SLFunction(Value *stack, int argCnt, CContainer *cells)
{
	double inv, residual, periods;

	if (CheckForNanParameters(stack, argCnt))
		return;
	
	if (GetDoubleArgument(stack, argCnt, 1, &inv) &&
	    GetDoubleArgument(stack, argCnt, 2, &residual) &&
	    GetDoubleArgument(stack, argCnt, 3, &periods))
	{
		if (periods != 0)
			stack[0] = (inv - residual) / periods;
		else
			stack[0] = gFinanceNan;
	}
	else
		stack[0] = gRefNan;
}

void SOYDFunction(Value *stack, int argCnt, CContainer *cells)
{
	double inv, residual, term, period;

	if (CheckForNanParameters(stack, argCnt))
		return;
	
	if (GetDoubleArgument(stack, argCnt, 1, &inv) &&
	    GetDoubleArgument(stack, argCnt, 2, &residual) &&
	    GetDoubleArgument(stack, argCnt, 2, &term) &&
	    GetDoubleArgument(stack, argCnt, 3, &period))
		stack[0] = (2 * (1 + term - period) * (inv - residual)) / (term * (term + 1));
	else
		stack[0] = gRefNan;
}

double NetPresentValue(CContainer *cells, range r, double rate)
{
	double result = 0.0;
	cell c;
	Value val;
	int i = 1;
	
	if (!r.IsValid())
		return gRefNan;
	
	CCellIterator iter(cells, &r);
	while (iter.NextExisting(c))
	{
		cells->GetValue(c, val);
		if (val.fType == eNumData) 
			result += (double)val / pow(1 + rate, i++);
	}
	
	return result;
} /* NetPresentValue */

void NPVFunction(Value *stack, int argCnt, CContainer *cells)
{
	double rate;
	range flows;

	if (CheckForNanParameters(stack, argCnt))
		return;
	
	if (GetDoubleArgument(stack, argCnt, 1, &rate) &&
	    GetRangeArgument(stack, argCnt, 2, &flows))
		stack[0] = NetPresentValue(GetRangeContainer(stack, 2, cells), flows, rate);
	else
		stack[0] = gRefNan;
}

void IRRFunction(Value *stack, int argCnt, CContainer *cells)
{
	double estimate;
	range flows;

	if (CheckForNanParameters(stack, argCnt))
		return;
	
	if (GetDoubleArgument(stack, argCnt, 1, &estimate) &&
		GetRangeArgument(stack, argCnt, 2, &flows) &&
	    flows.IsValid())
	{
		try
		{
			CContainer *flowCells = GetRangeContainer(stack, 2, cells);
			double res, mint, maxt, minr, maxr;
			int i = 0;

			minr = maxr = 0;
			mint = maxt = 0;

			i = 0;
			while (minr >= 0)
			{
				mint += 1;
				minr = NetPresentValue(flowCells, flows, mint);
				if (++i >= 100) throw gFinanceNan;
			}

			i = 0;
			while (maxr <= 0)
			{
				maxt -= 1;
				maxr = NetPresentValue(flowCells, flows, maxt);
				if (++i >= 100) throw gFinanceNan;
			}

			i = 0;
			while (true)
			{
				if (i++ >= 40) throw gFinanceNan;
				res = NetPresentValue(flowCells, flows, estimate);
				if (fabs(res) <= 0.00000001)
				{
					stack[0] = estimate;
					break;
				}
				if (res > 0)
				{
					maxt = estimate;
					maxr = res;
				}
				else if (res < 0)
				{
					mint = estimate;
					minr = res;
				}
				if (minr / -10 > maxr)
					estimate = (maxt * 10 + mint) / 11;
				else if (minr / -2 > maxr)
					estimate = (maxt * 2 + mint) / 3;
				else if (minr * -10 < maxr)
					estimate = (maxt + mint * 10) / 11;
				else if (minr * -2 < maxr)
					estimate = (maxt + mint * 2) / 3;
				else
					estimate = (maxt + mint) / 2;
			}
		}
		catch (double d)
		{
			stack[0] = d;
		}
	}
	else
		stack[0] = gRefNan;
}


void NPERFunction(Value* stack, int argCnt, CContainer*) {
	double rate = 0, pmt = 0, pv = 0, fv = 0, type = 0;
	if (argCnt < 3 || !GetDoubleArgument(stack, argCnt, 0, &rate) || !GetDoubleArgument(stack, argCnt, 1, &pmt) || !GetDoubleArgument(stack, argCnt, 2, &pv)) { stack[0] = gValueNan; return; }
	if (argCnt >= 4) GetDoubleArgument(stack, argCnt, 3, &fv);
	if (argCnt >= 5) GetDoubleArgument(stack, argCnt, 4, &type);
	if (rate == 0.0) { stack[0] = (pmt == 0.0) ? gDivNan : (-(pv + fv) / pmt); return; }
	double num = pmt * (1.0 + rate * type) - fv * rate;
	double den = pv * rate + pmt * (1.0 + rate * type);
	if (den == 0.0 || num / den <= 0.0) { stack[0] = gValueNan; return; }
	stack[0] = log(num / den) / log(1.0 + rate);
}
static double CalcPmtVal(double rate, double nper, double pv, double fv, double type) {
	if (rate == 0.0) return -(pv + fv) / nper;
	double pvif = pow(1.0 + rate, nper);
	return (-pv * pvif - fv) / ((1.0 + rate * type) * (pvif - 1.0) / rate);
}
void IPMTFunction(Value* stack, int argCnt, CContainer*) {
	double rate = 0, per = 0, nper = 0, pv = 0, fv = 0, type = 0;
	if (argCnt < 4 || !GetDoubleArgument(stack, argCnt, 0, &rate) || !GetDoubleArgument(stack, argCnt, 1, &per) || !GetDoubleArgument(stack, argCnt, 2, &nper) || !GetDoubleArgument(stack, argCnt, 3, &pv)) { stack[0] = gValueNan; return; }
	if (argCnt >= 5) GetDoubleArgument(stack, argCnt, 4, &fv);
	if (argCnt >= 6) GetDoubleArgument(stack, argCnt, 5, &type);
	if (per < 1 || per > nper || nper <= 0) { stack[0] = gValueNan; return; }
	double pmt = CalcPmtVal(rate, nper, pv, fv, type);
	if (type != 0.0 && per == 1.0) { stack[0] = 0.0; return; }
	double n = (type != 0.0) ? (per - 2.0) : (per - 1.0);
	double bal = (rate == 0.0) ? (pv + pmt * n) : (pv * pow(1.0 + rate, n) + pmt * (pow(1.0 + rate, n) - 1.0) / rate);
	if (type != 0.0) bal += pmt;
	stack[0] = -bal * rate;
}
void PPMTFunction(Value* stack, int argCnt, CContainer* cells) {
	double rate = 0, per = 0, nper = 0, pv = 0, fv = 0, type = 0;
	if (argCnt < 4 || !GetDoubleArgument(stack, argCnt, 0, &rate) || !GetDoubleArgument(stack, argCnt, 1, &per) || !GetDoubleArgument(stack, argCnt, 2, &nper) || !GetDoubleArgument(stack, argCnt, 3, &pv)) { stack[0] = gValueNan; return; }
	if (argCnt >= 5) GetDoubleArgument(stack, argCnt, 4, &fv);
	if (argCnt >= 6) GetDoubleArgument(stack, argCnt, 5, &type);
	double pmt = CalcPmtVal(rate, nper, pv, fv, type);
	IPMTFunction(stack, argCnt, cells);
	if (stack[0].IsNan()) return;
	stack[0] = pmt - stack[0].fDouble;
}
void EFFECTFunction(Value* stack, int argCnt, CContainer*) {
	double nom = 0, npery = 0;
	if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 0, &nom) || !GetDoubleArgument(stack, argCnt, 1, &npery) || nom <= 0 || npery < 1) { stack[0] = gValueNan; return; }
	double n = floor(npery); stack[0] = pow(1.0 + nom / n, n) - 1.0;
}
void NOMINALFunction(Value* stack, int argCnt, CContainer*) {
	double eff = 0, npery = 0;
	if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 0, &eff) || !GetDoubleArgument(stack, argCnt, 1, &npery) || eff <= 0 || npery < 1) { stack[0] = gValueNan; return; }
	double n = floor(npery); stack[0] = n * (pow(1.0 + eff, 1.0 / n) - 1.0);
}
void MIRRFunction(Value* stack, int argCnt, CContainer* cells) {
	double fr = 0, rr = 0;
	if (argCnt != 3 || stack[0].fType != eRangeData || !GetDoubleArgument(stack, argCnt, 1, &fr) || !GetDoubleArgument(stack, argCnt, 2, &rr)) { stack[0] = gValueNan; return; }
	range r = stack[0].fRange; CContainer* src = GetRangeContainer(stack, 0, cells);
	std::vector<double> vals;
	for (int row = r.top; row <= r.bottom; row++)
		for (int col = r.left; col <= r.right; col++) {
			Value v; src->GetValue(cell(col, row), v);
			if (v.fType == eNumData && !v.IsNan()) vals.push_back(v.fDouble);
		}
	int n = (int)vals.size(); if (n < 2) { stack[0] = gDivNan; return; }
	double npvPos = 0, npvNeg = 0;
	for (int i = 0; i < n; i++) {
		if (vals[i] >= 0) npvPos += vals[i] / pow(1.0 + rr, i);
		else npvNeg += vals[i] / pow(1.0 + fr, i);
	}
	if (npvNeg == 0.0 || npvPos == 0.0) { stack[0] = gDivNan; return; }
	stack[0] = pow((-npvPos * pow(1.0 + rr, n)) / (npvNeg * (1.0 + fr)), 1.0 / (n - 1)) - 1.0;
}
void XNPVFunction(Value* stack, int argCnt, CContainer* cells) {
	double rate = 0;
	if (argCnt != 3 || !GetDoubleArgument(stack, argCnt, 0, &rate) || stack[1].fType != eRangeData || stack[2].fType != eRangeData) { stack[0] = gValueNan; return; }
	range rv = stack[1].fRange, rd = stack[2].fRange;
	CContainer* sv = GetRangeContainer(stack, 1, cells); CContainer* sd = GetRangeContainer(stack, 2, cells);
	std::vector<double> vs, ds;
	for (int row = rv.top; row <= rv.bottom; row++)
		for (int col = rv.left; col <= rv.right; col++) { Value v; sv->GetValue(cell(col, row), v); vs.push_back(v.fType == eNumData ? v.fDouble : NAN); }
	for (int row = rd.top; row <= rd.bottom; row++)
		for (int col = rd.left; col <= rd.right; col++) {
			time_t t = 0; Value d; sd->GetValue(cell(col, row), d);
			if (d.fType == eTimeData) ds.push_back((double)d.fTime / 86400.0);
			else if (d.fType == eNumData) ds.push_back(d.fDouble);
			else { Value tmp[1] = { d }; ds.push_back(GetTimeArgument(tmp, 1, 0, &t) ? (double)t / 86400.0 : NAN); }
		}
	if (vs.size() != ds.size() || vs.empty() || isnan(ds[0])) { stack[0] = gValueNan; return; }
	double npv = 0;
	for (size_t i = 0; i < vs.size(); i++) {
		if (isnan(vs[i]) || isnan(ds[i])) { stack[0] = gValueNan; return; }
		npv += vs[i] / pow(1.0 + rate, (ds[i] - ds[0]) / 365.0);
	}
	stack[0] = npv;
}

void CUMIPMTFunction(Value* stack, int argCnt, CContainer* cells) {
	double rate, nper, pv, sp, ep, type;
	if (argCnt != 6 || !GetDoubleArgument(stack, argCnt, 1, &rate) || !GetDoubleArgument(stack, argCnt, 2, &nper) || !GetDoubleArgument(stack, argCnt, 3, &pv)
		|| !GetDoubleArgument(stack, argCnt, 4, &sp) || !GetDoubleArgument(stack, argCnt, 5, &ep) || !GetDoubleArgument(stack, argCnt, 6, &type)
		|| rate <= 0 || nper <= 0 || pv <= 0 || sp < 1 || ep < sp || ep > nper) { stack[0] = gValueNan; return; }
	double sum = 0.0;
	for (int p = (int)ceil(sp); p <= (int)floor(ep); p++) {
		Value tmp[6] = { rate, (double)p, nper, pv, 0.0, type };
		IPMTFunction(tmp, 6, cells); if (tmp[0].IsNan()) { stack[0] = gValueNan; return; }
		sum += tmp[0].fDouble;
	}
	stack[0] = sum;
}
void CUMPRINCFunction(Value* stack, int argCnt, CContainer* cells) {
	double rate, nper, pv, sp, ep, type;
	if (argCnt != 6 || !GetDoubleArgument(stack, argCnt, 1, &rate) || !GetDoubleArgument(stack, argCnt, 2, &nper) || !GetDoubleArgument(stack, argCnt, 3, &pv)
		|| !GetDoubleArgument(stack, argCnt, 4, &sp) || !GetDoubleArgument(stack, argCnt, 5, &ep) || !GetDoubleArgument(stack, argCnt, 6, &type)
		|| rate <= 0 || nper <= 0 || pv <= 0 || sp < 1 || ep < sp || ep > nper) { stack[0] = gValueNan; return; }
	double sum = 0.0;
	for (int p = (int)ceil(sp); p <= (int)floor(ep); p++) {
		Value tmp[6] = { rate, (double)p, nper, pv, 0.0, type };
		PPMTFunction(tmp, 6, cells); if (tmp[0].IsNan()) { stack[0] = gValueNan; return; }
		sum += tmp[0].fDouble;
	}
	stack[0] = sum;
}

void SLNFunction(Value* stack, int argCnt, CContainer*) {
	double cost, salv, life;
	if (argCnt != 3 || !GetDoubleArgument(stack, argCnt, 1, &cost) || !GetDoubleArgument(stack, argCnt, 2, &salv) || !GetDoubleArgument(stack, argCnt, 3, &life) || life == 0.0) { stack[0] = gDivNan; return; }
	stack[0] = (cost - salv) / life;
}
void SYDFunction(Value* stack, int argCnt, CContainer*) {
	double cost, salv, life, per;
	if (argCnt != 4 || !GetDoubleArgument(stack, argCnt, 1, &cost) || !GetDoubleArgument(stack, argCnt, 2, &salv) || !GetDoubleArgument(stack, argCnt, 3, &life) || !GetDoubleArgument(stack, argCnt, 4, &per) || life <= 0.0 || per < 1.0 || per > life) { stack[0] = gValueNan; return; }
	stack[0] = ((cost - salv) * (life - per + 1.0) * 2.0) / (life * (life + 1.0));
}
static double CalcDdb(double cost, double salv, double life, double per, double factor) {
	double val = cost, dep = 0.0;
	for (int p = 1; p <= (int)ceil(per); p++) {
		dep = std::min(val - salv, val * (factor / life));
		if (dep < 0.0) dep = 0.0;
		val -= dep;
	}
	return dep;
}
void DDBFunction(Value* stack, int argCnt, CContainer*) {
	double cost, salv, life, per, factor = 2.0;
	if (argCnt < 4 || !GetDoubleArgument(stack, argCnt, 1, &cost) || !GetDoubleArgument(stack, argCnt, 2, &salv) || !GetDoubleArgument(stack, argCnt, 3, &life) || !GetDoubleArgument(stack, argCnt, 4, &per)) { stack[0] = gValueNan; return; }
	if (argCnt >= 5) GetDoubleArgument(stack, argCnt, 5, &factor);
	if (cost < 0 || salv < 0 || life <= 0 || per < 1 || per > life || factor <= 0) { stack[0] = gValueNan; return; }
	stack[0] = CalcDdb(cost, salv, life, per, factor);
}
void VDBFunction(Value* stack, int argCnt, CContainer*) {
	double cost, salv, life, sp, ep, factor = 2.0;
	if (argCnt < 5 || !GetDoubleArgument(stack, argCnt, 1, &cost) || !GetDoubleArgument(stack, argCnt, 2, &salv) || !GetDoubleArgument(stack, argCnt, 3, &life) || !GetDoubleArgument(stack, argCnt, 4, &sp) || !GetDoubleArgument(stack, argCnt, 5, &ep)) { stack[0] = gValueNan; return; }
	if (argCnt >= 6) GetDoubleArgument(stack, argCnt, 6, &factor);
	if (life <= 0 || sp < 0 || ep > life || sp > ep) { stack[0] = gValueNan; return; }
	double tot = 0.0; for (int p = (int)floor(sp) + 1; p <= (int)ceil(ep); p++) tot += CalcDdb(cost, salv, life, p, factor);
	stack[0] = tot;
}
void FVSCHEDFunction(Value* stack, int argCnt, CContainer* cells) {
	double prin; if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 1, &prin)) { stack[0] = gValueNan; return; }
	if (stack[1].fType == eNumData && !stack[1].IsNan()) { stack[0] = prin * (1.0 + stack[1].fDouble); return; }
	if (stack[1].fType != eRangeData) { stack[0] = gValueNan; return; }
	range r = stack[1].fRange; CContainer* src = GetRangeContainer(stack, 1, cells);
	for (int row = r.top; row <= r.bottom; row++) for (int col = r.left; col <= r.right; col++) {
		Value v; src->GetValue(cell(col, row), v); if (v.fType == eNumData && !v.IsNan()) prin *= (1.0 + v.fDouble);
	}
	stack[0] = prin;
}
void PDURATIONFunction(Value* stack, int argCnt, CContainer*) {
	double rate, pv, fv;
	if (argCnt != 3 || !GetDoubleArgument(stack, argCnt, 1, &rate) || !GetDoubleArgument(stack, argCnt, 2, &pv) || !GetDoubleArgument(stack, argCnt, 3, &fv) || rate <= 0 || pv <= 0 || fv <= 0) { stack[0] = gValueNan; return; }
	stack[0] = (log(fv) - log(pv)) / log(1.0 + rate);
}
void RRIFunction(Value* stack, int argCnt, CContainer*) {
	double nper, pv, fv;
	if (argCnt != 3 || !GetDoubleArgument(stack, argCnt, 1, &nper) || !GetDoubleArgument(stack, argCnt, 2, &pv) || !GetDoubleArgument(stack, argCnt, 3, &fv) || nper <= 0 || pv <= 0 || fv < 0) { stack[0] = gValueNan; return; }
	stack[0] = pow(fv / pv, 1.0 / nper) - 1.0;
}
void DOLLARDEFunction(Value* stack, int argCnt, CContainer*) {
	double fd, frac; if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 1, &fd) || !GetDoubleArgument(stack, argCnt, 2, &frac) || frac < 1.0) { stack[0] = gValueNan; return; }
	double f = floor(frac), dig = pow(10.0, ceil(log10(f))); double ip = trunc(fd), fp = fd - ip;
	stack[0] = ip + (fp * dig) / f;
}
void DOLLARFRFunction(Value* stack, int argCnt, CContainer*) {
	double dd, frac; if (argCnt != 2 || !GetDoubleArgument(stack, argCnt, 1, &dd) || !GetDoubleArgument(stack, argCnt, 2, &frac) || frac < 1.0) { stack[0] = gValueNan; return; }
	double f = floor(frac), dig = pow(10.0, ceil(log10(f))); double ip = trunc(dd), fp = dd - ip;
	stack[0] = ip + (fp * f) / dig;
}
void DISCFunction(Value* stack, int argCnt, CContainer*) {
	time_t ts, tm; double pr, red, basis = 0;
	if (argCnt < 4 || !GetTimeArgument(stack, argCnt, 1, &ts) || !GetTimeArgument(stack, argCnt, 2, &tm) || !GetDoubleArgument(stack, argCnt, 3, &pr) || !GetDoubleArgument(stack, argCnt, 4, &red) || pr <= 0 || red <= 0 || tm <= ts) { stack[0] = gValueNan; return; }
	if (argCnt >= 5) GetDoubleArgument(stack, argCnt, 5, &basis);
	double yr = ((int)floor(basis) == 3) ? 365.0 : 360.0; double d = (double)(tm - ts) / 86400.0;
	stack[0] = ((red - pr) / red) * (yr / d);
}
void INTRATEFunction(Value* stack, int argCnt, CContainer*) {
	time_t ts, tm; double inv, red, basis = 0;
	if (argCnt < 4 || !GetTimeArgument(stack, argCnt, 1, &ts) || !GetTimeArgument(stack, argCnt, 2, &tm) || !GetDoubleArgument(stack, argCnt, 3, &inv) || !GetDoubleArgument(stack, argCnt, 4, &red) || inv <= 0 || red <= 0 || tm <= ts) { stack[0] = gValueNan; return; }
	if (argCnt >= 5) GetDoubleArgument(stack, argCnt, 5, &basis);
	double yr = ((int)floor(basis) == 3) ? 365.0 : 360.0; double d = (double)(tm - ts) / 86400.0;
	stack[0] = ((red - inv) / inv) * (yr / d);
}
