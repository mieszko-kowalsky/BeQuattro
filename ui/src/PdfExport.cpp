#include "PdfExport.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>

static void AppendF(std::string& s, const char* fmt, ...) {
	char b[512]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof(b), fmt, ap); va_end(ap); s.append(b);
}
static std::string EncodePdfText(const char* utf8) {
	static const struct { const char* u8; uint8 code; } kMap[] = {
		{"\xC4\x84",0x81},{"\xC4\x85",0x82},{"\xC4\x86",0x83},{"\xC4\x87",0x84},
		{"\xC4\x98",0x85},{"\xC4\x99",0x86},{"\xC5\x81",0x87},{"\xC5\x82",0x88},
		{"\xC5\x83",0x89},{"\xC5\x84",0x8A},{"\xC3\x93",0xD3},{"\xC3\xB3",0xF3},
		{"\xC5\x9A",0x8B},{"\xC5\x9B",0x8C},{"\xC5\xB9",0x8D},{"\xC5\xBA",0x8E},
		{"\xC5\xBB",0x8F},{"\xC5\xBC",0x90}
	};
	std::string out;
	for (size_t i = 0; utf8 && utf8[i]; ) {
		uint8 c = (uint8)utf8[i];
		if (c == '(' || c == ')' || c == '\\') { out.push_back('\\'); out.push_back((char)c); i++; continue; }
		if (c < 0x80) { out.push_back((char)c); i++; continue; }
		bool ok = false;
		for (size_t m = 0; m < 18; m++) {
			if (utf8[i + 1] && utf8[i] == kMap[m].u8[0] && utf8[i + 1] == kMap[m].u8[1]) {
				char oct[8]; snprintf(oct, sizeof(oct), "\\%03o", kMap[m].code); out.append(oct); i += 2; ok = true; break;
			}
		}
		if (!ok) { out.push_back('?'); i += (c >= 0xE0 ? 3 : 2); }
	}
	return out;
}
static BString ExpandPdfCodes(const BString& tpl, int page, int total, const BString& docTitle, const BString& shName) {
	BString out(tpl); char pBuf[16], nBuf[16], dBuf[32];
	snprintf(pBuf, sizeof(pBuf), "%d", page); snprintf(nBuf, sizeof(nBuf), "%d", total);
	time_t now = time(NULL); struct tm tmB; localtime_r(&now, &tmB); strftime(dBuf, sizeof(dBuf), "%Y-%m-%d", &tmB);
	out.ReplaceAll("&P", pBuf); out.ReplaceAll("&N", nBuf); out.ReplaceAll("&D", dBuf);
	out.ReplaceAll("&F", docTitle.String()); out.ReplaceAll("&A", shName.String());
	return out;
}

