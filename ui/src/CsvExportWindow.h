#ifndef CSV_EXPORT_WINDOW_H
#define CSV_EXPORT_WINDOW_H

#include <Messenger.h>
#include <Window.h>

static const uint32 kMsgCsvExportStart = 'cvxs';

class BCheckBox;
class BMenuField;
class BTextControl;

class CsvExportWindow : public BWindow {
public:
	CsvExportWindow(BMessenger target, bool hasSelection);
	virtual void MessageReceived(BMessage* msg);
	virtual bool QuitRequested();
private:
	BMessenger fTarget;
	BMenuField* fEncodingField;
	BMenuField* fSepField;
	BTextControl* fCustomSepField;
	BMenuField* fQuoteField;
	BCheckBox* fVisibleOnlyBox;
	BCheckBox* fSelectionOnlyBox;
};

#endif
