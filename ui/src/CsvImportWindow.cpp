#include "CsvImportWindow.h"
#include <Box.h>
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <Font.h>
#include <GridView.h>
#include <GroupView.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <ScrollView.h>
#include <StringView.h>
#include <TextControl.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "CsvImportWindow"

static const uint32 kMsgCsvOptionChanged = 'csop';
static const uint32 kMsgCsvDoImport = 'csim';

// Konwersja CP1250 / ISO-8859-2 / CP1252 -> UTF-8 (pelne polskie ogonki)
static void AppendUtf8(std::string& out, uint32 cp) {
	if (cp < 0x80) out.push_back((char)cp);
	else if (cp < 0x800) { out.push_back((char)(0xC0 | (cp >> 6))); out.push_back((char)(0x80 | (cp & 0x3F))); }
	else { out.push_back((char)(0xE0 | (cp >> 12))); out.push_back((char)(0x80 | ((cp >> 6) & 0x3F))); out.push_back((char)(0x80 | (cp & 0x3F))); }
}

static std::string DecodeToUtf8(const std::string& raw, int encMode) {
	size_t start = (raw.size() >= 3 && (uint8)raw[0] == 0xEF && (uint8)raw[1] == 0xBB && (uint8)raw[2] == 0xBF) ? 3 : 0;
	if (encMode == 0) return raw.substr(start); // UTF-8
	static const uint16 kCp1250[128] = {
		0x20AC,0,0x201A,0,0x201E,0x2026,0x2020,0x2021,0,0x2030,0x0160,0x2039,0x015A,0x0164,0x017D,0x0179,
		0,0x2018,0x2019,0x201C,0x201D,0x2022,0x2013,0x2014,0,0x2122,0x0161,0x203A,0x015B,0x0165,0x017E,0x017A,
		0x00A0,0x02C7,0x02D8,0x0141,0x00A4,0x0104,0x00A6,0x00A7,0x00A8,0x00A9,0x015E,0x00AB,0x00AC,0x00AD,0x00AE,0x017B,
		0x00B0,0x00B1,0x02DB,0x0142,0x00B4,0x00B5,0x00B6,0x00B7,0x00B8,0x0105,0x015F,0x00BB,0x013D,0x02DD,0x013E,0x017C,
		0x0154,0x00C1,0x00C2,0x0102,0x00C4,0x0139,0x0106,0x00C7,0x010C,0x00C9,0x0118,0x00CB,0x011A,0x00CD,0x00CE,0x010E,
		0x0110,0x0143,0x0147,0x00D3,0x00D4,0x0150,0x00D6,0x00D7,0x0158,0x016E,0x00DA,0x0170,0x00DC,0x00DD,0x0162,0x00DF,
		0x0155,0x00E1,0x00E2,0x0103,0x00E4,0x013A,0x0107,0x00E7,0x010D,0x00E9,0x0119,0x00EB,0x011B,0x00ED,0x00EE,0x010F,
		0x0111,0x0144,0x0148,0x00F3,0x00F4,0x0151,0x00F6,0x00F7,0x0159,0x016F,0x00FA,0x0171,0x00FC,0x00FD,0x0163,0x02D9
	};
	static const uint16 kIso2[96] = {
		0x00A0,0x0104,0x02D8,0x0141,0x00A4,0x013D,0x015A,0x00A7,0x00A8,0x0160,0x015E,0x0164,0x0179,0x00AD,0x017D,0x017B,
		0x00B0,0x0105,0x02DB,0x0142,0x00B4,0x013E,0x015B,0x02C7,0x00B8,0x0161,0x015F,0x0165,0x017A,0x02DD,0x017E,0x017C,
		0x0154,0x00C1,0x00C2,0x0102,0x00C4,0x0139,0x0106,0x00C7,0x010C,0x00C9,0x0118,0x00CB,0x011A,0x00CD,0x00CE,0x010E,
		0x0110,0x0143,0x0147,0x00D3,0x00D4,0x0150,0x00D6,0x00D7,0x0158,0x016E,0x00DA,0x0170,0x00DC,0x00DD,0x0162,0x00DF,
		0x0155,0x00E1,0x00E2,0x0103,0x00E4,0x013A,0x0107,0x00E7,0x010D,0x00E9,0x0119,0x00EB,0x011B,0x00ED,0x00EE,0x010F,
		0x0111,0x0144,0x0148,0x00F3,0x00F4,0x0151,0x00F6,0x00F7,0x0159,0x016F,0x00FA,0x0171,0x00FC,0x00FD,0x0163,0x02D9
	};
	std::string out; out.reserve(raw.size() * 2);
	for (size_t i = start; i < raw.size(); i++) {
		uint8 b = (uint8)raw[i];
		if (b < 0x80) out.push_back((char)b);
		else if (encMode == 1) AppendUtf8(out, kCp1250[b - 0x80] ? kCp1250[b - 0x80] : b);
		else if (encMode == 2 && b >= 0xA0) AppendUtf8(out, kIso2[b - 0xA0]);
		else AppendUtf8(out, b);
	}
	return out;
}

