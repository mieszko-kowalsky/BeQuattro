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
	std::string stylesXml, tablesXml, colStylesXml;
	std::map<std::string, std::string> styleMap;
	std::map<int, std::string> colStyleMap;
	int nextStyleId = 1, nextColId = 1;

	for (size_t s = 0; s < sheets.size(); s++) {
		CContainer* doc = sheets[s].doc;
		std::map<int, float> cwMap;
		for (size_t w = 0; w < sheets[s].colWidths.size(); w++) cwMap[sheets[s].colWidths[w].first] = sheets[s].colWidths[w].second;

		range b(0, 0, -1, -1); doc->GetBounds(b);
		int maxC = std::max(1, (int)b.right), maxR = std::max(0, (int)b.bottom);
		for (std::map<int, float>::iterator it = cwMap.begin(); it != cwMap.end(); ++it) maxC = std::max(maxC, it->first);

		tablesXml += "<table:table table:name=\"";
		AppendXmlEsc(tablesXml, sheets[s].name.String(), true);
		tablesXml += "\">";
		for (int c = 1; c <= maxC; c++) {
			float wPx = cwMap.count(c) ? cwMap[c] : 80.0f;
			int wMm10 = (int)(wPx * 2.65f);
			if (colStyleMap.find(wMm10) == colStyleMap.end()) {
				char cn[24], sb[160]; snprintf(cn, sizeof(cn), "co%d", nextColId++);
				snprintf(sb, sizeof(sb), "<style:style style:name=\"%s\" style:family=\"table-column\"><style:table-column-properties style:column-width=\"%.2fmm\"/></style:style>", cn, wMm10 / 10.0f);
				colStylesXml += sb; colStyleMap[wMm10] = cn;
			}
			tablesXml += "<table:table-column table:style-name=\"" + colStyleMap[wMm10] + "\"/>";
		}

		char numBuf[64], fBuf[16384];
		for (int r = 1; r <= maxR; r++) {
			tablesXml += "<table:table-row>";
			for (int c = 1; c <= maxC; c++) {
				cell loc(c, r);
				Value v; doc->GetValue(loc, v);
				CellStyle cs; doc->GetCellStyle(loc, cs);
				font_family ff; font_style fs; float fsz = be_plain_font->Size(); rgb_color fc;
				if (cs.fFont >= 0 && (unsigned long)cs.fFont < gFontSizeTable.Count()) gFontSizeTable.GetFontInfo(cs.fFont, &ff, &fs, &fsz, &fc);
				else be_plain_font->GetFamilyAndStyle(&ff, &fs);
				bool bld = BString(fs).IFindFirst("Bold") >= 0, ita = BString(fs).IFindFirst("Italic") >= 0;
				bool hasStyle = bld || ita || cs.fUnderline || cs.fAlignment != 0 || cs.fLowColor.red != 255 || cs.fLowColor.green != 255 || cs.fLowColor.blue != 255
					|| cs.fHighColor.red != 0 || cs.fHighColor.green != 0 || cs.fHighColor.blue != 0 || cs.fTBorderColor || cs.fBBorderColor || cs.fLBorderColor || cs.fRBorderColor;
				std::string stAttr;
				if (hasStyle) {
					char key[160];
					snprintf(key, sizeof(key), "%d_%d_%d_%d_%s_%s_%s_%d_%d_%d_%d", bld, ita, cs.fUnderline, cs.fAlignment,
						HexColor(cs.fHighColor).c_str(), HexColor(cs.fLowColor).c_str(), HexColor(cs.fBorderColor).c_str(),
						cs.fTBorderColor, cs.fBBorderColor, cs.fLBorderColor, cs.fRBorderColor);
					if (styleMap.find(key) == styleMap.end()) {
						char sn[24]; snprintf(sn, sizeof(sn), "ce%d", nextStyleId++);
						std::string sd = "<style:style style:name=\"" + std::string(sn) + "\" style:family=\"table-cell\"><style:table-cell-properties";
						if (cs.fLowColor.red != 255 || cs.fLowColor.green != 255 || cs.fLowColor.blue != 255) sd += " fo:background-color=\"" + HexColor(cs.fLowColor) + "\"";
						std::string bc = HexColor(cs.fBorderColor);
						if (cs.fTBorderColor) sd += " fo:border-top=\"0.75pt solid " + bc + "\"";
						if (cs.fBBorderColor) sd += " fo:border-bottom=\"0.75pt solid " + bc + "\"";
						if (cs.fLBorderColor) sd += " fo:border-left=\"0.75pt solid " + bc + "\"";
						if (cs.fRBorderColor) sd += " fo:border-right=\"0.75pt solid " + bc + "\"";
						sd += "/><style:text-properties fo:color=\"" + HexColor(cs.fHighColor) + "\"";
						if (bld) sd += " fo:font-weight=\"bold\"";
						if (ita) sd += " fo:font-style=\"italic\"";
						if (cs.fUnderline) sd += " style:text-underline-style=\"solid\"";
						sd += "/>";
						if (cs.fAlignment == eAlignCenter) sd += "<style:paragraph-properties fo:text-align=\"center\"/>";
						else if (cs.fAlignment == eAlignRight) sd += "<style:paragraph-properties fo:text-align=\"end\"/>";
						else if (cs.fAlignment == eAlignLeft) sd += "<style:paragraph-properties fo:text-align=\"start\"/>";
						sd += "</style:style>";
						stylesXml += sd; styleMap[key] = sn;
					}
					stAttr = " table:style-name=\"" + styleMap[key] + "\"";
				}
				void* rf = doc->GetCellFormula(loc);
				std::string fAttr;
				if (rf) { CFormula fm(rf); fm.UnMangle(fBuf, loc, doc, false, '.', ';', true); fAttr = " table:formula=\"of:="; AppendXmlEsc(fAttr, fBuf, true); fAttr += "\""; }
				if (v.fType == eNumData && !v.IsNan()) {
					snprintf(numBuf, sizeof(numBuf), "%.15g", (double)v);
					tablesXml += "<table:table-cell" + stAttr + fAttr + " office:value-type=\"float\" office:value=\"" + numBuf + "\"><text:p>" + numBuf + "</text:p></table:table-cell>";
				} else if (v.fType == eTextData) {
					tablesXml += "<table:table-cell" + stAttr + fAttr + " office:value-type=\"string\"><text:p>";
					AppendXmlEsc(tablesXml, (const char*)v); tablesXml += "</text:p></table:table-cell>";
				} else if (hasStyle || !fAttr.empty()) {
					tablesXml += "<table:table-cell" + stAttr + fAttr + "/>";
				} else tablesXml += "<table:table-cell/>";
			}
			tablesXml += "</table:table-row>";
		}
		tablesXml += "</table:table>";
	}

	std::string xml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" "
		"xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" "
		"xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" "
		"xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" "
		"xmlns:fo=\"urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0\" office:version=\"1.2\">"
		"<office:automatic-styles>" + colStylesXml + stylesXml + "</office:automatic-styles>"
		"<office:body><office:spreadsheet>" + tablesXml + "</office:spreadsheet></office:body></office:document-content>";

	static const char kMime[] = "application/vnd.oasis.opendocument.spreadsheet";
	static const char kMan[] = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\" manifest:version=\"1.2\">\n<manifest:file-entry manifest:full-path=\"/\" manifest:version=\"1.2\" manifest:media-type=\"application/vnd.oasis.opendocument.spreadsheet\"/>\n<manifest:file-entry manifest:full-path=\"content.xml\" manifest:media-type=\"text/xml\"/>\n</manifest:manifest>\n";
	CZipWriter zip; zip.Begin(dest);
	if (!zip.AddEntry("mimetype", kMime, strlen(kMime))) return B_IO_ERROR;
	if (!zip.AddEntry("META-INF/manifest.xml", kMan, strlen(kMan))) return B_IO_ERROR;
	if (!zip.AddEntry("content.xml", xml.data(), xml.size())) return B_IO_ERROR;
	return zip.Close() ? B_OK : B_IO_ERROR;
}

