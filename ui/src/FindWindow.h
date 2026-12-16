#ifndef FIND_WINDOW_H
#define FIND_WINDOW_H

#include <Messenger.h>
#include <String.h>
#include <Window.h>
#include <vector>

const uint32 kMsgFindNext = 'fndn';
const uint32 kMsgFindAll = 'fnda';
const uint32 kMsgFindResults = 'fndr';
const uint32 kMsgFindJumpTo = 'fjmp';
const uint32 kMsgReplaceCurrent = 'rplc';
const uint32 kMsgReplaceAll = 'rpla';

class BCheckBox;
class BListView;
class BStringView;
class BTabView;
class BTextControl;

class FindWindow : public BWindow {
public:
	FindWindow(BMessenger target);
	void SelectTab(int tab);
	virtual void MessageReceived(BMessage* message);
	virtual bool QuitRequested();

private:
	void SendSearchMessage(uint32 what);
	void JumpToCurrentResult();
	BMessenger fTarget;
	BTabView* fTabView;
	BTextControl* fFindSearchField;
	BTextControl* fRepSearchField;
	BTextControl* fReplaceField;
	BCheckBox* fMatchCaseBox;
	BCheckBox* fWholeCellBox;
	BCheckBox* fFindAllSheetsBox;
	BCheckBox* fRepAllSheetsBox;
	BListView* fResultsList;
	BStringView* fCountLabel;
	std::vector<int32> fResultSheets;
	std::vector<BString> fResultAddrs;
};

#endif
