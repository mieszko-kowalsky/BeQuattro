#include <String.h>
#ifndef FUNCTION_WIZARD_WINDOW_H
#define FUNCTION_WIZARD_WINDOW_H

#include <Messenger.h>
#include <Window.h>

static const uint32 kMsgInsertFunctionFormula = 'inff';
static const uint32 kMsgWizardRangePickRequest = 'fwrp';
static const uint32 kMsgWizardRangePicked = 'fwrd';

class BButton;
class BListView;
class BMenuField;
class BStringView;
class BTextControl;

class FunctionWizardWindow : public BWindow {
public:
	FunctionWizardWindow(BMessenger target, const char* defaultRange = NULL);
	virtual void Show();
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
	BButton* fPickBtn;
	bool fPicking;
	BString fDefaultRange;
};

#endif
