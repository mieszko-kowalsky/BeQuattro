#include "MacroEditorWindow.h"
#include <Button.h>
#include <Catalog.h>
#include <Font.h>
#include <LayoutBuilder.h>
#include <ScrollView.h>
#include <StringView.h>
#include <TextView.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MacroEditorWindow"

static const uint32 kMsgInsertSample = 'isvb';
static const uint32 kMsgSaveLocal = 'slvb';
static const uint32 kMsgRunLocal = 'rlvb';

static const char* kDefaultMacroTemplate =
	"Sub Przyklad()\n"
	"    ' Przykladowe makro VBA dla BeQuatro / Atomo123\n"
	"    Dim i As Integer\n"
	"    For i = 1 To 5\n"
	"        Cells(i, 1).Value = i * 10\n"
	"    Next i\n"
	"    Range(\"B1\").Value = \"Gotowe!\"\n"
	"End Sub\n";

MacroEditorWindow::MacroEditorWindow(BMessenger target)
	: BWindow(BRect(160, 140, 720, 520), B_TRANSLATE("Editor macro VBA"),
		B_TITLED_WINDOW, B_ASYNCHRONOUS_CONTROLS), fTarget(target)
{
	fEditor = new BTextView("vbaEditor");
	fEditor->SetFontAndColor(be_fixed_font);
	fEditor->SetStylable(false);
	BScrollView* scroll = new BScrollView("vbaScroll", fEditor, 0, true, true);

	BButton* sampleBtn = new BButton("sample", B_TRANSLATE("Inserisci esempio"), new BMessage(kMsgInsertSample));
	BButton* saveBtn = new BButton("save", B_TRANSLATE("Salva"), new BMessage(kMsgSaveLocal));
	BButton* runBtn = new BButton("run", B_TRANSLATE("Esegui"), new BMessage(kMsgRunLocal));
	runBtn->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 8).SetInsets(10)
		.Add(new BStringView("hint", B_TRANSLATE("Codice VBA (Sub ... End Sub):")))
		.Add(scroll)
		.AddGroup(B_HORIZONTAL, 6).Add(sampleBtn).AddGlue().Add(saveBtn).Add(runBtn).End();
}

void MacroEditorWindow::SetSource(const char* sourceText) {
	fEditor->SetText((sourceText && sourceText[0]) ? sourceText : kDefaultMacroTemplate);
}

bool MacroEditorWindow::QuitRequested() { Hide(); return false; }

void MacroEditorWindow::MessageReceived(BMessage* msg) {
	switch (msg->what) {
		case kMsgInsertSample: fEditor->SetText(kDefaultMacroTemplate); break;
		case kMsgSaveLocal: {
			BMessage out(kMsgSaveVbaSource); out.AddString("source", fEditor->Text());
			fTarget.SendMessage(&out); break;
		}
		case kMsgRunLocal: {
			BMessage out(kMsgRunVbaSource); out.AddString("source", fEditor->Text());
			fTarget.SendMessage(&out); break;
		}
		default: BWindow::MessageReceived(msg);
	}
}
