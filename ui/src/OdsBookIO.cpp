#include "RangeRef.h"
#include "OdsBookIO.h"
#include "MiniZip.h"
#include "CellIterator.h"
#include "CellParser.h"
#include "Formula.h"
#include "FontMetrics.h"
#include "Formatter.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <expat.h>
#include <map>
#include <string>

static void AppendXmlEsc(std::string& out, const char* s, bool attr = false) {
	for (const char* p = s; p && *p; p++) {
		if (*p == '&') out += "&amp;";
		else if (*p == '<') out += "&lt;";
		else if (*p == '>') out += "&gt;";
		else if (attr && *p == '"') out += "&quot;";
		else out.push_back(*p);
	}
}

bool IsODSBookFile(BPositionIO* source) {
	if (!source) return false;
	off_t pos = source->Position();
	unsigned char sig[4];
	ssize_t n = source->Read(sig, 4);
	source->Seek(pos, SEEK_SET);
	if (n != 4 || sig[0] != 'P' || sig[1] != 'K' || sig[2] != 0x03 || sig[3] != 0x04) return false;
	CZipReader zip;
	bool ok = zip.Open(source) && zip.HasEntry("content.xml") && zip.HasEntry("META-INF/manifest.xml");
	source->Seek(pos, SEEK_SET);
	return ok;
}

static std::string HexColor(rgb_color c) {
	char b[12]; snprintf(b, sizeof(b), "#%02x%02x%02x", c.red, c.green, c.blue); return b;
}

static rgb_color ParseHexColor(const char* s, rgb_color def) {
	if (!s || s[0] != '#' || strlen(s) < 7) return def;
	int r = 0, g = 0, b = 0;
	if (sscanf(s + 1, "%2x%2x%2x", &r, &g, &b) == 3) return rgb_color{(uint8)r, (uint8)g, (uint8)b, 255};
	return def;
}

