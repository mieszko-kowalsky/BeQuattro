#include "DataToolsWindows.h"
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <StringView.h>
#include <TextControl.h>
#include <cstdio>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "DataToolsWindows"

static const uint32 kMsgToggleHeaders = 'tghd';
static const uint32 kMsgSelectAllCols = 'slac';
static const uint32 kMsgClearAllCols = 'clac';
static const uint32 kMsgPreviewChanged = 'prvc';

static BString ColLetter(int col) {
	char buf[8]; int n = 0;
	while (col > 0) { buf[n++] = 'A' + ((col - 1) % 26); col = (col - 1) / 26; }
	BString s; for (int i = n - 1; i >= 0; i--) s << buf[i];
	return s;
}

RemoveDuplicatesWindow::RemoveDuplicatesWindow(BMessenger target, int leftCol, int rightCol,
	const std::vector<BString>& firstRowLabels)
	: BWindow(BRect(200, 180, 500, 440), B_TRANSLATE("Rimuovi duplicati"),
		B_FLOATING_WINDOW_LOOK, B_FLOATING_APP_WINDOW_FEEL,
		B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS),
	fTarget(target), fLeftCol(leftCol), fRightCol(rightCol), fFirstRowLabels(firstRowLabels)
{
	fHasHeadersBox = new BCheckBox("headers", B_TRANSLATE("La prima riga contiene intestazioni"), new BMessage(kMsgToggleHeaders));
	fHasHeadersBox->SetValue(B_CONTROL_ON);
	BGroupView* colsGroup = new BGroupView(B_VERTICAL, 4);
	for (int c = leftCol; c <= rightCol; c++) {
		int idx = c - leftCol;
		BString lbl = ColLetter(c);
		if (idx < (int)fFirstRowLabels.size() && fFirstRowLabels[idx].Length() > 0)
			lbl << " (" << fFirstRowLabels[idx] << ")";
		BCheckBox* cb = new BCheckBox("col", lbl.String(), NULL);
		cb->SetValue(B_CONTROL_ON);
		fColBoxes.push_back(cb);
		colsGroup->GroupLayout()->AddView(cb);
	}
	BButton* selAllBtn = new BButton("all", B_TRANSLATE("Seleziona tutto"), new BMessage(kMsgSelectAllCols));
	BButton* clrAllBtn = new BButton("none", B_TRANSLATE("Deseleziona tutto"), new BMessage(kMsgClearAllCols));
	BButton* okBtn = new BButton("ok", B_TRANSLATE("Rimuovi duplicati"), new BMessage(kMsgRemoveDuplicatesApply));
	okBtn->MakeDefault(true);
	BLayoutBuilder::Group<>(this, B_VERTICAL, 8).SetInsets(12)
		.Add(fHasHeadersBox)
		.Add(new BStringView("lbl", B_TRANSLATE("Colonne da confrontare:")))
		.Add(colsGroup)
		.AddGroup(B_HORIZONTAL, 6).Add(selAllBtn).Add(clrAllBtn).AddGlue().Add(okBtn).End();
}

bool RemoveDuplicatesWindow::QuitRequested() { Hide(); return false; }

void RemoveDuplicatesWindow::MessageReceived(BMessage* msg) {
	switch (msg->what) {
		case kMsgToggleHeaders: {
			bool hdr = fHasHeadersBox->Value() == B_CONTROL_ON;
			for (size_t i = 0; i < fColBoxes.size(); i++) {
				BString lbl = ColLetter(fLeftCol + (int)i);
				if (hdr && i < fFirstRowLabels.size() && fFirstRowLabels[i].Length() > 0)
					lbl << " (" << fFirstRowLabels[i] << ")";
				fColBoxes[i]->SetLabel(lbl.String());
			}
			break;
		}
		case kMsgSelectAllCols:
			for (size_t i = 0; i < fColBoxes.size(); i++) fColBoxes[i]->SetValue(B_CONTROL_ON);
			break;
		case kMsgClearAllCols:
			for (size_t i = 0; i < fColBoxes.size(); i++) fColBoxes[i]->SetValue(B_CONTROL_OFF);
			break;
		case kMsgRemoveDuplicatesApply: {
			BMessage out(kMsgRemoveDuplicatesApply);
			out.AddBool("hasHeaders", fHasHeadersBox->Value() == B_CONTROL_ON);
			for (size_t i = 0; i < fColBoxes.size(); i++)
				if (fColBoxes[i]->Value() == B_CONTROL_ON)
					out.AddInt32("col", fLeftCol + (int32)i);
			fTarget.SendMessage(&out);
			Hide();
			break;
		}
		default: BWindow::MessageReceived(msg);
	}
}

