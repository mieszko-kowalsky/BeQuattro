#ifndef PDF_EXPORT_H
#define PDF_EXPORT_H

#include <GraphicsDefs.h>
#include <String.h>
#include <vector>

struct PdfCell {
	BString text;
	rgb_color bg;
	rgb_color fg;
	bool bold;
	bool italic;
	char align;
	int tBrd, bBrd, lBrd, rBrd;
	rgb_color brdCol;
};

struct PdfSheetData {
	BString title;
	std::vector<float> colWidths;
	std::vector<float> rowHeights;
	std::vector<std::vector<PdfCell> > rows;
	bool showGrid;
	bool landscape;
};

bool ExportSheetToVectorPdf(const char* filePath, const PdfSheetData& sheet);

#endif