struct OdsCellStyleDef {
	bool bold = false, italic = false, underline = false;
	char align = 0;
	rgb_color fg = {0, 0, 0, 255}, bg = {255, 255, 255, 255}, brdCol = {0, 0, 0, 255};
	int tBrd = 0, bBrd = 0, lBrd = 0, rBrd = 0;
};

struct OdsBookParseCtx {
	std::vector<AscdSheet>* outSheets;
	AscdSheet curSheet;
	bool inTable = false, inTextP = false;
	int curRow = 1, curCol = 1, colRep = 1, rowRep = 1, tableColIdx = 1;
	std::string valType, valStr, formulaStr, textStr, cellStyleName, curStyleName, curStyleFamily;
	std::map<std::string, OdsCellStyleDef> cellStyles;
	std::map<std::string, float> colStyles;
};

static const char* GetXmlAttr(const char** atts, const char* name) {
	for (int i = 0; atts && atts[i]; i += 2) if (strcmp(atts[i], name) == 0) return atts[i + 1];
	return NULL;
}

static std::string OdsFormulaToInternal(const std::string& f) {
	std::string in = (f.compare(0, 4, "of:=") == 0) ? f.substr(4) : ((!f.empty() && f[0] == '=') ? f.substr(1) : f);
	std::string out;
	for (size_t i = 0; i < in.size(); i++) {
		if (in[i] == '[' && i + 1 < in.size() && in[i + 1] == '.') {
			i += 2;
			while (i < in.size() && in[i] != ']') { out.push_back(in[i]); i++; }
		} else out.push_back(in[i]);
	}
	return out;
}

