#ifndef TEMPLATE_WINDOW_H
#define TEMPLATE_WINDOW_H

#include <Messenger.h>
#include <Path.h>
#include <String.h>
#include <Window.h>
#include <vector>

static const uint32 kMsgCreateFromTemplate = 'crtp';
static const uint32 kMsgCreateFromUserTemplate = 'crut';
static const uint32 kMsgSaveCurrentAsTemplate = 'svtp';

class BButton;
class BFilePanel;
class BListView;
class BTabView;
class WrapLabelView;

class TemplateWindow : public BWindow {
public:
	TemplateWindow(BMessenger target);
	virtual ~TemplateWindow();
	virtual void MessageReceived(BMessage* msg);
	void ReloadUserTemplates();
private:
	void UpdatePreview();
	BPath UserTemplatesDir() const;
	BMessenger fTarget;
	BTabView* fTabs;
	BListView* fBuiltInList;
	BListView* fUserList;
	WrapLabelView* fDescView;
	BButton* fRemoveBtn;
	BFilePanel* fAddPanel;
	std::vector<BString> fUserPaths;
};

#endif
