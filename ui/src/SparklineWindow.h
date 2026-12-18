#ifndef SPARKLINE_WINDOW_H
#define SPARKLINE_WINDOW_H

#include <Messenger.h>
#include <String.h>
#include <Window.h>

static const uint32 kMsgInsertSparkline = 'insp';
static const uint32 kMsgSparklinePickReq = 'sppr';
static const uint32 kMsgSparklinePicked  = 'sppd';

class BButton;
class BCheckBox;
class BMenuField;
class BTextControl;

class SparklineWindow : public BWindow {
public:
	SparklineWindow(BMessenger target, const char* defaultDataRange, const char* defaultDestRange);
	virtual void MessageReceived(BMessage* msg);
private:
	BMessenger fTarget;
	BTextControl* fDataField;
	BTextControl* fDestField;
	BButton* fPickDataBtn;
	BButton* fPickDestBtn;
	BMenuField* fTypeField;
	BMenuField* fColorField;
	BCheckBox* fMarkersBox;
	int fPickTarget;
};

#endif
