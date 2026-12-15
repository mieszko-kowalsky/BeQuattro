#ifndef SUBTOTALS_WINDOW_H
#define SUBTOTALS_WINDOW_H

#include <Messenger.h>
#include <String.h>
#include <Window.h>
#include <vector>

static const uint32 kMsgSubtotalsApply = 'sbap';
static const uint32 kMsgSubtotalsRemove = 'sbrm';

class BMenuField;

class SubtotalsWindow : public BWindow {
public:
	SubtotalsWindow(BMessenger target, int firstCol, const std::vector<BString>& colLabels, int defaultGroupIdx = 0);
	virtual void MessageReceived(BMessage* msg);
	virtual bool QuitRequested();
private:
	BMessenger fTarget;
	int fFirstCol;
	BMenuField* fGroupField;
	BMenuField* fFuncField;
	BMenuField* fTargetColField;
};

#endif
