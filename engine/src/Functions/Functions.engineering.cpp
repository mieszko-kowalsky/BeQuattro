/*
	Functions.engineering.cpp
	
	Copyright 2011, Gediminas Jarulaitis
	All rights reserved. Distributed under the terms of the MIT License.
*/

#include <stdio.h>
#include <stdlib.h>

#include "Container.h"
#include "CellIterator.h"
#include "FunctionUtils.h"
#include "Functions.h"
#include "Globals.h"

void DEC2HEXFunction(Value *stack, int argCnt, CContainer *cells)
{
	double number;
	double places;
	
	if (GetDoubleArgument(stack, argCnt, 1, &number) && 
		GetDoubleArgument(stack, argCnt, 2, &places))
	{
		char str[256];
		char format[256];
		
		int n =	static_cast<int>(number);
		int p = static_cast<int>(places);		

		sprintf(format, "%%.%iX", p);
		sprintf(str, format, n);
		
		stack[0] = str;
	}
	else
		stack[0] = gValueNan;
}


#include <complex>
#include <cstring>
#include <cstdlib>
#include <cstdio>

static bool ParseComplexStr(const char* s, double& re, double& im, char& suf) {
	suf = 'i'; re = 0.0; im = 0.0;
	if (!s || !s[0]) return false;
	std::string str(s); while (!str.empty() && str.back() == ' ') str.pop_back();
	if (str.empty()) return false;
	char last = str.back();
	if (last != 'i' && last != 'j') { char* ep = NULL; re = strtod(str.c_str(), &ep); return (ep != str.c_str() && *ep == '\0'); }
	suf = last; str.pop_back();
	if (str.empty() || str == "+") { im = 1.0; return true; }
	if (str == "-") { im = -1.0; return true; }
	size_t split = std::string::npos;
	for (size_t i = 1; i < str.size(); i++)
		if ((str[i] == '+' || str[i] == '-') && str[i - 1] != 'e' && str[i - 1] != 'E') split = i;
	if (split == std::string::npos) { char* ep = NULL; im = strtod(str.c_str(), &ep); return (ep != str.c_str() && *ep == '\0'); }
	std::string p1 = str.substr(0, split), p2 = str.substr(split);
	char* e1 = NULL; re = strtod(p1.c_str(), &e1); if (e1 == p1.c_str() || *e1 != '\0') return false;
	if (p2 == "+") im = 1.0; else if (p2 == "-") im = -1.0;
	else { char* e2 = NULL; im = strtod(p2.c_str(), &e2); if (e2 == p2.c_str() || *e2 != '\0') return false; }
	return true;
}
static bool GetComplexArg(Value* stack, int argCnt, int argNr, std::complex<double>& out, char& suf) {
	if (argCnt < argNr) return false;
	if (stack[argNr - 1].fType == eNumData && !stack[argNr - 1].IsNan()) { out = std::complex<double>(stack[argNr - 1].fDouble, 0.0); suf = 'i'; return true; }
	char buf[256]; double re = 0, im = 0;
	if (GetTextArgument(stack, argCnt, argNr, buf) && ParseComplexStr(buf, re, im, suf)) { out = std::complex<double>(re, im); return true; }
	return false;
}
static void ReturnComplex(Value* stack, std::complex<double> z, char suf) {
	double re = fabs(z.real()) < 1e-14 ? 0.0 : z.real(); double im = fabs(z.imag()) < 1e-14 ? 0.0 : z.imag();
	char buf[128];
	if (im == 0.0) snprintf(buf, sizeof(buf), "%.15g", re);
	else if (re == 0.0) { if (im == 1.0) snprintf(buf, sizeof(buf), "%c", suf); else if (im == -1.0) snprintf(buf, sizeof(buf), "-%c", suf); else snprintf(buf, sizeof(buf), "%.15g%c", im, suf); }
	else { if (im == 1.0) snprintf(buf, sizeof(buf), "%.15g+%c", re, suf); else if (im == -1.0) snprintf(buf, sizeof(buf), "%.15g-%c", re, suf); else snprintf(buf, sizeof(buf), "%.15g%+.15g%c", re, im, suf); }
	stack[0] = buf;
}
void COMPLEXFunction(Value* stack, int argCnt, CContainer*) {
	double re, im; char suf[16] = "i";
	if (argCnt < 2 || !GetDoubleArgument(stack, argCnt, 1, &re) || !GetDoubleArgument(stack, argCnt, 2, &im)) { stack[0] = gValueNan; return; }
	if (argCnt >= 3) GetTextArgument(stack, argCnt, 3, suf);
	if (suf[0] != 'i' && suf[0] != 'j') { stack[0] = gValueNan; return; }
	ReturnComplex(stack, std::complex<double>(re, im), suf[0]);
}
void IMABSFunction(Value* s, int a, CContainer*) { std::complex<double> z; char c; s[0] = GetComplexArg(s, a, 1, z, c) ? std::abs(z) : gValueNan; }
void IMREALFunction(Value* s, int a, CContainer*) { std::complex<double> z; char c; s[0] = GetComplexArg(s, a, 1, z, c) ? z.real() : gValueNan; }
void IMAGINARYFunction(Value* s, int a, CContainer*) { std::complex<double> z; char c; s[0] = GetComplexArg(s, a, 1, z, c) ? z.imag() : gValueNan; }
void IMARGUMENFunction(Value* s, int a, CContainer*) { std::complex<double> z; char c; s[0] = (GetComplexArg(s, a, 1, z, c) && std::abs(z) > 0.0) ? std::arg(z) : gValueNan; }
void IMCONJUGAFunction(Value* s, int a, CContainer*) { std::complex<double> z; char c; if (!GetComplexArg(s, a, 1, z, c)) { s[0] = gValueNan; return; } ReturnComplex(s, std::conj(z), c); }

