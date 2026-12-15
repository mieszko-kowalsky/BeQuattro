#ifndef MULTI_SORT_WINDOW_H
#define MULTI_SORT_WINDOW_H

#include <Messenger.h>
#include <String.h>
#include <Window.h>
#include <vector>

static const uint32 kMsgMultiSortApply = 'msap';

class BCheckBox;
class BMenuField;

class MultiSortWindow : public BWindow {
public:
	MultiSortWindow(BMessenger target, int firstCol, const std::vector<BString>& colLabels);
	virtual void MessageReceived(BMessage* msg);
	virtual bool QuitRequested();
private:
	BMessenger fTarget;
	int fFirstCol;
	BCheckBox* fHasHeadersBox;
	BMenuField* fColField[3];
	BMenuField* fOrderField[3];
};

#endif