static void XMLCALL OdsStart(void* ud, const char* name, const char** atts) {
	OdsBookParseCtx* ctx = (OdsBookParseCtx*)ud;
	if (strcmp(name, "style:style") == 0) {
		const char* nm = GetXmlAttr(atts, "style:name"); const char* fm = GetXmlAttr(atts, "style:family");
		ctx->curStyleName = nm ? nm : ""; ctx->curStyleFamily = fm ? fm : "";
	} else if (strcmp(name, "style:table-column-properties") == 0 && ctx->curStyleFamily == "table-column") {
		const char* cw = GetXmlAttr(atts, "style:column-width");
		if (cw) { float mm = (float)atof(cw); if (mm > 1.0f) ctx->colStyles[ctx->curStyleName] = std::max(28.0f, mm * 3.77f); }
	} else if (strcmp(name, "style:table-cell-properties") == 0 && ctx->curStyleFamily == "table-cell") {
		OdsCellStyleDef& d = ctx->cellStyles[ctx->curStyleName];
		if (const char* bg = GetXmlAttr(atts, "fo:background-color")) d.bg = ParseHexColor(bg, d.bg);
		auto parseBrd = [&](const char* attr, int& side) {
			if (const char* b = GetXmlAttr(atts, attr)) {
				if (strcmp(b, "none") != 0) { side = 1; const char* h = strchr(b, '#'); if (h) d.brdCol = ParseHexColor(h, d.brdCol); }
			}
		};
		parseBrd("fo:border-top", d.tBrd); parseBrd("fo:border-bottom", d.bBrd);
		parseBrd("fo:border-left", d.lBrd); parseBrd("fo:border-right", d.rBrd);
		if (const char* ba = GetXmlAttr(atts, "fo:border")) {
			if (strcmp(ba, "none") != 0) { d.tBrd = d.bBrd = d.lBrd = d.rBrd = 1; const char* h = strchr(ba, '#'); if (h) d.brdCol = ParseHexColor(h, d.brdCol); }
		}
	} else if (strcmp(name, "style:text-properties") == 0 && ctx->curStyleFamily == "table-cell") {
		OdsCellStyleDef& d = ctx->cellStyles[ctx->curStyleName];
		if (const char* c = GetXmlAttr(atts, "fo:color")) d.fg = ParseHexColor(c, d.fg);
		if (const char* w = GetXmlAttr(atts, "fo:font-weight")) d.bold = (strcmp(w, "bold") == 0);
		if (const char* s = GetXmlAttr(atts, "fo:font-style")) d.italic = (strcmp(s, "italic") == 0);
		if (const char* u = GetXmlAttr(atts, "style:text-underline-style")) d.underline = (strcmp(u, "none") != 0);
	} else if (strcmp(name, "style:paragraph-properties") == 0 && ctx->curStyleFamily == "table-cell") {
		OdsCellStyleDef& d = ctx->cellStyles[ctx->curStyleName];
		if (const char* a = GetXmlAttr(atts, "fo:text-align")) {
			if (strcmp(a, "center") == 0) d.align = eAlignCenter;
			else if (strcmp(a, "end") == 0 || strcmp(a, "right") == 0) d.align = eAlignRight;
			else if (strcmp(a, "start") == 0 || strcmp(a, "left") == 0) d.align = eAlignLeft;
		}
	} else if (strcmp(name, "table:table") == 0) {
		ctx->inTable = true; ctx->curRow = 1; ctx->tableColIdx = 1;
		ctx->curSheet = AscdSheet();
		const char* tn = GetXmlAttr(atts, "table:name");
		ctx->curSheet.name = (tn && tn[0]) ? tn : "Arkusz1";
		ctx->curSheet.doc = new CContainer(NULL, NULL);
	} else if (!ctx->inTable) return;
	else if (strcmp(name, "table:table-column") == 0) {
		int rep = 1; if (const char* r = GetXmlAttr(atts, "table:number-columns-repeated")) rep = std::max(1, atoi(r));
		const char* sn = GetXmlAttr(atts, "table:style-name");
		if (sn && ctx->colStyles.count(sn) && rep < 100) {
			for (int i = 0; i < rep; i++) ctx->curSheet.colWidths.push_back(std::make_pair(ctx->tableColIdx + i, ctx->colStyles[sn]));
		}
		ctx->tableColIdx += rep;
	} else if (strcmp(name, "table:table-row") == 0) {
		ctx->curCol = 1; ctx->rowRep = 1;
		if (const char* r = GetXmlAttr(atts, "table:number-rows-repeated")) ctx->rowRep = std::max(1, atoi(r));
	} else if (strcmp(name, "table:table-cell") == 0 || strcmp(name, "table:covered-table-cell") == 0) {
		ctx->valType.clear(); ctx->valStr.clear(); ctx->formulaStr.clear(); ctx->textStr.clear(); ctx->colRep = 1;
		if (const char* vt = GetXmlAttr(atts, "office:value-type")) ctx->valType = vt;
		const char* v = GetXmlAttr(atts, "office:value");
		if (!v) v = GetXmlAttr(atts, "office:boolean-value");
		if (!v) v = GetXmlAttr(atts, "office:string-value");
		if (v) ctx->valStr = v;
		if (const char* f = GetXmlAttr(atts, "table:formula")) ctx->formulaStr = f;
		const char* sn = GetXmlAttr(atts, "table:style-name"); ctx->cellStyleName = sn ? sn : "";
		if (const char* r = GetXmlAttr(atts, "table:number-columns-repeated")) ctx->colRep = std::max(1, atoi(r));
	} else if (strcmp(name, "text:p") == 0) ctx->inTextP = true;
}