class CsvPreviewGridView : public BView {
public:
	CsvPreviewGridView() : BView("csvPrev", B_WILL_DRAW) { SetViewColor(255, 255, 255); }
	void SetRows(const std::vector<std::vector<BString> >& rows) {
		fRows = rows;
		size_t cols = 1;
		for (size_t i = 0; i < rows.size(); i++) cols = std::max(cols, rows[i].size());
		ResizeTo(std::max(640.0f, (float)cols * 110.0f), std::max(180.0f, (float)(rows.size() + 1) * 20.0f));
		Invalidate();
	}
	virtual void Draw(BRect) {
		BRect b = Bounds();
		SetHighColor(255, 255, 255); FillRect(b);
		size_t cols = 1;
		for (size_t i = 0; i < fRows.size(); i++) cols = std::max(cols, fRows[i].size());
		SetHighColor(232, 235, 240); FillRect(BRect(0, 0, b.right, 19));
		SetHighColor(0, 0, 0); SetFont(be_bold_font);
		for (size_t c = 0; c < cols; c++) {
			char cn[8]; int n = (int)c + 1, k = 0; char tmp[8];
			while (n > 0) { tmp[k++] = 'A' + (n - 1) % 26; n = (n - 1) / 26; }
			for (int j = 0; j < k; j++) cn[j] = tmp[k - 1 - j];
			cn[k] = 0;
			DrawString(cn, BPoint(c * 110 + 6, 15));
		}
		SetFont(be_plain_font);
		for (size_t r = 0; r < fRows.size(); r++) {
			float y = (r + 1) * 20;
			SetHighColor(225, 225, 225); StrokeLine(BPoint(0, y), BPoint(b.right, y));
			SetHighColor(20, 20, 20);
			for (size_t c = 0; c < fRows[r].size(); c++) {
				BString s(fRows[r][c]); be_plain_font->TruncateString(&s, B_TRUNCATE_END, 100);
				DrawString(s.String(), BPoint(c * 110 + 6, y + 15));
			}
		}
		SetHighColor(225, 225, 225);
		for (size_t c = 1; c <= cols; c++) StrokeLine(BPoint(c * 110, 0), BPoint(c * 110, b.bottom));
	}
private: std::vector<std::vector<BString> > fRows;
};

