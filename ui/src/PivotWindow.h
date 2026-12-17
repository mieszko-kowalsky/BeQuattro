#ifndef PIVOT_WINDOW_H
#define PIVOT_WINDOW_H

#include <vector>
#include <Messenger.h>
#include <String.h>
#include <Window.h>

const uint32 kMsgPivotRequest = 'pvrq';
const uint32 kMsgPivotDetectColumns = 'pvdc';
const uint32 kMsgPivotColumnsInfo   = 'pvci';
const uint32 kMsgPivotPickSourceReq = 'pvps';
const uint32 kMsgPivotPickedSource  = 'pvpd';
const uint32 kMsgPivotPickDestReq   = 'pvds';
const uint32 kMsgPivotPickedDest    = 'pvdd';

class BButton;
class BCheckBox;
class BListView;
class BMenuField;
class BTextControl;

class PivotWindow : public BWindow {
public:
	PivotWindow(BMessenger target);
	void SetInitialRanges(const char* sourceRange, const char* destCell);
	virtual void MessageReceived(BMessage* message);
	virtual bool QuitRequested();
private:
	void RebuildColumnPickers(BMessage* colInfo);
	void ClearColumnPickers();
	void RequestDetectColumns();
	void RefreshMeasureList();

	BTextControl* fSourceField;
	BCheckBox* fNewSheetCheck;
	BTextControl* fDestField;
	BMenuField* fAggField;
	BMenuField* fValField;
	BButton* fDetectButton;
	BMessenger fTarget;
	BMenuField* fColumnFieldMenu;
	BListView* fMeasureList;

	struct AddedMeasure { int32 col; int32 agg; BString label; BString aggName; };
	std::vector<AddedMeasure> fAddedMeasures;
};

#endif
