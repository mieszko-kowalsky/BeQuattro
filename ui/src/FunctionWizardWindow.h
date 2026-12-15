#ifndef FUNCTION_WIZARD_WINDOW_H
#define FUNCTION_WIZARD_WINDOW_H

#include <Messenger.h>
#include <Window.h>

static const uint32 kMsgInsertFunctionFormula = 'inff';

class BListView;
class BMenuField;
class BStringView;
class BTextControl;

class FunctionWizardWindow : public BWindow {
public:
	FunctionWizardWindow(BMessenger target);
	virtual void MessageReceived(BMessage* message);
	virtual bool QuitRequested();
private:
	void RebuildList();
	void UpdateSelectionDetails();
	BMessenger fTarget;
	BTextControl* fSearchBox;
	BMenuField* fCategoryField;
	BListView* fFuncList;
	BStringView* fSignatureView;
	BStringView* fDescView;
	BTextControl* fArgsBox;
};

#endif