CsvImportWindow::CsvImportWindow(BMessenger target)
	: BWindow(BRect(110, 90, 910, 590), B_TRANSLATE("Importazione testo / CSV"),
		B_TITLED_WINDOW, B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS), fTarget(target), fIsClipboardPaste(false)
{
	BPopUpMenu* encM = new BPopUpMenu("enc");
	const char* encs[] = { "UTF-8", "Windows-1250 (Europa Środkowa)", "ISO-8859-2 (Latin-2)", "Windows-1252" };
	for (int i = 0; i < 4; i++) encM->AddItem(new BMenuItem(encs[i], new BMessage(kMsgCsvOptionChanged)));
	encM->ItemAt(0)->SetMarked(true); fEncodingField = new BMenuField("enc", B_TRANSLATE("Codifica:"), encM);

	BPopUpMenu* sepM = new BPopUpMenu("sep");
	const char* seps[] = { B_TRANSLATE("Automatico"), B_TRANSLATE("Punto e virgola (;)"), B_TRANSLATE("Virgola (,)"), B_TRANSLATE("Tabulazione (Tab)"), B_TRANSLATE("Spazio"), B_TRANSLATE("Personalizzato") };
	for (int i = 0; i < 6; i++) sepM->AddItem(new BMenuItem(seps[i], new BMessage(kMsgCsvOptionChanged)));
	sepM->ItemAt(0)->SetMarked(true); fSepField = new BMenuField("sep", B_TRANSLATE("Separatore:"), sepM);
	fCustomSepField = new BTextControl("csep", "", "|", new BMessage(kMsgCsvOptionChanged));
	fCustomSepField->SetModificationMessage(new BMessage(kMsgCsvOptionChanged));
	fCustomSepField->SetExplicitMaxSize(BSize(34, B_SIZE_UNSET));

	BPopUpMenu* qtM = new BPopUpMenu("qt");
	const char* qts[] = { "\"", "'", B_TRANSLATE("Nessuno") };
	for (int i = 0; i < 3; i++) qtM->AddItem(new BMenuItem(qts[i], new BMessage(kMsgCsvOptionChanged)));
	qtM->ItemAt(0)->SetMarked(true); fQuoteField = new BMenuField("qt", B_TRANSLATE("Delimitatore testo:"), qtM);

	fStartRowField = new BTextControl("srow", B_TRANSLATE("Dalla riga:"), "1", new BMessage(kMsgCsvOptionChanged));
	fStartRowField->SetModificationMessage(new BMessage(kMsgCsvOptionChanged));
	fMergeSepBox = new BCheckBox("msep", B_TRANSLATE("Unisci separatori consecutivi"), new BMessage(kMsgCsvOptionChanged));
	fDetectNumbersBox = new BCheckBox("dnum", B_TRANSLATE("Rileva numeri e date"), new BMessage(kMsgCsvOptionChanged));
	fDetectNumbersBox->SetValue(B_CONTROL_ON);
	fFirstRowHeaderBox = new BCheckBox("fhdr", B_TRANSLATE("Prima riga come intestazione"), NULL);
	fFirstRowHeaderBox->SetValue(B_CONTROL_ON);
	fAutoFitColsBox = new BCheckBox("afit", B_TRANSLATE("Adatta larghezza colonne"), NULL);
	fAutoFitColsBox->SetValue(B_CONTROL_ON);

	BGridView* leftGrid = new BGridView(8, 5);
	BLayoutBuilder::Grid<>(leftGrid)
		.Add(fEncodingField->CreateLabelLayoutItem(), 0, 0)
		.Add(fEncodingField->CreateMenuBarLayoutItem(), 1, 0, 2, 1)
		.Add(fSepField->CreateLabelLayoutItem(), 0, 1)
		.Add(fSepField->CreateMenuBarLayoutItem(), 1, 1)
		.Add(fCustomSepField, 2, 1)
		.Add(fQuoteField->CreateLabelLayoutItem(), 0, 2)
		.Add(fQuoteField->CreateMenuBarLayoutItem(), 1, 2)
		.Add(fStartRowField->CreateLabelLayoutItem(), 0, 3)
		.Add(fStartRowField->CreateTextViewLayoutItem(), 1, 3);

	BBox* leftBox = new BBox("leftCsvBox");
	leftBox->SetLabel(B_TRANSLATE("Formato file"));
	BLayoutBuilder::Group<>(leftBox, B_VERTICAL, 4)
		.SetInsets(10, leftBox->TopBorderOffset() + 8, 10, 10)
		.Add(leftGrid);

	BBox* rightBox = new BBox("rightCsvBox");
	rightBox->SetLabel(B_TRANSLATE("Opzioni"));
	BLayoutBuilder::Group<>(rightBox, B_VERTICAL, 6)
		.SetInsets(10, rightBox->TopBorderOffset() + 8, 10, 10)
		.Add(fFirstRowHeaderBox)
		.Add(fAutoFitColsBox)
		.Add(fDetectNumbersBox)
		.Add(fMergeSepBox)
		.AddGlue();

	fPreviewGrid = new CsvPreviewGridView();
	BScrollView* prevScroll = new BScrollView("prevScroll", fPreviewGrid, 0, false, true);
	prevScroll->SetExplicitMinSize(BSize(760, 220));

	BButton* cancelBtn = new BButton("cnl", B_TRANSLATE("Annulla"), new BMessage(B_QUIT_REQUESTED));
	BButton* impBtn = new BButton("imp", B_TRANSLATE("Importa"), new BMessage(kMsgCsvDoImport));
	impBtn->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 8).SetInsets(10)
		.AddGroup(B_HORIZONTAL, 10).Add(leftBox).Add(rightBox, 1.0f).End()
		.Add(new BStringView("lblP", B_TRANSLATE("Anteprima dati (prime 20 righe):")))
		.Add(prevScroll, 1.0f)
		.AddGroup(B_HORIZONTAL, 8).AddGlue().Add(cancelBtn).Add(impBtn).End();
}