bool ExportSheetToVectorPdf(const char* filePath, const PdfSheetData& sheet) {
	if (!filePath || sheet.rows.empty() || sheet.colWidths.empty()) return false;
	FILE* f = fopen(filePath, "wb"); if (!f) return false;
	float pageW = sheet.landscape ? 842.0f : 595.0f, pageH = sheet.landscape ? 595.0f : 842.0f, margin = 28.0f;
	float hdrBand = sheet.headerText.Length() > 0 ? 16.0f : 0.0f, ftrBand = sheet.footerText.Length() > 0 ? 16.0f : 0.0f;
	float usableW = pageW - 2.0f * margin, usableH = pageH - 2.0f * margin - hdrBand - ftrBand, totalW = 0.0f;
	for (size_t c = 0; c < sheet.colWidths.size(); c++) totalW += sheet.colWidths[c];
	float scale = std::max(0.35f, (totalW > usableW) ? (usableW / totalW) : 1.0f);

	int t0 = sheet.titleRowStart, t1 = sheet.titleRowEnd;
	bool hasTitles = (t0 >= 0 && t1 >= t0 && t1 < (int)sheet.rowHeights.size());
	float titleH = 0.0f;
	if (hasTitles) for (int r = t0; r <= t1; r++) titleH += sheet.rowHeights[r] * scale;
	if (titleH >= usableH * 0.6f) { hasTitles = false; titleH = 0.0f; }

	std::vector<std::pair<int, int> > colPages, rowPages;
	for (int c = 0; c < (int)sheet.colWidths.size(); ) {
		float acc = 0.0f; int endC = c;
		while (endC < (int)sheet.colWidths.size() && (endC == c || acc + sheet.colWidths[endC] * scale <= usableW)) { acc += sheet.colWidths[endC] * scale; endC++; }
		colPages.push_back(std::make_pair(c, endC - 1)); c = endC;
	}
	int startDataRow = (hasTitles && t0 == 0) ? (t1 + 1) : 0;
	for (int r = startDataRow; r < (int)sheet.rowHeights.size(); ) {
		float acc = hasTitles ? titleH : 0.0f; int endR = r;
		while (endR < (int)sheet.rowHeights.size() && (endR == r || acc + sheet.rowHeights[endR] * scale <= usableH)) { acc += sheet.rowHeights[endR] * scale; endR++; }
		rowPages.push_back(std::make_pair(r, endR - 1)); r = endR;
	}
	if (rowPages.empty() && hasTitles) rowPages.push_back(std::make_pair(0, -1));

	int totalPages = (int)(rowPages.size() * colPages.size()), pageIdx = 0;
	std::vector<std::string> pageStreams; float fontSize = std::max(5.5f, 8.5f * scale);
	for (size_t rp = 0; rp < rowPages.size(); rp++) {
		for (size_t cp = 0; cp < colPages.size(); cp++) {
			pageIdx++; std::string st; int r0 = rowPages[rp].first, r1 = rowPages[rp].second, c0 = colPages[cp].first, c1 = colPages[cp].second;
			float yTop = pageH - margin - hdrBand;
			auto drawRow = [&](int r) {
				float rh = sheet.rowHeights[r] * scale, xLeft = margin;
				for (int c = c0; c <= c1; c++) {
					float cw = sheet.colWidths[c] * scale; const PdfCell& cell = sheet.rows[r][c];
					if (cell.skip) { xLeft += cw; continue; }
					float spanW = cw, spanH = rh;
					for (int sc = 1; sc < cell.colSpan && c + sc <= c1; sc++) spanW += sheet.colWidths[c + sc] * scale;
					for (int sr = 1; sr < cell.rowSpan && r + sr < (int)sheet.rowHeights.size(); sr++) spanH += sheet.rowHeights[r + sr] * scale;
					float yBot = yTop - spanH;
					if (cell.bg.red != 255 || cell.bg.green != 255 || cell.bg.blue != 255)
						AppendF(st, "%.3f %.3f %.3f rg %.2f %.2f %.2f %.2f re f\n", cell.bg.red/255.f, cell.bg.green/255.f, cell.bg.blue/255.f, xLeft, yBot, spanW, spanH);
					if (sheet.showGrid) AppendF(st, "0.82 0.84 0.87 RG 0.4 w %.2f %.2f %.2f %.2f re S\n", xLeft, yBot, spanW, spanH);
					if (cell.tBrd || cell.bBrd || cell.lBrd || cell.rBrd) {
						AppendF(st, "%.3f %.3f %.3f RG\n", cell.brdCol.red/255.f, cell.brdCol.green/255.f, cell.brdCol.blue/255.f);
						if (cell.tBrd) AppendF(st, "%.1f w %.2f %.2f m %.2f %.2f l S\n", 0.6f*cell.tBrd, xLeft, yTop, xLeft+spanW, yTop);
						if (cell.bBrd) AppendF(st, "%.1f w %.2f %.2f m %.2f %.2f l S\n", 0.6f*cell.bBrd, xLeft, yBot, xLeft+spanW, yBot);
						if (cell.lBrd) AppendF(st, "%.1f w %.2f %.2f m %.2f %.2f l S\n", 0.6f*cell.lBrd, xLeft, yTop, xLeft, yBot);
						if (cell.rBrd) AppendF(st, "%.1f w %.2f %.2f m %.2f %.2f l S\n", 0.6f*cell.rBrd, xLeft+spanW, yTop, xLeft+spanW, yBot);
					}
					if (cell.text.Length() > 0) {
						std::string enc = EncodePdfText(cell.text.String()); float estW = cell.text.Length() * fontSize * 0.48f, tx = xLeft + 2.5f;
						if (cell.align == 2 && estW < spanW - 4.0f) tx = xLeft + (spanW - estW) * 0.5f;
						else if (cell.align == 3 && estW < spanW - 4.0f) tx = xLeft + spanW - estW - 2.5f;
						AppendF(st, "q %.2f %.2f %.2f %.2f re W n BT %s %.2f Tf %.3f %.3f %.3f rg %.2f %.2f Td (%s) Tj ET Q\n",
							xLeft+1.f, yBot+1.f, std::max(1.f, spanW-2.f), std::max(1.f, spanH-2.f), cell.bold ? "/F2" : "/F1", fontSize,
							cell.fg.red/255.f, cell.fg.green/255.f, cell.fg.blue/255.f, tx, yBot + (spanH - fontSize)*0.5f + 1.5f, enc.c_str());
					}
					xLeft += cw;
				}
				yTop -= rh;
			};
			if (hasTitles) for (int tr = t0; tr <= t1; tr++) drawRow(tr);
			for (int r = r0; r <= r1; r++) drawRow(r);
			if (sheet.headerText.Length() > 0) {
				std::string eh = EncodePdfText(ExpandPdfCodes(sheet.headerText, pageIdx, totalPages, sheet.title, sheet.sheetName).String());
				AppendF(st, "BT /F2 8.5 Tf 0.25 0.28 0.32 rg %.2f %.2f Td (%s) Tj ET\n", margin, pageH - margin - 10.0f, eh.c_str());
			}
			if (sheet.footerText.Length() > 0) {
				std::string ef = EncodePdfText(ExpandPdfCodes(sheet.footerText, pageIdx, totalPages, sheet.title, sheet.sheetName).String());
				AppendF(st, "BT /F1 8.0 Tf 0.35 0.38 0.42 rg %.2f %.2f Td (%s) Tj ET\n", margin, margin + 4.0f, ef.c_str());
			}
			pageStreams.push_back(st);
		}
	}
	std::vector<long> offs(1, 0); fwrite("%PDF-1.4\n", 1, 9, f);
	offs.push_back(ftell(f)); fwrite("1 0 obj\n<< /Type /Catalog /Pages 2 0 R >>\nendobj\n", 1, 49, f);
	offs.push_back(ftell(f)); std::string pKids = "2 0 obj\n<< /Type /Pages /Kids [ ";
	for (size_t i = 0; i < pageStreams.size(); i++) AppendF(pKids, "%zu 0 R ", 6 + i * 2);
	AppendF(pKids, "] /Count %zu >>\nendobj\n", pageStreams.size()); fwrite(pKids.data(), 1, pKids.size(), f);
	offs.push_back(ftell(f)); const char* encObj = "3 0 obj\n<< /Type /Encoding /BaseEncoding /WinAnsiEncoding /Differences [ 129 /Aogonek /aogonek /Cacute /cacute /Eogonek /eogonek /Lslash /lslash /Nacute /nacute /Sacute /sacute /Zacute /zacute /Zdotaccent /zdotaccent ] >>\nendobj\n"; fwrite(encObj, 1, strlen(encObj), f);
	offs.push_back(ftell(f)); const char* f1 = "4 0 obj\n<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding 3 0 R >>\nendobj\n"; fwrite(f1, 1, strlen(f1), f);
	offs.push_back(ftell(f)); const char* f2 = "5 0 obj\n<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica-Bold /Encoding 3 0 R >>\nendobj\n"; fwrite(f2, 1, strlen(f2), f);
	for (size_t i = 0; i < pageStreams.size(); i++) {
		offs.push_back(ftell(f)); std::string po; AppendF(po, "%zu 0 obj\n<< /Type /Page /Parent 2 0 R /MediaBox [0 0 %.1f %.1f] /Resources << /Font << /F1 4 0 R /F2 5 0 R >> >> /Contents %zu 0 R >>\nendobj\n", 6+i*2, pageW, pageH, 7+i*2); fwrite(po.data(), 1, po.size(), f);
		offs.push_back(ftell(f)); std::string co; AppendF(co, "%zu 0 obj\n<< /Length %zu >>\nstream\n", 7+i*2, pageStreams[i].size()); fwrite(co.data(), 1, co.size(), f);
		fwrite(pageStreams[i].data(), 1, pageStreams[i].size(), f); fwrite("\nendstream\nendobj\n", 1, 18, f);
	}
	long xref = ftell(f); std::string xr; AppendF(xr, "xref\n0 %zu\n0000000000 65535 f \n", offs.size());
	for (size_t i = 1; i < offs.size(); i++) AppendF(xr, "%010ld 00000 n \n", offs[i]);
	AppendF(xr, "trailer\n<< /Size %zu /Root 1 0 R >>\nstartxref\n%ld\n%%%%EOF\n", offs.size(), xref); fwrite(xr.data(), 1, xr.size(), f);
	fclose(f); return true;
}
