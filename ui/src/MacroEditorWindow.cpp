#include "MacroEditorWindow.h"
#include <Button.h>
#include <Catalog.h>
#include <Font.h>
#include <InterfaceDefs.h>
#include <LayoutBuilder.h>
#include <MessageFilter.h>
#include <ScrollView.h>
#include <StringView.h>
#include <TextView.h>
#include <cctype>
#include <cstring>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MacroEditorWindow"

static const uint32 kMsgInsertSample = 'isvb';
static const uint32 kMsgSaveLocal = 'slvb';
static const uint32 kMsgRunLocal = 'rlvb';
static const uint32 kMsgRehighlight = 'rhvb';

static const char* kDefaultMacroTemplate =
	"Sub Przyklad()\n"
	"    ' Przykladowe makro VBA dla BeQuattro / BeQuattro\n"
	"    Dim i As Integer\n"
	"    For i = 1 To 5\n"
	"        Cells(i, 1).Value = i * 10\n"
	"    Next i\n"
	"    Range(\"B1\").Value = \"Gotowe!\"\n"
	"End Sub\n";

class VbaHighlightFilter : public BMessageFilter {
public:
	VbaHighlightFilter(MacroEditorWindow* w) : BMessageFilter(B_KEY_DOWN), fW(w) {}
	virtual filter_result Filter(BMessage*, BHandler**) {
		fW->PostMessage(kMsgRehighlight);
		return B_DISPATCH_MESSAGE;
	}
private: MacroEditorWindow* fW;
};

static bool IsVbaKeyword(const char* w, int len) {
	static const char* kKw[] = {
		"Sub", "End", "Function", "Dim", "As", "Integer", "Long", "Double", "String", "Boolean",
		"For", "To", "Step", "Next", "If", "Then", "Else", "ElseIf", "While", "Wend",
		"Do", "Loop", "Until", "Set", "Call", "Private", "Public", "Exit", "And", "Or", "Not", "True", "False"
	};
	for (size_t i = 0; i < sizeof(kKw)/sizeof(kKw[0]); i++)
		if ((int)strlen(kKw[i]) == len && strncasecmp(kKw[i], w, len) == 0) return true;
	return false;
}

static bool IsVbaObject(const char* w, int len) {
	static const char* kObj[] = { "Range", "Cells", "Value", "ActiveSheet", "Worksheets", "MsgBox" };
	for (size_t i = 0; i < sizeof(kObj)/sizeof(kObj[0]); i++)
		if ((int)strlen(kObj[i]) == len && strncasecmp(kObj[i], w, len) == 0) return true;
	return false;
}

void MacroEditorWindow::HighlightSyntax() {
	if (fHighlighting || !fEditor) return;
	fHighlighting = true;
	const char* t = fEditor->Text();
	int32 len = fEditor->TextLength();
	rgb_color bg = ui_color(B_DOCUMENT_BACKGROUND_COLOR);
	bool dark = (bg.red + bg.green + bg.blue) < 380;
	rgb_color cBase = dark ? rgb_color{235, 235, 235, 255} : rgb_color{25, 25, 25, 255};
	rgb_color cKw   = dark ? rgb_color{100, 175, 255, 255} : rgb_color{0, 70, 195, 255};
	rgb_color cObj  = dark ? rgb_color{80, 210, 195, 255}  : rgb_color{0, 125, 115, 255};
	rgb_color cStr  = dark ? rgb_color{245, 165, 95, 255}  : rgb_color{175, 65, 15, 255};
	rgb_color cCom  = dark ? rgb_color{115, 195, 115, 255} : rgb_color{35, 125, 45, 255};
	rgb_color cNum  = dark ? rgb_color{215, 155, 245, 255} : rgb_color{130, 40, 165, 255};

	fEditor->SetFontAndColor(0, len, be_fixed_font, B_FONT_ALL, &cBase);
	for (int32 i = 0; i < len; ) {
		if (t[i] == '\'') {
			int32 e = i; while (e < len && t[e] != '\n') e++;
			fEditor->SetFontAndColor(i, e, be_fixed_font, B_FONT_ALL, &cCom); i = e;
		} else if (t[i] == '"') {
			int32 e = i + 1; while (e < len && t[e] != '"' && t[e] != '\n') e++;
			if (e < len && t[e] == '"') e++;
			fEditor->SetFontAndColor(i, e, be_fixed_font, B_FONT_ALL, &cStr); i = e;
		} else if (isalpha((unsigned char)t[i]) || t[i] == '_') {
			int32 e = i; while (e < len && (isalnum((unsigned char)t[e]) || t[e] == '_')) e++;
			if (IsVbaKeyword(t + i, e - i)) fEditor->SetFontAndColor(i, e, be_fixed_font, B_FONT_ALL, &cKw);
			else if (IsVbaObject(t + i, e - i)) fEditor->SetFontAndColor(i, e, be_fixed_font, B_FONT_ALL, &cObj);
			i = e;
		} else if (isdigit((unsigned char)t[i])) {
			int32 e = i; while (e < len && (isdigit((unsigned char)t[e]) || t[e] == '.')) e++;
			fEditor->SetFontAndColor(i, e, be_fixed_font, B_FONT_ALL, &cNum); i = e;
		} else i++;
	}
	fHighlighting = false;
}

MacroEditorWindow::MacroEditorWindow(BMessenger target)
	: BWindow(BRect(160, 140, 720, 520), B_TRANSLATE("Editor macro VBA"),
		B_TITLED_WINDOW, B_ASYNCHRONOUS_CONTROLS), fTarget(target), fHighlighting(false)
{
	fEditor = new BTextView("vbaEditor");
	fEditor->SetStylable(true);
	fEditor->AddFilter(new VbaHighlightFilter(this));
	BScrollView* scroll = new BScrollView("vbaScroll", fEditor, 0, true, true);
	BButton* sampleBtn = new BButton("sample", B_TRANSLATE("Inserisci esempio"), new BMessage(kMsgInsertSample));
	BButton* saveBtn = new BButton("save", B_TRANSLATE("Salva"), new BMessage(kMsgSaveLocal));
	BButton* runBtn = new BButton("run", B_TRANSLATE("Esegui"), new BMessage(kMsgRunLocal));
	runBtn->MakeDefault(true);
	BLayoutBuilder::Group<>(this, B_VERTICAL, 8).SetInsets(10)
		.Add(new BStringView("hint", B_TRANSLATE("Codice VBA (Sub ... End Sub):")))
		.Add(scroll).AddGroup(B_HORIZONTAL, 6).Add(sampleBtn).AddGlue().Add(saveBtn).Add(runBtn).End();
}

void MacroEditorWindow::SetSource(const char* sourceText) {
	fEditor->SetText((sourceText && sourceText[0]) ? sourceText : kDefaultMacroTemplate);
	HighlightSyntax();
}
bool MacroEditorWindow::QuitRequested() { Hide(); return false; }
void MacroEditorWindow::MessageReceived(BMessage* msg) {
	switch (msg->what) {
		case kMsgRehighlight: HighlightSyntax(); break;
		case kMsgInsertSample: SetSource(kDefaultMacroTemplate); break;
		case kMsgSaveLocal: { BMessage o(kMsgSaveVbaSource); o.AddString("source", fEditor->Text()); fTarget.SendMessage(&o); break; }
		case kMsgRunLocal: { BMessage o(kMsgRunVbaSource); o.AddString("source", fEditor->Text()); fTarget.SendMessage(&o); break; }
		default: BWindow::MessageReceived(msg);
	}
}