void CsvImportWindow::LoadRawData(const char* rawBytes, size_t len, const char* sourceTitle, bool isClipboardPaste) {
	fRawBytes.assign(rawBytes ? rawBytes : "", len);
	fSourceTitle = sourceTitle ? sourceTitle : "Import.csv";
	fIsClipboardPaste = isClipboardPaste;
	BString t(B_TRANSLATE("Importazione testo / CSV")); t << " — " << fSourceTitle; SetTitle(t.String());
	ParseAndRefreshPreview();
}

void CsvImportWindow::ParseAndRefreshPreview() {
	fParsedRows.clear();
	int enc = fEncodingField->Menu()->IndexOf(fEncodingField->Menu()->FindMarked());
	std::string txt = DecodeToUtf8(fRawBytes, enc);

	int sepIdx = fSepField->Menu()->IndexOf(fSepField->Menu()->FindMarked());
	char sep = ';';
	if (sepIdx == 0) {
		size_t sc = 0, cm = 0, tb = 0;
		for (size_t i = 0; i < txt.size() && i < 4096; i++) {
			if (txt[i] == ';') sc++; else if (txt[i] == ',') cm++; else if (txt[i] == '\t') tb++;
		}
		sep = (tb >= sc && tb >= cm && tb > 0) ? '\t' : (sc >= cm ? ';' : ',');
	} else if (sepIdx == 2) sep = ',';
	else if (sepIdx == 3) sep = '\t';
	else if (sepIdx == 4) sep = ' ';
	else if (sepIdx == 5 && fCustomSepField->Text()[0]) sep = fCustomSepField->Text()[0];

	int qtIdx = fQuoteField->Menu()->IndexOf(fQuoteField->Menu()->FindMarked());
	char quote = (qtIdx == 0) ? '"' : (qtIdx == 1 ? '\'' : '\0');
	int startRow = std::max(1, atoi(fStartRowField->Text()));
	bool mergeSep = fMergeSepBox->Value() == B_CONTROL_ON;

	std::vector<BString> curRow; BString curCell; bool inQuote = false; int lineNo = 1;
	for (size_t i = 0; i <= txt.size(); i++) {
		char ch = (i < txt.size()) ? txt[i] : '\n';
		if (ch == '\r') continue;
		if (quote && ch == quote) {
			if (inQuote && i + 1 < txt.size() && txt[i + 1] == quote) { curCell << quote; i++; }
			else inQuote = !inQuote;
		} else if (!inQuote && ch == sep) {
			if (!mergeSep || curCell.Length() > 0) { curRow.push_back(curCell); curCell = ""; }
		} else if (!inQuote && ch == '\n') {
			if (curCell.Length() > 0 || !curRow.empty()) {
				curRow.push_back(curCell);
				if (lineNo >= startRow) fParsedRows.push_back(curRow);
				curRow.clear(); curCell = "";
			}
			lineNo++;
		} else curCell << ch;
	}
	std::vector<std::vector<BString> > sub(fParsedRows.begin(), fParsedRows.begin() + std::min((size_t)20, fParsedRows.size()));
	fPreviewGrid->SetRows(sub);
}

bool CsvImportWindow::QuitRequested() { Hide(); return false; }

void CsvImportWindow::MessageReceived(BMessage* m) {
	if (m->what == kMsgCsvOptionChanged) { ParseAndRefreshPreview(); return; }
	if (m->what == kMsgCsvDoImport) {
		Hide();
		ParseAndRefreshPreview();
		BMessage out(kMsgCsvImportCommit);
		out.AddString("title", fSourceTitle);
		out.AddBool("clipboard", fIsClipboardPaste);
		out.AddBool("detectNumbers", fDetectNumbersBox->Value() == B_CONTROL_ON);
		out.AddBool("firstRowHeader", fFirstRowHeaderBox->Value() == B_CONTROL_ON);
		out.AddBool("autoFitCols", fAutoFitColsBox->Value() == B_CONTROL_ON);
		out.AddInt32("rowCount", (int32)fParsedRows.size());
		for (size_t r = 0; r < fParsedRows.size(); r++) {
			out.AddInt32("colCount", (int32)fParsedRows[r].size());
			for (size_t c = 0; c < fParsedRows[r].size(); c++) out.AddString("cell", fParsedRows[r][c]);
		}
		fTarget.SendMessage(&out);
		Quit();
		return;
	}
	BWindow::MessageReceived(m);
}