void IMSUMFunction(Value* s, int a, CContainer* cells) {
	std::complex<double> sum(0.0, 0.0); char suf = 'i';
	for (int i = 0; i < a; i++) {
		if (s[i].fType == eRangeData) {
			range r = s[i].fRange; CContainer* src = GetRangeContainer(s, i + 1, cells);
			for (int row = r.top; row <= r.bottom; row++) for (int col = r.left; col <= r.right; col++) {
				Value v; src->GetValue(cell(col, row), v); if (v.fType == eNoData) continue;
				Value tmp[1] = { v }; std::complex<double> z; char c; if (!GetComplexArg(tmp, 1, 1, z, c)) { s[0] = gValueNan; return; }
				sum += z; suf = c;
			}
		} else { std::complex<double> z; char c; if (!GetComplexArg(s, a, i + 1, z, c)) { s[0] = gValueNan; return; } sum += z; suf = c; }
	}
	ReturnComplex(s, sum, suf);
}
void IMSUBFunction(Value* s, int a, CContainer*) { std::complex<double> z1, z2; char c1, c2; if (a != 2 || !GetComplexArg(s, a, 1, z1, c1) || !GetComplexArg(s, a, 2, z2, c2)) { s[0] = gValueNan; return; } ReturnComplex(s, z1 - z2, c1); }
void IMPRODUCTFunction(Value* s, int a, CContainer* cells) {
	std::complex<double> prod(1.0, 0.0); char suf = 'i';
	for (int i = 0; i < a; i++) {
		if (s[i].fType == eRangeData) {
			range r = s[i].fRange; CContainer* src = GetRangeContainer(s, i + 1, cells);
			for (int row = r.top; row <= r.bottom; row++) for (int col = r.left; col <= r.right; col++) {
				Value v; src->GetValue(cell(col, row), v); if (v.fType == eNoData) continue;
				Value tmp[1] = { v }; std::complex<double> z; char c; if (!GetComplexArg(tmp, 1, 1, z, c)) { s[0] = gValueNan; return; }
				prod *= z; suf = c;
			}
		} else { std::complex<double> z; char c; if (!GetComplexArg(s, a, i + 1, z, c)) { s[0] = gValueNan; return; } prod *= z; suf = c; }
	}
	ReturnComplex(s, prod, suf);
}
void IMDIVFunction(Value* s, int a, CContainer*) { std::complex<double> z1, z2; char c1, c2; if (a != 2 || !GetComplexArg(s, a, 1, z1, c1) || !GetComplexArg(s, a, 2, z2, c2) || std::abs(z2) == 0.0) { s[0] = gDivNan; return; } ReturnComplex(s, z1 / z2, c1); }
void IMPOWERFunction(Value* s, int a, CContainer*) { std::complex<double> z; double p; char c; if (a != 2 || !GetComplexArg(s, a, 1, z, c) || !GetDoubleArgument(s, a, 2, &p)) { s[0] = gValueNan; return; } ReturnComplex(s, std::pow(z, p), c); }
void IMSQRTFunction(Value* s, int a, CContainer*) { std::complex<double> z; char c; if (a != 1 || !GetComplexArg(s, a, 1, z, c)) { s[0] = gValueNan; return; } ReturnComplex(s, std::sqrt(z), c); }
void IMEXPFunction(Value* s, int a, CContainer*) { std::complex<double> z; char c; if (a != 1 || !GetComplexArg(s, a, 1, z, c)) { s[0] = gValueNan; return; } ReturnComplex(s, std::exp(z), c); }
