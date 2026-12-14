#ifndef DATA_TOOLS_WINDOWS_H
#define DATA_TOOLS_WINDOWS_H

#include <Messenger.h>
#include <String.h>
#include <Window.h>
#include <vector>

class BCheckBox;
class BGroupLayout;
class BMenuField;
class BStringView;
class BTextControl;

static const uint32 kMsgRemoveDuplicatesApply = 'rmdp';
static const uint32 kMsgTextToColumnsApply = 'txtc';

class RemoveDuplicatesWindow : public BWindow {
public:
	RemoveDuplicatesWindow(BMessenger target, int leftCol, int rightCol,
		const std::vector<BString>& firstRowLabels);
	virtual void MessageReceived(BMessage* message);
	virtual bool QuitRequested();
private:
	BMessenger fTarget;
	int fLeftCol;
	int fRightCol;
	std::vector<BString> fFirstRowLabels;
	BCheckBox* fHasHeadersBox;
	std::vector<BCheckBox*> fColBoxes;
};

class TextToColumnsWindow : public BWindow {
public:
	TextToColumnsWindow(BMessenger target, const std::vector<BString>& sampleRows);
	virtual void MessageReceived(BMessage* message);
	virtual bool QuitRequested();
private:
	void UpdatePreview();
	BMessenger fTarget;
	std::vector<BString> fSamples;
	BMenuField* fDelimField;
	BTextControl* fCustomDelim;
	BCheckBox* fMergeDelims;
	BStringView* fPreviewView;
};

#endif
