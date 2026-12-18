#ifndef TEMPLATE_WINDOW_H
#define TEMPLATE_WINDOW_H

#include <Messenger.h>
#include <Window.h>

static const uint32 kMsgCreateFromTemplate = 'crtp';

class BListView;
class BTextView;

class TemplateWindow : public BWindow {
public:
	TemplateWindow(BMessenger target);
	virtual void MessageReceived(BMessage* msg);
private:
	void UpdatePreview();
	BMessenger fTarget;
	BListView* fList;
	BTextView* fDescView;
};

#endif
