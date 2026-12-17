#ifndef HTML_EXPORT_H
#define HTML_EXPORT_H

#include <GraphicsDefs.h>
#include <String.h>
#include <vector>

struct HtmlCell {
	BString text;
	rgb_color bg;
	rgb_color fg;
	bool bold;
	bool italic;
	bool underline;
	char align;
	int tBrd, bBrd, lBrd, rBrd;
	rgb_color brdCol;
	int rowSpan;
	int colSpan;
	bool skip;
	HtmlCell() : bg{255,255,255,255}, fg{0,0,0,255}, bold(false), italic(false), underline(false),
		align(1), tBrd(0), bBrd(0), lBrd(0), rBrd(0), brdCol{0,0,0,255}, rowSpan(1), colSpan(1), skip(false) {}
};

struct HtmlChartImg {
	BString title;
	BString pngBase64;
};

struct HtmlSheet {
	BString name;
	bool showGrid;
	std::vector<float> colWidths;
	std::vector<std::vector<HtmlCell> > rows;
	std::vector<HtmlChartImg> charts;
};

bool ExportWorkbookToHtml(const char* path, const BString& docTitle, const std::vector<HtmlSheet>& sheets);

#endif
