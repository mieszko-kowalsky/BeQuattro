#ifndef CSV_IMPORT_WINDOW_H
#define CSV_IMPORT_WINDOW_H

#include <Messenger.h>
#include <String.h>
#include <Window.h>
#include <string>
#include <vector>

static const uint32 kMsgCsvImportCommit = 'csvc';

class BCheckBox;
class BMenuField;
class BTextControl;
class CsvPreviewGridView;

class CsvImportWindow : public BWindow {
public:
	CsvImportWindow(BMessenger target);
	void LoadRawData(const char* rawBytes, size_t len, const char* sourceTitle, bool isClipboardPaste);
	virtual void MessageReceived(BMessage* msg);
	virtual bool QuitRequested();
private:
	void ParseAndRefreshPreview();
	BMessenger fTarget;
	std::string fRawBytes;
	BString fSourceTitle;
	bool fIsClipboardPaste;
	BMenuField* fEncodingField;
	BMenuField* fSepField;
	BTextControl* fCustomSepField;
	BMenuField* fQuoteField;
	BTextControl* fStartRowField;
	BCheckBox* fMergeSepBox;
	BCheckBox* fDetectNumbersBox;
	BCheckBox* fFirstRowHeaderBox;
	BCheckBox* fAutoFitColsBox;
	CsvPreviewGridView* fPreviewGrid;
	std::vector<std::vector<BString> > fParsedRows;
};

#endif
