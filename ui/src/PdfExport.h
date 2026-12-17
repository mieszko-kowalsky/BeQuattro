#ifndef PDF_EXPORT_H
#define PDF_EXPORT_H

#include <GraphicsDefs.h>
#include <String.h>
#include <vector>

struct PdfCell {
	BString text;
	rgb_color bg, fg;
	bool bold, italic;
	char align;
	int tBrd, bBrd, lBrd, rBrd;
	rgb_color brdCol;
	int rowSpan, colSpan;
	bool skip;
	PdfCell() : bg{255,255,255,255}, fg{0,0,0,255}, bold(false), italic(false), align(1),
		tBrd(0), bBrd(0), lBrd(0), rBrd(0), brdCol{0,0,0,255}, rowSpan(1), colSpan(1), skip(false) {}
};

struct PdfSheetData {
	BString title, sheetName, headerText, footerText;
	int titleRowStart, titleRowEnd;
	std::vector<float> colWidths, rowHeights;
	std::vector<std::vector<PdfCell> > rows;
	bool showGrid, landscape;
	PdfSheetData() : titleRowStart(-1), titleRowEnd(-1), showGrid(true), landscape(false) {}
};

bool ExportSheetToVectorPdf(const char* filePath, const PdfSheetData& sheet);

#endif
