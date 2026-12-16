#ifndef FORMAT_CELLS_WINDOW_H
#define FORMAT_CELLS_WINDOW_H

#include <Messenger.h>
#include <Window.h>
#include "CellStyle.h"

static const uint32 kMsgFormatCellsApply = 'fcpl';

class BCheckBox;
class BMenuField;
class BStringView;
class BTextControl;

class FormatCellsWindow : public BWindow {
public:
	FormatCellsWindow(BMessenger target, int initialTab = 0);
	void LoadFromStyle(const CellStyle& cs, double sampleVal);
	void SelectTab(int tab);
	virtual void MessageReceived(BMessage* msg);
	virtual bool QuitRequested();
private:
	void UpdatePreview();
	BMessenger fTarget;
	double fSampleVal;
	BMenuField* fCatField;
	BTextControl* fDecimalsField;
	BCheckBox* fThousandsBox;
	BStringView* fPreviewLabel;
	BMenuField* fHAlignField;
	BMenuField* fVAlignField;
	BCheckBox* fWrapBox;
	BMenuField* fFontField;
	BMenuField* fSizeField;
	BCheckBox* fBoldBox;
	BCheckBox* fItalicBox;
	BCheckBox* fUnderlineBox;
	BCheckBox* fTopBox;
	BCheckBox* fBottomBox;
	BCheckBox* fLeftBox;
	BCheckBox* fRightBox;
	BMenuField* fThickField;
	BCheckBox* fLockedBox;
	rgb_color fTextColor;
	rgb_color fBgColor;
	rgb_color fBorderColor;
};

#endif
