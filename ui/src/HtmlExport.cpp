#include "HtmlExport.h"
#include <cstdio>

static BString EscapeHtml(const BString& s)
{
	BString out;
	for (int32 i = 0; i < s.Length(); i++) {
		char c = s.ByteAt(i);
		if (c == '&') out << "&amp;";
		else if (c == '<') out << "&lt;";
		else if (c == '>') out << "&gt;";
		else if (c == '"') out << "&quot;";
		else if (c == '\n') out << "<br/>";
		else out << c;
	}
	return out;
}

bool ExportWorkbookToHtml(const char* path, const BString& docTitle, const std::vector<HtmlSheet>& sheets)
{
	FILE* f = fopen(path, "wb");
	if (!f) return false;
	BString title = docTitle.Length() > 0 ? EscapeHtml(docTitle) : BString("BeQuattro");
	fprintf(f, "<!DOCTYPE html>\n<html lang=\"pl\">\n<head>\n<meta charset=\"utf-8\">\n<title>%s</title>\n<style>\n"
		"body{font-family:sans-serif;margin:20px;background:#f7f8fa;color:#1b1f23;}\n"
		".tabs{margin-bottom:12px;display:flex;gap:6px;flex-wrap:wrap;}\n"
		".tab{padding:6px 14px;border:1px solid #c5cdd6;background:#e8edf3;cursor:pointer;border-radius:4px 4px 0 0;font-weight:bold;}\n"
		".tab.active{background:#fff;border-bottom-color:#fff;color:#1a5fb4;}\n"
		"table{border-collapse:collapse;background:#fff;box-shadow:0 1px 4px rgba(0,0,0,.08);}\n"
		"td{padding:4px 7px;font-size:13px;white-space:pre-wrap;vertical-align:middle;}\n"
		"table.grid td{border:1px solid #dcdcdc;}\n"
		".charts{margin-top:18px;display:flex;flex-wrap:wrap;gap:16px;}\n"
		".chart-card{background:#fff;border:1px solid #d0d7de;border-radius:6px;padding:8px;box-shadow:0 1px 3px rgba(0,0,0,.06);}\n"
		"</style>\n</head>\n<body>\n", title.String());

	if (sheets.size() > 1) {
		fprintf(f, "<div class=\"tabs\">\n");
		for (size_t i = 0; i < sheets.size(); i++) {
			BString sn = EscapeHtml(sheets[i].name);
			fprintf(f, "<button class=\"tab%s\" onclick=\"showSh(%zu)\">%s</button>\n",
				i == 0 ? " active" : "", i, sn.String());
		}
		fprintf(f, "</div>\n");
	}

	for (size_t s = 0; s < sheets.size(); s++) {
		const HtmlSheet& sh = sheets[s];
		fprintf(f, "<div id=\"sh_%zu\" class=\"pane\" style=\"display:%s\">\n<table class=\"%s\">\n",
			s, s == 0 ? "block" : "none", sh.showGrid ? "grid" : "");
		if (!sh.colWidths.empty()) {
			fprintf(f, "<colgroup>");
			for (size_t c = 0; c < sh.colWidths.size(); c++)
				fprintf(f, "<col style=\"width:%.0fpx\">", sh.colWidths[c]);
			fprintf(f, "</colgroup>\n");
		}
		for (size_t r = 0; r < sh.rows.size(); r++) {
			fprintf(f, "<tr>");
			for (size_t c = 0; c < sh.rows[r].size(); c++) {
				const HtmlCell& cell = sh.rows[r][c];
				if (cell.skip) continue;
				char sty[512];
				const char* al = (cell.align == 2) ? "center" : (cell.align == 3 ? "right" : "left");
				int pos = snprintf(sty, sizeof(sty), "background:#%02x%02x%02x;color:#%02x%02x%02x;text-align:%s;",
					cell.bg.red, cell.bg.green, cell.bg.blue, cell.fg.red, cell.fg.green, cell.fg.blue, al);
				if (cell.bold) pos += snprintf(sty + pos, sizeof(sty) - pos, "font-weight:bold;");
				if (cell.italic) pos += snprintf(sty + pos, sizeof(sty) - pos, "font-style:italic;");
				if (cell.underline) pos += snprintf(sty + pos, sizeof(sty) - pos, "text-decoration:underline;");
				char bc[16]; snprintf(bc, sizeof(bc), "#%02x%02x%02x", cell.brdCol.red, cell.brdCol.green, cell.brdCol.blue);
				if (cell.tBrd > 0) pos += snprintf(sty + pos, sizeof(sty) - pos, "border-top:%dpx solid %s;", cell.tBrd, bc);
				if (cell.bBrd > 0) pos += snprintf(sty + pos, sizeof(sty) - pos, "border-bottom:%dpx solid %s;", cell.bBrd, bc);
				if (cell.lBrd > 0) pos += snprintf(sty + pos, sizeof(sty) - pos, "border-left:%dpx solid %s;", cell.lBrd, bc);
				if (cell.rBrd > 0) pos += snprintf(sty + pos, sizeof(sty) - pos, "border-right:%dpx solid %s;", cell.rBrd, bc);
				fprintf(f, "<td");
				if (cell.rowSpan > 1) fprintf(f, " rowspan=\"%d\"", cell.rowSpan);
				if (cell.colSpan > 1) fprintf(f, " colspan=\"%d\"", cell.colSpan);
				BString txt = EscapeHtml(cell.text);
				fprintf(f, " style=\"%s\">%s</td>", sty, txt.Length() > 0 ? txt.String() : "&nbsp;");
			}
			fprintf(f, "</tr>\n");
		}
		fprintf(f, "</table>\n");
		if (!sh.charts.empty()) {
			fprintf(f, "<div class=\"charts\">\n");
			for (size_t ci = 0; ci < sh.charts.size(); ci++) {
				BString ct = EscapeHtml(sh.charts[ci].title);
				fprintf(f, "<div class=\"chart-card\"><img alt=\"%s\" src=\"data:image/png;base64,%s\"/></div>\n",
					ct.String(), sh.charts[ci].pngBase64.String());
			}
			fprintf(f, "</div>\n");
		}
		fprintf(f, "</div>\n");
	}
	if (sheets.size() > 1) {
		fprintf(f, "<script>function showSh(n){document.querySelectorAll('.pane').forEach((e,i)=>e.style.display=i===n?'block':'none');"
			"document.querySelectorAll('.tab').forEach((e,i)=>e.classList.toggle('active',i===n));}</script>\n");
	}
	fprintf(f, "</body>\n</html>\n");
	fclose(f);
	return true;
}