TextToColumnsWindow::TextToColumnsWindow(BMessenger target, const std::vector<BString>& sampleRows)
	: BWindow(BRect(220, 200, 560, 440), B_TRANSLATE("Testo in colonne"),
		B_FLOATING_WINDOW_LOOK, B_FLOATING_APP_WINDOW_FEEL,
		B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS),
	fTarget(target), fSamples(sampleRows)
{
	BPopUpMenu* menu = new BPopUpMenu("delim");
	menu->AddItem(new BMenuItem(B_TRANSLATE("Punto e virgola (;)"), new BMessage(kMsgPreviewChanged)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Virgola (,)"), new BMessage(kMsgPreviewChanged)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Tabulazione"), new BMessage(kMsgPreviewChanged)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Spazio ( )"), new BMessage(kMsgPreviewChanged)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Altro:"), new BMessage(kMsgPreviewChanged)));
	menu->ItemAt(0)->SetMarked(true);
	fDelimField = new BMenuField("delimField", B_TRANSLATE("Separatore:"), menu);
	fCustomDelim = new BTextControl("custom", "", "|", new BMessage(kMsgPreviewChanged));
	fCustomDelim->SetModificationMessage(new BMessage(kMsgPreviewChanged));
	fMergeDelims = new BCheckBox("merge", B_TRANSLATE("Considera separatori consecutivi come uno solo"), new BMessage(kMsgPreviewChanged));
	fPreviewView = new BStringView("preview", "");
	BButton* okBtn = new BButton("ok", B_TRANSLATE("Dividi"), new BMessage(kMsgTextToColumnsApply));
	okBtn->MakeDefault(true);
	BLayoutBuilder::Group<>(this, B_VERTICAL, 8).SetInsets(12)
		.AddGroup(B_HORIZONTAL, 6).Add(fDelimField).Add(fCustomDelim).End()
		.Add(fMergeDelims)
		.Add(new BStringView("plbl", B_TRANSLATE("Anteprima:")))
		.Add(fPreviewView)
		.AddGroup(B_HORIZONTAL, 6).AddGlue().Add(okBtn).End();
	UpdatePreview();
}

bool TextToColumnsWindow::QuitRequested() { Hide(); return false; }

void TextToColumnsWindow::UpdatePreview() {
	int idx = fDelimField->Menu()->IndexOf(fDelimField->Menu()->FindMarked());
	char sep = ';';
	if (idx == 1) sep = ',';
	else if (idx == 2) sep = '\t';
	else if (idx == 3) sep = ' ';
	else if (idx == 4 && fCustomDelim->Text()[0] != '\0') sep = fCustomDelim->Text()[0];
	bool merge = fMergeDelims->Value() == B_CONTROL_ON;

	BString out;
	for (size_t r = 0; r < fSamples.size() && r < 4; r++) {
		if (r > 0) out << "\n";
		const char* s = fSamples[r].String();
		BString tok;
		bool firstCol = true;
		for (size_t i = 0; ; i++) {
			if (s[i] == sep || s[i] == '\0') {
				if (!merge || tok.Length() > 0 || s[i] == '\0') {
					if (!firstCol) out << "  |  ";
					out << "[" << tok << "]";
					firstCol = false;
					tok = "";
				}
				if (s[i] == '\0') break;
			} else tok << s[i];
		}
	}
	fPreviewView->SetText(out.String());
}

void TextToColumnsWindow::MessageReceived(BMessage* msg) {
	switch (msg->what) {
		case kMsgPreviewChanged: UpdatePreview(); break;
		case kMsgTextToColumnsApply: {
			int idx = fDelimField->Menu()->IndexOf(fDelimField->Menu()->FindMarked());
			char sep = ';';
			if (idx == 1) sep = ',';
			else if (idx == 2) sep = '\t';
			else if (idx == 3) sep = ' ';
			else if (idx == 4 && fCustomDelim->Text()[0] != '\0') sep = fCustomDelim->Text()[0];
			BMessage out(kMsgTextToColumnsApply);
			out.AddInt8("sep", (int8)sep);
			out.AddBool("merge", fMergeDelims->Value() == B_CONTROL_ON);
			fTarget.SendMessage(&out);
			Hide();
			break;
		}
		default: BWindow::MessageReceived(msg);
	}
}