status_t SaveODSBook(const std::vector<AscdSheet>& sheets, BPositionIO* dest) {
	if (!dest || sheets.empty()) return B_BAD_VALUE;
	std::string stylesXml, tablesXml, colStylesXml, rowStylesXml;
	std::map<std::string, std::string> styleMap;
	std::map<int, std::string> colStyleMap, rowStyleMap;
	int nextStyleId = 1, nextColId = 1, nextRowId = 1;
	for (size_t s = 0; s < sheets.size(); s++) {
		CContainer* doc = sheets[s].doc;
		std::map<int, float> cwMap, rhMap; std::map<int, bool> hidRowMap;
		for (size_t w = 0; w < sheets[s].colWidths.size(); w++) cwMap[sheets[s].colWidths[w].first] = sheets[s].colWidths[w].second;
		for (size_t h = 0; h < sheets[s].rowHeights.size(); h++) rhMap[sheets[s].rowHeights[h].first] = sheets[s].rowHeights[h].second;
		for (size_t hr = 0; hr < sheets[s].hiddenRows.size(); hr++) hidRowMap[sheets[s].hiddenRows[hr]] = true;
		range b(0, 0, -1, -1); doc->GetBounds(b);
		int maxC = std::max(1, (int)b.right), maxR = std::max(0, (int)b.bottom);
		for (auto& it : cwMap) maxC = std::max(maxC, it.first);
		for (auto& it : rhMap) maxR = std::max(maxR, it.first);
		const std::vector<range>& merges = doc->GetMergedRanges();
		for (size_t m = 0; m < merges.size(); m++) { maxC = std::max(maxC, (int)merges[m].right); maxR = std::max(maxR, (int)merges[m].bottom); }
		tablesXml += "<table:table table:name=\""; AppendXmlEsc(tablesXml, sheets[s].name.String(), true); tablesXml += "\">";
		for (int c = 1; c <= maxC; c++) {
			int wMm10 = (int)((cwMap.count(c) ? cwMap[c] : 80.0f) * 2.65f);
			if (!colStyleMap.count(wMm10)) {
				char cn[24], sb[180]; snprintf(cn, sizeof(cn), "co%d", nextColId++);
				snprintf(sb, sizeof(sb), "<style:style style:name=\"%s\" style:family=\"table-column\"><style:table-column-properties style:column-width=\"%.2fmm\"/></style:style>", cn, wMm10 / 10.0f);
				colStylesXml += sb; colStyleMap[wMm10] = cn;
			}
			tablesXml += "<table:table-column table:style-name=\"" + colStyleMap[wMm10] + "\"/>";
		}
		char numBuf[64], fBuf[16384];
		for (int r = 1; r <= maxR; r++) {
			std::string rowAttr;
			if (rhMap.count(r)) {
				int hMm10 = (int)(rhMap[r] * 2.65f);
				if (!rowStyleMap.count(hMm10)) {
					char rn[24], sb[180]; snprintf(rn, sizeof(rn), "ro%d", nextRowId++);
					snprintf(sb, sizeof(sb), "<style:style style:name=\"%s\" style:family=\"table-row\"><style:table-row-properties style:row-height=\"%.2fmm\"/></style:style>", rn, hMm10 / 10.0f);
					rowStylesXml += sb; rowStyleMap[hMm10] = rn;
				}
				rowAttr += " table:style-name=\"" + rowStyleMap[hMm10] + "\"";
			}
			if (hidRowMap.count(r)) rowAttr += " table:visibility=\"collapse\"";
			tablesXml += "<table:table-row" + rowAttr + ">";
			for (int c = 1; c <= maxC; c++) {
				bool isCov = false; int cSpan = 1, rSpan = 1;
				for (size_t m = 0; m < merges.size(); m++) if (c >= merges[m].left && c <= merges[m].right && r >= merges[m].top && r <= merges[m].bottom) {
					if (c == merges[m].left && r == merges[m].top) { cSpan = merges[m].right - merges[m].left + 1; rSpan = merges[m].bottom - merges[m].top + 1; } else isCov = true; break;
				}
				if (isCov) { tablesXml += "<table:covered-table-cell/>"; continue; }
				cell loc(c, r); Value v; doc->GetValue(loc, v); CellStyle cs; doc->GetCellStyle(loc, cs);
				font_family ff; font_style fs; float fsz = be_plain_font->Size(); rgb_color fc;
				if (cs.fFont >= 0 && (unsigned long)cs.fFont < gFontSizeTable.Count()) gFontSizeTable.GetFontInfo(cs.fFont, &ff, &fs, &fsz, &fc); else be_plain_font->GetFamilyAndStyle(&ff, &fs);
				bool bld = BString(fs).IFindFirst("Bold") >= 0, ita = BString(fs).IFindFirst("Italic") >= 0; int ptSz = (int)roundf(fsz);
				bool hasStyle = bld || ita || cs.fUnderline || cs.fWrapText || cs.fAlignment != 0 || cs.fVerticalAlignment != 0 || ptSz != (int)roundf(be_plain_font->Size()) || cs.fLowColor.red != 255 || cs.fLowColor.green != 255 || cs.fLowColor.blue != 255 || cs.fHighColor.red != 0 || cs.fHighColor.green != 0 || cs.fHighColor.blue != 0 || cs.fTBorderColor || cs.fBBorderColor || cs.fLBorderColor || cs.fRBorderColor;
				std::string stAttr;
				if (hasStyle) {
					char key[200]; snprintf(key, sizeof(key), "%d_%d_%d_%d_%d_%d_%d_%s_%s_%s_%d_%d_%d_%d", bld, ita, cs.fUnderline, cs.fWrapText, cs.fAlignment, cs.fVerticalAlignment, ptSz, HexColor(cs.fHighColor).c_str(), HexColor(cs.fLowColor).c_str(), HexColor(cs.fBorderColor).c_str(), cs.fTBorderColor, cs.fBBorderColor, cs.fLBorderColor, cs.fRBorderColor);
					if (!styleMap.count(key)) {
						char sn[24], fzB[24]; snprintf(sn, sizeof(sn), "ce%d", nextStyleId++); snprintf(fzB, sizeof(fzB), "%dpt", ptSz);
						std::string sd = "<style:style style:name=\"" + std::string(sn) + "\" style:family=\"table-cell\"><style:table-cell-properties";
						if (cs.fLowColor.red != 255 || cs.fLowColor.green != 255 || cs.fLowColor.blue != 255) sd += " fo:background-color=\"" + HexColor(cs.fLowColor) + "\"";
						if (cs.fWrapText) sd += " fo:wrap-option=\"wrap\"";
						if (cs.fVerticalAlignment == eVAlignMiddle) sd += " style:vertical-align=\"middle\""; else if (cs.fVerticalAlignment == eVAlignBottom) sd += " style:vertical-align=\"bottom\""; else if (cs.fVerticalAlignment == eVAlignTop) sd += " style:vertical-align=\"top\"";
						std::string bc = HexColor(cs.fBorderColor); auto bw = [](int t) { return t >= 3 ? "2.5pt" : (t == 2 ? "1.5pt" : "0.75pt"); };
						if (cs.fTBorderColor) sd += " fo:border-top=\"" + std::string(bw(cs.fTBorderColor)) + " solid " + bc + "\"";
						if (cs.fBBorderColor) sd += " fo:border-bottom=\"" + std::string(bw(cs.fBBorderColor)) + " solid " + bc + "\"";
						if (cs.fLBorderColor) sd += " fo:border-left=\"" + std::string(bw(cs.fLBorderColor)) + " solid " + bc + "\"";
						if (cs.fRBorderColor) sd += " fo:border-right=\"" + std::string(bw(cs.fRBorderColor)) + " solid " + bc + "\"";
						sd += "/><style:text-properties fo:color=\"" + HexColor(cs.fHighColor) + "\" fo:font-size=\"" + std::string(fzB) + "\"";
						if (bld) sd += " fo:font-weight=\"bold\"";
						if (ita) sd += " fo:font-style=\"italic\"";
						if (cs.fUnderline) sd += " style:text-underline-style=\"solid\"";
						sd += "/>";
						if (cs.fAlignment == eAlignCenter) sd += "<style:paragraph-properties fo:text-align=\"center\"/>"; else if (cs.fAlignment == eAlignRight) sd += "<style:paragraph-properties fo:text-align=\"end\"/>"; else if (cs.fAlignment == eAlignLeft) sd += "<style:paragraph-properties fo:text-align=\"start\"/>";
						sd += "</style:style>"; stylesXml += sd; styleMap[key] = sn;
					}
					stAttr = " table:style-name=\"" + styleMap[key] + "\"";
				}
				std::string spAttr; if (cSpan > 1) { char sb[48]; snprintf(sb, sizeof(sb), " table:number-columns-spanned=\"%d\"", cSpan); spAttr += sb; } if (rSpan > 1) { char sb[48]; snprintf(sb, sizeof(sb), " table:number-rows-spanned=\"%d\"", rSpan); spAttr += sb; }
				void* rf = doc->GetCellFormula(loc); std::string fAttr; if (rf) { CFormula fm(rf); fm.UnMangle(fBuf, loc, doc, false, '.', ';', true); fAttr = " table:formula=\"of:="; AppendXmlEsc(fAttr, fBuf, true); fAttr += "\""; }
				if (v.fType == eNumData && !v.IsNan()) { snprintf(numBuf, sizeof(numBuf), "%.15g", (double)v); tablesXml += "<table:table-cell" + stAttr + spAttr + fAttr + " office:value-type=\"float\" office:value=\"" + numBuf + "\"><text:p>" + numBuf + "</text:p></table:table-cell>"; }
				else if (v.fType == eTextData) { tablesXml += "<table:table-cell" + stAttr + spAttr + fAttr + " office:value-type=\"string\"><text:p>"; AppendXmlEsc(tablesXml, (const char*)v); tablesXml += "</text:p></table:table-cell>"; }
				else if (hasStyle || !spAttr.empty() || !fAttr.empty()) tablesXml += "<table:table-cell" + stAttr + spAttr + fAttr + "/>"; else tablesXml += "<table:table-cell/>";
			}
			tablesXml += "</table:table-row>";
		}
		if (!sheets[s].images.empty() || !sheets[s].charts.empty()) {
			tablesXml += "<table:shapes>";
			for (size_t im = 0; im < sheets[s].images.size(); im++) {
				const EmbeddedImage& img = sheets[s].images[im];
				char fb[256]; snprintf(fb, sizeof(fb), "<draw:frame svg:x=\"%.1fpt\" svg:y=\"%.1fpt\" svg:width=\"%.1fpt\" svg:height=\"%.1fpt\"><draw:image xlink:href=\"Pictures/img_%zu_%zu.png\" xlink:type=\"simple\" xlink:show=\"embed\"/></draw:frame>",
					(img.anchor.h - 1) * 60.0f + img.offsetX, (img.anchor.v - 1) * 16.5f + img.offsetY, img.width * 0.75f, img.height * 0.75f, s, im);
				tablesXml += fb;
			}
			for (size_t ch = 0; ch < sheets[s].charts.size(); ch++) {
				const ChartObject& c = sheets[s].charts[ch];
				char cb[256]; snprintf(cb, sizeof(cb), "<draw:frame draw:name=\"bq_chart:%d:%d:%d:%d:%d:%d:%.0f:%.0f:%.0f:%.0f\" svg:x=\"%.1fpt\" svg:y=\"%.1fpt\" svg:width=\"%.1fpt\" svg:height=\"%.1fpt\"><draw:text-box><text:p>",
					c.dataRange.left, c.dataRange.top, c.dataRange.right, c.dataRange.bottom, (int)c.type, c.rowOriented ? 1 : 0, c.frame.left, c.frame.top, c.frame.right, c.frame.bottom,
					c.frame.left * 0.75f, c.frame.top * 0.75f, c.frame.Width() * 0.75f, c.frame.Height() * 0.75f);
				tablesXml += cb; AppendXmlEsc(tablesXml, c.title.String()); tablesXml += "</text:p></draw:text-box></draw:frame>";
			}

			tablesXml += "</table:shapes>";
		}
		if (!sheets[s].sparklines.empty()) {
			auto colStr = [](int col, char* o) { char b[8]; int n=0; while(col>0){b[n++]='A'+(col-1)%26; col=(col-1)/26;} for(int i=0;i<n;i++)o[i]=b[n-1-i]; o[n]=0; };
			std::string shRef; bool hasSp = (sheets[s].name.FindFirst(' ') >= 0);
			if (hasSp) shRef += "&apos;";
			AppendXmlEsc(shRef, sheets[s].name.String(), true);
			if (hasSp) shRef += "&apos;";
			tablesXml += "<calcext:sparkline-groups>";
			for (size_t sp = 0; sp < sheets[s].sparklines.size(); sp++) {
				const AscdSparkline& sk = sheets[s].sparklines[sp];
				const char* tpStr = (sk.type == 1) ? "column" : (sk.type == 2 ? "stacked" : "line");
				char cDest[8], cL[8], cR[8], gBuf[512], sBuf[256];
				colStr(sk.dest.h, cDest); colStr(sk.dataRange.left, cL); colStr(sk.dataRange.right, cR);
				snprintf(gBuf, sizeof(gBuf), "<calcext:sparkline-group calcext:id=\"00000001-0001-4000-8000-%012zu\" calcext:type=\"%s\" calcext:series-color=\"%s\" calcext:line-width=\"0.75pt\" calcext:display-empty-cells-as=\"zero\" calcext:high=\"%s\" calcext:low=\"%s\" calcext:min-axis-type=\"individual\" calcext:max-axis-type=\"individual\" calcext:color-negative=\"#d73737\" calcext:color-high=\"#1ea550\" calcext:color-low=\"#d72d2d\"><calcext:sparklines>",
					sp + 1, tpStr, HexColor(sk.color).c_str(), sk.showMarkers ? "true" : "false", sk.showMarkers ? "true" : "false");
				snprintf(sBuf, sizeof(sBuf), "<calcext:sparkline calcext:cell-address=\"%s.%s%d\" calcext:data-range=\"%s.%s%d:%s.%s%d\"/></calcext:sparklines></calcext:sparkline-group>",
					shRef.c_str(), cDest, sk.dest.v, shRef.c_str(), cL, sk.dataRange.top, shRef.c_str(), cR, sk.dataRange.bottom);
				tablesXml += gBuf; tablesXml += sBuf;
			}
			tablesXml += "</calcext:sparkline-groups>";
		}
		tablesXml += "</table:table>";
	}
	std::string xml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" xmlns:fo=\"urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0\" xmlns:calcext=\"urn:org:documentfoundation:names:experimental:calc:xmlns:calcext:1.0\" office:version=\"1.3\"><office:automatic-styles>" + colStylesXml + rowStylesXml + stylesXml + "</office:automatic-styles><office:body><office:spreadsheet>" + tablesXml + "</office:spreadsheet></office:body></office:document-content>";
	static const char kMime[] = "application/vnd.oasis.opendocument.spreadsheet";
	CZipWriter zip; zip.Begin(dest);
	std::string manExtra;
	for (size_t s = 0; s < sheets.size(); s++) {
		for (size_t im = 0; im < sheets[s].images.size(); im++) {
			const EmbeddedImage& img = sheets[s].images[im];
			if (img.pngData.empty()) continue;
			char pn[64]; snprintf(pn, sizeof(pn), "Pictures/img_%zu_%zu.png", s, im);
			zip.AddEntry(pn, img.pngData.data(), img.pngData.size());
			manExtra += "<manifest:file-entry manifest:full-path=\"" + std::string(pn) + "\" manifest:media-type=\"image/png\"/>\n";
		}
	}
	std::string manStr = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\" manifest:version=\"1.3\"><manifest:file-entry manifest:full-path=\"/\" manifest:version=\"1.3\" manifest:media-type=\"application/vnd.oasis.opendocument.spreadsheet\"/><manifest:file-entry manifest:full-path=\"content.xml\" manifest:media-type=\"text/xml\"/>" + manExtra + "</manifest:manifest>\n";
	if (!zip.AddEntry("mimetype", kMime, strlen(kMime)) || !zip.AddEntry("META-INF/manifest.xml", manStr.data(), manStr.size()) || !zip.AddEntry("content.xml", xml.data(), xml.size())) return B_IO_ERROR;
	return zip.Close() ? B_OK : B_IO_ERROR;
}
struct OdsCellStyleDef {
	bool bold = false, italic = false, underline = false, wrap = false; char align = 0, valign = 0; float fontSize = 0.0f;
	rgb_color fg = {0,0,0,255}, bg = {255,255,255,255}, brdCol = {0,0,0,255}; int tBrd = 0, bBrd = 0, lBrd = 0, rBrd = 0;
};
struct OdsBookParseCtx {
	std::vector<AscdSheet>* outSheets; AscdSheet curSheet; bool inTable = false, inTextP = false;
	int curRow = 1, curCol = 1, colRep = 1, rowRep = 1, tableColIdx = 1, colSpan = 1, rowSpan = 1;
	std::string valType, valStr, formulaStr, textStr, cellStyleName, curStyleName, curStyleFamily;
	std::map<std::string, OdsCellStyleDef> cellStyles; std::map<std::string, float> colStyles, rowStyles; CZipReader* zip = NULL; bool inChartFrame = false; ChartObject pendingChart; int32 spkGrpType = 0; rgb_color spkGrpCol = {30,100,210,255}; bool spkGrpMrk = true;
};
static const char* GetXmlAttr(const char** atts, const char* name) { for (int i = 0; atts && atts[i]; i += 2) if (strcmp(atts[i], name) == 0) return atts[i + 1]; return NULL; }
static std::string OdsFormulaToInternal(const std::string& f) {
	std::string in = (f.compare(0, 4, "of:=") == 0) ? f.substr(4) : ((!f.empty() && f[0] == '=') ? f.substr(1) : f), out;
	for (size_t i = 0; i < in.size(); i++) { if (in[i] == '[' && i + 1 < in.size() && in[i + 1] == '.') { i += 2; while (i < in.size() && in[i] != ']') out.push_back(in[i++]); } else out.push_back(in[i]); }
	return out;
}
static int ParseOdsBrd(const char* b) { if (!b || strcmp(b, "none") == 0) return 0; float pt = (float)atof(b); return pt >= 2.0f ? 3 : (pt >= 1.2f ? 2 : 1); }
static void XMLCALL OdsStart(void* ud, const char* name, const char** atts) {
	OdsBookParseCtx* ctx = (OdsBookParseCtx*)ud;
	if (strcmp(name, "style:style") == 0) { const char* nm = GetXmlAttr(atts, "style:name"); const char* fm = GetXmlAttr(atts, "style:family"); ctx->curStyleName = nm ? nm : ""; ctx->curStyleFamily = fm ? fm : ""; }
	else if (strcmp(name, "style:table-column-properties") == 0 && ctx->curStyleFamily == "table-column") { if (const char* cw = GetXmlAttr(atts, "style:column-width")) { float mm = (float)atof(cw); if (strstr(cw, "cm")) mm *= 10.0f; else if (strstr(cw, "in")) mm *= 25.4f; else if (strstr(cw, "pt")) mm *= 0.3528f; if (mm > 1.0f) ctx->colStyles[ctx->curStyleName] = std::max(28.0f, mm * 3.77f); } }
	else if (strcmp(name, "style:table-row-properties") == 0 && ctx->curStyleFamily == "table-row") { if (const char* rh = GetXmlAttr(atts, "style:row-height")) { float mm = (float)atof(rh); if (strstr(rh, "cm")) mm *= 10.0f; else if (strstr(rh, "in")) mm *= 25.4f; else if (strstr(rh, "pt")) mm *= 0.3528f; if (mm > 1.0f) ctx->rowStyles[ctx->curStyleName] = std::max(16.0f, mm * 3.77f); } }
	else if (strcmp(name, "style:table-cell-properties") == 0 && ctx->curStyleFamily == "table-cell") {
		OdsCellStyleDef& d = ctx->cellStyles[ctx->curStyleName];
		if (const char* bg = GetXmlAttr(atts, "fo:background-color")) d.bg = ParseHexColor(bg, d.bg);
		if (const char* wr = GetXmlAttr(atts, "fo:wrap-option")) d.wrap = (strcmp(wr, "wrap") == 0);
		if (const char* va = GetXmlAttr(atts, "style:vertical-align")) { d.valign = strcmp(va, "middle") == 0 ? eVAlignMiddle : (strcmp(va, "bottom") == 0 ? eVAlignBottom : (strcmp(va, "top") == 0 ? eVAlignTop : 0)); }
		auto pb = [&](const char* a, int& s) { if (const char* b = GetXmlAttr(atts, a)) { s = ParseOdsBrd(b); if (s > 0) { if (const char* h = strchr(b, '#')) d.brdCol = ParseHexColor(h, d.brdCol); } } };
		pb("fo:border-top", d.tBrd); pb("fo:border-bottom", d.bBrd); pb("fo:border-left", d.lBrd); pb("fo:border-right", d.rBrd);
		if (const char* ba = GetXmlAttr(atts, "fo:border")) { int t = ParseOdsBrd(ba); if (t > 0) { d.tBrd = d.bBrd = d.lBrd = d.rBrd = t; if (const char* h = strchr(ba, '#')) d.brdCol = ParseHexColor(h, d.brdCol); } }
	} else if (strcmp(name, "style:text-properties") == 0 && ctx->curStyleFamily == "table-cell") {
		OdsCellStyleDef& d = ctx->cellStyles[ctx->curStyleName];
		if (const char* c = GetXmlAttr(atts, "fo:color")) d.fg = ParseHexColor(c, d.fg);
		if (const char* fz = GetXmlAttr(atts, "fo:font-size")) { float pt = (float)atof(fz); if (pt >= 6.0f && pt <= 96.0f) d.fontSize = pt; }
		if (const char* w = GetXmlAttr(atts, "fo:font-weight")) d.bold = (strcmp(w, "bold") == 0);
		if (const char* s = GetXmlAttr(atts, "fo:font-style")) d.italic = (strcmp(s, "italic") == 0);
		if (const char* u = GetXmlAttr(atts, "style:text-underline-style")) d.underline = (strcmp(u, "none") != 0);
	} else if (strcmp(name, "style:paragraph-properties") == 0 && ctx->curStyleFamily == "table-cell") {
		OdsCellStyleDef& d = ctx->cellStyles[ctx->curStyleName];
		if (const char* a = GetXmlAttr(atts, "fo:text-align")) d.align = strcmp(a, "center") == 0 ? eAlignCenter : ((strcmp(a, "end") == 0 || strcmp(a, "right") == 0) ? eAlignRight : ((strcmp(a, "start") == 0 || strcmp(a, "left") == 0) ? eAlignLeft : 0));
	}
	else if (strcmp(name, "table:table") == 0) {
		ctx->inTable = true; ctx->curRow = 1; ctx->tableColIdx = 1; ctx->curSheet = AscdSheet();
		const char* tn = GetXmlAttr(atts, "table:name"); ctx->curSheet.name = (tn && tn[0]) ? tn : "Arkusz1"; ctx->curSheet.doc = new CContainer(NULL, NULL);
	} else if (!ctx->inTable) return;
	else if (strcmp(name, "table:table-column") == 0) {
		int rep = 1; if (const char* r = GetXmlAttr(atts, "table:number-columns-repeated")) rep = std::max(1, atoi(r));
		const char* sn = GetXmlAttr(atts, "table:style-name"); if (sn && ctx->colStyles.count(sn) && rep < 100) for (int i = 0; i < rep; i++) ctx->curSheet.colWidths.push_back(std::make_pair(ctx->tableColIdx + i, ctx->colStyles[sn]));
		ctx->tableColIdx += rep;
	} else if (strcmp(name, "table:table-row") == 0) {
		ctx->curCol = 1; ctx->rowRep = 1; if (const char* r = GetXmlAttr(atts, "table:number-rows-repeated")) ctx->rowRep = std::max(1, atoi(r));
		const char* sn = GetXmlAttr(atts, "table:style-name"); if (sn && ctx->rowStyles.count(sn) && ctx->rowRep < 100) for (int i = 0; i < ctx->rowRep; i++) ctx->curSheet.rowHeights.push_back(std::make_pair(ctx->curRow + i, ctx->rowStyles[sn]));
		if (const char* vis = GetXmlAttr(atts, "table:visibility")) if (strcmp(vis, "collapse") == 0 && ctx->rowRep < 100) for (int i = 0; i < ctx->rowRep; i++) ctx->curSheet.hiddenRows.push_back(ctx->curRow + i);
	} else if (strcmp(name, "table:table-cell") == 0 || strcmp(name, "table:covered-table-cell") == 0) {
		ctx->valType.clear(); ctx->valStr.clear(); ctx->formulaStr.clear(); ctx->textStr.clear(); ctx->colRep = 1; ctx->colSpan = 1; ctx->rowSpan = 1;
		if (const char* vt = GetXmlAttr(atts, "office:value-type")) ctx->valType = vt;
		const char* v = GetXmlAttr(atts, "office:value"); if (!v) v = GetXmlAttr(atts, "office:boolean-value"); if (!v) v = GetXmlAttr(atts, "office:string-value"); if (v) ctx->valStr = v;
		if (const char* f = GetXmlAttr(atts, "table:formula")) ctx->formulaStr = f;
		const char* sn = GetXmlAttr(atts, "table:style-name"); ctx->cellStyleName = sn ? sn : "";
		if (const char* r = GetXmlAttr(atts, "table:number-columns-repeated")) ctx->colRep = std::max(1, atoi(r));
		if (const char* cs = GetXmlAttr(atts, "table:number-columns-spanned")) ctx->colSpan = std::max(1, atoi(cs));
		if (const char* rs = GetXmlAttr(atts, "table:number-rows-spanned")) ctx->rowSpan = std::max(1, atoi(rs));
	} else if (strcmp(name, "calcext:sparkline-group") == 0) {
		const char* tp = GetXmlAttr(atts, "calcext:type");
		ctx->spkGrpType = (tp && strcmp(tp, "column") == 0) ? 1 : ((tp && strcmp(tp, "stacked") == 0) ? 2 : 0);
		if (const char* sc = GetXmlAttr(atts, "calcext:series-color")) ctx->spkGrpCol = ParseHexColor(sc, rgb_color{30,100,210,255});
		const char* hi = GetXmlAttr(atts, "calcext:high"); const char* lo = GetXmlAttr(atts, "calcext:low");
		ctx->spkGrpMrk = (hi && strcmp(hi, "true") == 0) || (lo && strcmp(lo, "true") == 0);
	} else if (strcmp(name, "calcext:sparkline") == 0) {
		const char* ca = GetXmlAttr(atts, "calcext:cell-address");
		const char* dr = GetXmlAttr(atts, "calcext:data-range");
		if (ca && dr) {
			const char* dot1 = strrchr(ca, '.'); range rDst;
			std::string drs(dr); size_t colPos = drs.find(':');
			std::string p1 = (colPos != std::string::npos) ? drs.substr(0, colPos) : drs;
			std::string p2 = (colPos != std::string::npos) ? drs.substr(colPos + 1) : drs;
			size_t d1 = p1.rfind('.'), d2 = p2.rfind('.');
			range r1, r2;
			if (dot1 && ParseRangeRef(dot1 + 1, rDst)
				&& d1 != std::string::npos && ParseRangeRef(p1.substr(d1 + 1).c_str(), r1)
				&& d2 != std::string::npos && ParseRangeRef(p2.substr(d2 + 1).c_str(), r2)) {
				AscdSparkline sk; sk.dest.Set(rDst.left, rDst.top);
				sk.dataRange.Set(std::min(r1.left, r2.left), std::min(r1.top, r2.top), std::max(r1.right, r2.right), std::max(r1.bottom, r2.bottom));
				sk.type = ctx->spkGrpType; sk.color = ctx->spkGrpCol; sk.showMarkers = ctx->spkGrpMrk;
				ctx->curSheet.sparklines.push_back(sk);
			}
		}
	} else if (strcmp(name, "draw:frame") == 0) {
		const char* dn = GetXmlAttr(atts, "draw:name");
		int l=1, t=1, r=2, b=5, tp=0, ro=0, ch=1, cv=1, cr=30, cg=100, cb=210, mk=1; float fl=100, ft=40, fr=400, fb=220;
		if (dn && sscanf(dn, "bq_sparkline:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d:%d", &ch, &cv, &l, &t, &r, &b, &tp, &cr, &cg, &cb, &mk) == 11) {
			AscdSparkline sk; sk.dest.Set(ch, cv); sk.dataRange.Set(l, t, r, b); sk.type = tp;
			sk.color = rgb_color{(uint8)cr, (uint8)cg, (uint8)cb, 255}; sk.showMarkers = (mk != 0);
			ctx->curSheet.sparklines.push_back(sk);
		} else if (dn && sscanf(dn, "bq_chart:%d:%d:%d:%d:%d:%d:%f:%f:%f:%f", &l, &t, &r, &b, &tp, &ro, &fl, &ft, &fr, &fb) == 10) {
			ctx->inChartFrame = true; ctx->pendingChart = ChartObject();
			ctx->pendingChart.dataRange.Set(l, t, r, b); ctx->pendingChart.type = (ChartType)tp; ctx->pendingChart.rowOriented = (ro != 0);
			ctx->pendingChart.frame.Set(fl, ft, fr, fb); ctx->textStr.clear();
		}
	} else if (strcmp(name, "draw:image") == 0 && ctx->zip) {
		const char* href = GetXmlAttr(atts, "xlink:href");
		std::vector<unsigned char> png;
		if (href && ctx->zip->ReadEntry(href, png) && !png.empty()) {
			EmbeddedImage img; img.pngData = png; ctx->curSheet.images.push_back(img);
		}
	} else if (strcmp(name, "text:p") == 0) ctx->inTextP = true;
}

