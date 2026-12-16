#ifndef FILL_SERIES_WINDOW_H
#define FILL_SERIES_WINDOW_H

#include <Window.h>
#include <Messenger.h>
#include <String.h>

const uint32 kMsgFillSeriesApply = 'flsa';
const uint32 kMsgFillSeriesPickReq = 'fspr';
const uint32 kMsgFillSeriesPicked = 'fspd';

class BMenuField;
class BTextControl;

class FillSeriesWindow : public BWindow {
public:
	FillSeriesWindow(BMessenger target, const char* initialRange, const char* initialStart, bool defaultRows);
	virtual void MessageReceived(BMessage* message);
private:
	BMessenger fTarget;
	BMenuField* fDirField;
	BMenuField* fTypeField;
	BTextControl* fRangeCtrl;
	BTextControl* fStartCtrl;
	BTextControl* fStepCtrl;
	BTextControl* fStopCtrl;
	int fSelectedDir;
	int fSelectedType;
};

#endif
