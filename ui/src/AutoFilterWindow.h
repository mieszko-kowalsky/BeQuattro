#ifndef AUTO_FILTER_WINDOW_H
#define AUTO_FILTER_WINDOW_H

#include <Messenger.h>
#include <String.h>
#include <Window.h>
#include <vector>

static const uint32 kMsgAutoFilterApply = 'afap';
static const uint32 kMsgAutoFilterSort = 'afsr';
static const uint32 kMsgAutoFilterClearAll = 'afca';

class BCheckBox;
class BListView;
class BMenuField;
class BTextControl;

class AutoFilterWindow : public BWindow {
public:
	AutoFilterWindow(BMessenger target, int col, const std::vector<BString>& values,
		const std::vector<bool>& visibleFlags, const std::vector<int>& counts = std::vector<int>(),
		int savedOp = 0, const char* savedVal = "", int savedSortDir = 0);
	virtual void MessageReceived(BMessage* msg);
	virtual bool QuitRequested();
private:
	void RebuildList();
	void ApplyConditionFilter();
	BMessenger fTarget;
	int fCol;
	std::vector<BString> fAllValues;
	std::vector<int> fCounts;
	std::vector<bool> fChecked;
	BMenuField* fCondOpField;
	BTextControl* fFilterInput;
	int32 fCondOp;
	BCheckBox* fSelectAllBox;
	BListView* fListView;
};

#endif