static void XMLCALL OdsEnd(void* ud, const char* name) {
	OdsBookParseCtx* ctx = (OdsBookParseCtx*)ud;
	if (strcmp(name, "style:style") == 0) { ctx->curStyleName.clear(); ctx->curStyleFamily.clear(); }
	else if (strcmp(name, "table:table") == 0 && ctx->inTable) { ctx->inTable = false; ctx->outSheets->push_back(ctx->curSheet); }
	else if (!ctx->inTable) return;
	else if (strcmp(name, "table:table-row") == 0) ctx->curRow += ctx->rowRep;
	else if (strcmp(name, "table:table-cell") == 0 || strcmp(name, "table:covered-table-cell") == 0) {
		if (ctx->colSpan > 1 || ctx->rowSpan > 1) ctx->curSheet.doc->AddMergedRange(range(ctx->curCol, ctx->curRow, ctx->curCol + ctx->colSpan - 1, ctx->curRow + ctx->rowSpan - 1));
		bool hasData = !ctx->formulaStr.empty() || !ctx->valType.empty() || !ctx->textStr.empty(), hasSt = !ctx->cellStyleName.empty() && ctx->cellStyles.count(ctx->cellStyleName);
		int rep = (hasData || hasSt) ? std::min(ctx->colRep, 256) : ctx->colRep;
		for (int k = 0; k < rep && (hasData || hasSt); k++) {
			cell loc(ctx->curCol + k, ctx->curRow);
			if (!ctx->formulaStr.empty()) { std::string eq = "=" + OdsFormulaToInternal(ctx->formulaStr); try { TryToParseString(eq.c_str(), loc, ctx->curSheet.doc, false); } catch (...) {} }
			else if (ctx->valType == "string" || (ctx->valType.empty() && ctx->valStr.empty())) { std::string t = !ctx->textStr.empty() ? ctx->textStr : ctx->valStr; if (!t.empty()) ctx->curSheet.doc->NewCell(loc, Value(t.c_str()), NULL); }
			else { std::string t = !ctx->valStr.empty() ? ctx->valStr : ctx->textStr; if (!t.empty()) { try { TryToParseString(t.c_str(), loc, ctx->curSheet.doc, false); } catch (...) {} } }
			if (hasSt) {
				const OdsCellStyleDef& d = ctx->cellStyles[ctx->cellStyleName]; CellStyle cs; ctx->curSheet.doc->GetCellStyle(loc, cs);
				cs.fLowColor = d.bg; cs.fHighColor = d.fg; cs.fUnderline = d.underline; cs.fWrapText = d.wrap; cs.fAlignment = d.align; cs.fVerticalAlignment = d.valign;
				cs.fTBorderColor = d.tBrd; cs.fBBorderColor = d.bBrd; cs.fLBorderColor = d.lBrd; cs.fRBorderColor = d.rBrd; cs.fBorderColor = d.brdCol;
				font_family ff; font_style fs; be_plain_font->GetFamilyAndStyle(&ff, &fs);
				const char* sty = (d.bold && d.italic) ? "Bold Italic" : (d.bold ? "Bold" : (d.italic ? "Italic" : "Regular"));
				cs.fFont = (int)gFontSizeTable.GetFontID(ff, sty, d.fontSize > 0.0f ? d.fontSize : be_plain_font->Size(), d.fg);
				ctx->curSheet.doc->SetCellStyle(loc, cs);
			}
		}
		ctx->curCol += ctx->colRep;
	} else if (strcmp(name, "draw:frame") == 0 && ctx->inChartFrame) {
		ctx->pendingChart.title = ctx->textStr.c_str();
		ctx->curSheet.charts.push_back(ctx->pendingChart);
		ctx->inChartFrame = false;
	} else if (strcmp(name, "text:p") == 0) ctx->inTextP = false;
}
static void XMLCALL OdsChars(void* ud, const char* s, int len) { OdsBookParseCtx* ctx = (OdsBookParseCtx*)ud; if (ctx->inTextP) ctx->textStr.append(s, len); }
status_t LoadODSBook(BPositionIO* source, std::vector<AscdSheet>* outSheets) {
	if (!source || !outSheets) return B_BAD_VALUE;
	CZipReader zip; if (!zip.Open(source)) return B_BAD_DATA;
	std::vector<unsigned char> xml; if (!zip.ReadEntry("content.xml", xml)) return B_BAD_DATA;
	OdsBookParseCtx ctx; ctx.outSheets = outSheets; ctx.zip = &zip; XML_Parser p = XML_ParserCreate(NULL);
	XML_SetUserData(p, &ctx); XML_SetElementHandler(p, OdsStart, OdsEnd); XML_SetCharacterDataHandler(p, OdsChars);
	XML_Status st = XML_Parse(p, (const char*)xml.data(), (int)xml.size(), 1); XML_ParserFree(p);
	return (st == XML_STATUS_OK && !outSheets->empty()) ? B_OK : B_BAD_DATA;
}