static void XMLCALL OdsEnd(void* ud, const char* name) {
	OdsBookParseCtx* ctx = (OdsBookParseCtx*)ud;
	if (strcmp(name, "style:style") == 0) { ctx->curStyleName.clear(); ctx->curStyleFamily.clear(); }
	else if (strcmp(name, "table:table") == 0 && ctx->inTable) {
		ctx->inTable = false; ctx->outSheets->push_back(ctx->curSheet);
	} else if (!ctx->inTable) return;
	else if (strcmp(name, "table:table-row") == 0) ctx->curRow += ctx->rowRep;
	else if (strcmp(name, "table:table-cell") == 0 || strcmp(name, "table:covered-table-cell") == 0) {
		bool hasData = !ctx->formulaStr.empty() || !ctx->valType.empty() || !ctx->textStr.empty();
		bool hasSt = !ctx->cellStyleName.empty() && ctx->cellStyles.count(ctx->cellStyleName);
		int rep = (hasData || hasSt) ? std::min(ctx->colRep, 256) : ctx->colRep;
		for (int k = 0; k < rep && (hasData || hasSt); k++) {
			cell loc(ctx->curCol + k, ctx->curRow);
			if (!ctx->formulaStr.empty()) {
				std::string eq = "=" + OdsFormulaToInternal(ctx->formulaStr);
				try { TryToParseString(eq.c_str(), loc, ctx->curSheet.doc, false); } catch (...) {}
			} else if (ctx->valType == "string" || (ctx->valType.empty() && ctx->valStr.empty())) {
				std::string t = !ctx->textStr.empty() ? ctx->textStr : ctx->valStr;
				if (!t.empty()) ctx->curSheet.doc->NewCell(loc, Value(t.c_str()), NULL);
			} else {
				std::string t = !ctx->valStr.empty() ? ctx->valStr : ctx->textStr;
				if (!t.empty()) { try { TryToParseString(t.c_str(), loc, ctx->curSheet.doc, false); } catch (...) {} }
			}
			if (hasSt) {
				const OdsCellStyleDef& d = ctx->cellStyles[ctx->cellStyleName];
				CellStyle cs; ctx->curSheet.doc->GetCellStyle(loc, cs);
				cs.fLowColor = d.bg; cs.fHighColor = d.fg; cs.fUnderline = d.underline; cs.fAlignment = d.align;
				cs.fTBorderColor = d.tBrd; cs.fBBorderColor = d.bBrd; cs.fLBorderColor = d.lBrd; cs.fRBorderColor = d.rBrd; cs.fBorderColor = d.brdCol;
				font_family ff; font_style fs; be_plain_font->GetFamilyAndStyle(&ff, &fs);
				const char* sty = (d.bold && d.italic) ? "Bold Italic" : (d.bold ? "Bold" : (d.italic ? "Italic" : "Regular"));
				cs.fFont = (int)gFontSizeTable.GetFontID(ff, sty, be_plain_font->Size(), d.fg);
				ctx->curSheet.doc->SetCellStyle(loc, cs);
			}
		}
		ctx->curCol += ctx->colRep;
	} else if (strcmp(name, "text:p") == 0) ctx->inTextP = false;
}

static void XMLCALL OdsChars(void* ud, const char* s, int len) {
	OdsBookParseCtx* ctx = (OdsBookParseCtx*)ud;
	if (ctx->inTextP) ctx->textStr.append(s, len);
}

status_t LoadODSBook(BPositionIO* source, std::vector<AscdSheet>* outSheets) {
	if (!source || !outSheets) return B_BAD_VALUE;
	CZipReader zip;
	if (!zip.Open(source)) return B_BAD_DATA;
	std::vector<unsigned char> xml;
	if (!zip.ReadEntry("content.xml", xml)) return B_BAD_DATA;
	OdsBookParseCtx ctx; ctx.outSheets = outSheets;
	XML_Parser p = XML_ParserCreate(NULL);
	XML_SetUserData(p, &ctx); XML_SetElementHandler(p, OdsStart, OdsEnd); XML_SetCharacterDataHandler(p, OdsChars);
	XML_Status st = XML_Parse(p, (const char*)xml.data(), (int)xml.size(), 1);
	XML_ParserFree(p);
	return (st == XML_STATUS_OK && !outSheets->empty()) ? B_OK : B_BAD_DATA;
}
