#ifndef MACRO_EDITOR_WINDOW_H
#define MACRO_EDITOR_WINDOW_H

#include <Messenger.h>
#include <String.h>
#include <Window.h>

static const uint32 kMsgSaveVbaSource = 'svvb';
static const uint32 kMsgRunVbaSource = 'rnvb';

class BTextView;

class MacroEditorWindow : public BWindow {
public:
	MacroEditorWindow(BMessenger target);
	virtual void MessageReceived(BMessage* message);
	virtual bool QuitRequested();
	void SetSource(const char* sourceText);
	void HighlightSyntax();
private:
	BMessenger fTarget;
	BTextView* fEditor;
	bool fHighlighting;
};

#endif
