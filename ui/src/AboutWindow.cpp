/*
	AboutWindow.cpp

	Vedi AboutWindow.h.

	Copyright (c) 2026 Andrea Bernardi. Licenza MIT (vedi LICENSE alla
	radice del repository).
*/

#include "AboutWindow.h"

#include "ClickableStringView.h"

#include <AppFileInfo.h>
#include <Application.h>
#include <Bitmap.h>
#include <Button.h>
#include <Catalog.h>
#include <File.h>
#include <Font.h>
#include <fs_attr.h>
#include <GradientLinear.h>
#include <IconUtils.h>
#include <LayoutBuilder.h>
#include <Message.h>
#include <Resources.h>
#include <Roster.h>
#include <SeparatorView.h>
#include <String.h>
#include <StringView.h>
#include <View.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "AboutWindow"

static const uint32 kMsgClose = 'clse';
static const uint32 kMsgOpenLink = 'olnk';
static const uint32 kMsgOpenCoffeeLink = 'ocfl';

static const char* kProjectUrl = "https://github.com/atomozero/Atomo123";
static const char* kCoffeeUrl = "https://buymeacoffee.com/atomozero";

// Stessa identica tavolozza della finestra Informazioni di Brube2000
// (banner blu-ardesia con sfumatura), per coerenza visiva fra le due
// app dello stesso autore.
static const rgb_color kSlate    = { 40, 50, 65, 255 };
static const rgb_color kSlateTop = { 54, 66, 84, 255 };
static const rgb_color kTitleCol = { 245, 245, 245, 255 };
static const rgb_color kSubCol   = { 180, 195, 210, 255 };
static const rgb_color kTileFill = { 90, 155, 213, 255 };


// Rilegge l'icona incorporata dell'app (risorsa BEOS:ICON, vedi
// Atomo123.rdef) e la rasterizza in una BBitmap size x size --
// proprieta' del chiamante (puo' essere NULL se qualcosa fallisce).
static const uint8 kOriginalAtomoIcon[] = {
	0x6E,0x63,0x69,0x66,0x04,0x03,0x2F,0x6F,0xED,0x05,0xFF,0x03,0xFF,0x8A,0x3D,0x05,
	0x00,0x0B,0x02,0x0A,0x32,0x24,0x32,0x24,0xBD,0xE3,0x24,0x4E,0x24,0xC1,0x9C,0x24,
	0xC8,0x68,0x24,0x5C,0x32,0x5C,0xB7,0x17,0x5C,0xBD,0xE3,0x5C,0x4E,0x5C,0xC1,0x9C,
	0x5C,0xC8,0x68,0x4E,0x5C,0xC8,0x68,0x5C,0xC1,0x9C,0x5C,0x32,0x5C,0xBD,0xE3,0x5C,
	0xB7,0x17,0x5C,0x24,0x4E,0x24,0xC8,0x68,0x24,0xC1,0x9C,0x24,0x32,0x24,0xBD,0xE3,
	0x24,0xB7,0x17,0x32,0x24,0xB7,0x17,0x24,0x32,0x24,0x32,0x24,0x32,0x24,0x32,0x24,
	0x02,0x0A,0x30,0x2C,0x30,0x2C,0xBD,0x7D,0x2C,0x4F,0x2C,0xC1,0x9C,0x2C,0xC6,0x9B,
	0x2C,0x53,0x30,0x53,0xB8,0x7E,0x53,0xBD,0x7D,0x53,0x4F,0x53,0xC1,0x9C,0x53,0xC6,
	0x9B,0x4F,0x53,0xC6,0x9B,0x53,0xC1,0x9C,0x53,0x30,0x53,0xBD,0x7D,0x53,0xB8,0x7E,
	0x53,0x2C,0x4F,0x2C,0xC6,0x9B,0x2C,0xC1,0x9C,0x2C,0x30,0x2C,0xBD,0x7D,0x2C,0xB8,
	0x7E,0x30,0x2C,0xB8,0x7E,0x2C,0x30,0x2C,0x30,0x2C,0x30,0x2C,0x30,0x2C,0x02,0x0A,
	0x2F,0x2E,0x2F,0x2E,0xB9,0xE8,0x2E,0x36,0x2E,0xBA,0xD5,0x2E,0xBB,0xFC,0x2E,0x37,
	0x2F,0x37,0xB8,0xC1,0x37,0xB9,0xE8,0x37,0x36,0x37,0xBA,0xD5,0x37,0xBB,0xFC,0x36,
	0x37,0xBB,0xFC,0x37,0xBA,0xD5,0x37,0x2F,0x37,0xB9,0xE8,0x37,0xB8,0xC1,0x37,0x2E,
	0x36,0x2E,0xBB,0xFC,0x2E,0xBA,0xD5,0x2E,0x2F,0x2E,0xB9,0xE8,0x2E,0xB8,0xC1,0x2F,
	0x2E,0xB8,0xC1,0x2E,0x2F,0x2E,0x2F,0x2E,0x2F,0x2E,0x2F,0x2E,0x00,0x02,0x39,0x2C,
	0x39,0x2C,0x39,0x39,0x39,0x53,0x39,0x46,0x39,0x53,0x00,0x02,0x39,0x2C,0x39,0x2C,
	0x39,0x39,0x39,0x53,0x39,0x46,0x39,0x53,0x00,0x02,0x46,0x2C,0x46,0x2C,0x46,0x39,
	0x46,0x53,0x46,0x46,0x46,0x53,0x00,0x02,0x46,0x2C,0x46,0x2C,0x46,0x39,0x46,0x53,
	0x46,0x46,0x46,0x53,0x00,0x02,0x2C,0x39,0x2C,0x39,0x39,0x39,0x53,0x39,0x46,0x39,
	0x53,0x39,0x00,0x02,0x2C,0x39,0x2C,0x39,0x39,0x39,0x53,0x39,0x46,0x39,0x53,0x39,
	0x00,0x02,0x2C,0x46,0x2C,0x46,0x39,0x46,0x53,0x46,0x46,0x46,0x53,0x46,0x00,0x02,
	0x2C,0x46,0x2C,0x46,0x39,0x46,0x53,0x46,0x46,0x46,0x53,0x46,0x0B,0x0A,0x00,0x01,
	0x00,0x00,0x0A,0x01,0x01,0x01,0x00,0x0A,0x02,0x01,0x02,0x00,0x0A,0x03,0x01,0x03,
	0x00,0x0A,0x00,0x01,0x04,0x10,0x01,0x17,0x82,0x00,0x04,0x0A,0x03,0x01,0x05,0x00,
	0x0A,0x00,0x01,0x06,0x10,0x01,0x17,0x82,0x00,0x04,0x0A,0x03,0x01,0x07,0x00,0x0A,
	0x00,0x01,0x08,0x10,0x01,0x17,0x82,0x00,0x04,0x0A,0x03,0x01,0x09,0x00,0x0A,0x00,
	0x01,0x0A,0x10,0x01,0x17,0x82,0x00,0x04
};

class OrigAtomoBadge : public BView {
public:
	OrigAtomoBadge() : BView("origIcon", B_WILL_DRAW), fBmp(new BBitmap(BRect(0, 0, 23, 23), B_RGBA32)) {
		SetExplicitMinSize(BSize(24, 24)); SetExplicitMaxSize(BSize(24, 24));
		if (BIconUtils::GetVectorIcon(kOriginalAtomoIcon, sizeof(kOriginalAtomoIcon), fBmp) != B_OK) { delete fBmp; fBmp = NULL; }
	}
	virtual ~OrigAtomoBadge() { delete fBmp; }
	virtual void Draw(BRect) {
		if (!fBmp) return;
		SetDrawingMode(B_OP_ALPHA); SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		DrawBitmap(fBmp, BPoint(0, 0)); SetDrawingMode(B_OP_OVER);
	}
private: BBitmap* fBmp;
};

static BBitmap* LoadAppIcon(float size)
{
	app_info info;
	if (be_app == NULL || be_app->GetAppInfo(&info) != B_OK)
		return NULL;
	BFile file(&info.ref, B_READ_ONLY);
	if (file.InitCheck() != B_OK)
		return NULL;

	uint8* data = NULL;
	size_t len = 0;
	attr_info ai;
	if (file.GetAttrInfo("BEOS:ICON", &ai) == B_OK && ai.size > 0)
	{
		data = new uint8[ai.size];
		ssize_t n = file.ReadAttr("BEOS:ICON", B_VECTOR_ICON_TYPE, 0, data, ai.size);
		if (n == (ssize_t)ai.size)
			len = ai.size;
		else
		{
			delete[] data;
			data = NULL;
		}
	}

	BResources res(&file);
	const void* rdata = NULL;
	if (data == NULL)
	{
		rdata = res.LoadResource(B_VECTOR_ICON_TYPE, 101, &len);
		if (rdata == NULL || len == 0)
			return NULL;
	}

	const uint8* icon = data != NULL ? data : (const uint8*)rdata;
	BBitmap* bitmap = new BBitmap(BRect(0, 0, size - 1, size - 1), B_RGBA32);
	status_t err = BIconUtils::GetVectorIcon(icon, len, bitmap);
	delete[] data;
	if (err != B_OK)
	{
		delete bitmap;
		return NULL;
	}
	return bitmap;
}

// "Versione X.Y.Z", letta dalla risorsa app_version (Atomo123.rdef)
// cosi' il testo riflette sempre il binario davvero compilato, non un
// numero scritto a mano qui che si disallineerebbe alla prima release
// dimenticata.
static BString AppVersionText()
{
	BString text;
	app_info info;
	version_info vi;
	if (be_app != NULL && be_app->GetAppInfo(&info) == B_OK)
	{
		BFile file(&info.ref, B_READ_ONLY);
		BAppFileInfo appInfo(&file);
		if (appInfo.GetVersionInfo(&vi, B_APP_VERSION_KIND) == B_OK)
		{
			text.SetToFormat(B_TRANSLATE("Versione %" B_PRIu32 ".%" B_PRIu32 ".%" B_PRIu32),
				vi.major, vi.middle, vi.minor);
		}
	}
	if (text.IsEmpty())
		text = B_TRANSLATE("Versione");
	text << B_TRANSLATE("  \xC2\xB7  per Haiku");
	return text;
}

// Il banner in cima: icona dell'app su un riquadro blu arrotondato,
// titolo e versione, su sfondo sfumato -- stesso disegno del banner
// di Brube2000.
class AboutHero : public BView {
public:
	AboutHero(const char* version)
		:
		BView("hero", B_WILL_DRAW),
		fVersion(version),
		fIcon(LoadAppIcon(56))
	{
		SetViewColor(kSlate);
		SetExplicitMinSize(BSize(B_SIZE_UNSET, 104));
		SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, 104));
	}

	virtual ~AboutHero() { delete fIcon; }

	virtual void Draw(BRect)
	{
		BRect b = Bounds();

		BGradientLinear grad(BPoint(0, b.top), BPoint(0, b.bottom));
		grad.AddColor(kSlateTop, 0.0);
		grad.AddColor(kSlate, 255.0);
		FillRect(b, grad);

		float tileSize = 72;
		BRect tile(24, (b.Height() - tileSize) / 2, 24 + tileSize,
			(b.Height() - tileSize) / 2 + tileSize);
		SetHighColor(kTileFill);
		FillRoundRect(tile, 12, 12);
		if (fIcon != NULL)
		{
			SetDrawingMode(B_OP_ALPHA);
			SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
			float ix = tile.left + (tile.Width() - fIcon->Bounds().Width()) / 2;
			float iy = tile.top + (tile.Height() - fIcon->Bounds().Height()) / 2;
			DrawBitmap(fIcon, BPoint(ix, iy));
			SetDrawingMode(B_OP_OVER);
		}

		float tx = tile.right + 18;
		BFont title(be_bold_font);
		title.SetSize(24);
		SetFont(&title);
		SetHighColor(kTitleCol);
		DrawString("BeQuattro", BPoint(tx, b.Height() / 2 - 2));

		BFont sub(be_plain_font);
		sub.SetSize(12);
		SetFont(&sub);
		SetHighColor(kSubCol);
		DrawString(fVersion.String(), BPoint(tx, b.Height() / 2 + 20));
	}

private:
	BString fVersion;
	BBitmap* fIcon;
};


AboutWindow::AboutWindow()
	:
	BWindow(BRect(0, 0, 460, 320), B_TRANSLATE("Informazioni su BeQuattro"), B_TITLED_WINDOW,
		B_NOT_RESIZABLE | B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS)
{
	AboutHero* hero = new AboutHero(AppVersionText().String());

	BStringView* tagline = new BStringView("tagline",
		B_TRANSLATE("Foglio di calcolo nativo per Haiku."));

	BStringView* features = new BStringView("features",
		B_TRANSLATE("Formule e funzioni \xC2\xB7 import/export XLSX/XLSM/ODS/CSV/XLS \xC2\xB7 "
			"grafici e tabelle pivot \xC2\xB7 piu' fogli"));
	BFont small(be_plain_font);
	small.SetSize(be_plain_font->Size() - 1);
	features->SetFont(&small);
	features->SetHighColor(tint_color(ui_color(B_PANEL_TEXT_COLOR), 0.7));

	BStringView* author = new BStringView("author", B_TRANSLATE("Fork di Atomo123 · autore originale: Andrea Bernardi"));
	BFont bold(be_bold_font);
	author->SetFont(&bold);

	ClickableStringView* link = new ClickableStringView("link", kProjectUrl);
	link->SetClickMessage(new BMessage(kMsgOpenLink));

	// Stesso link "Buy Me A Coffee" gia' presente nel README, stesso
	// meccanismo click-per-aprire del link al progetto sopra.
	ClickableStringView* coffeeLink = new ClickableStringView("coffeeLink",
		B_TRANSLATE("Offrimi un caffe' \xE2\x98\x95"));
	coffeeLink->SetClickMessage(new BMessage(kMsgOpenCoffeeLink));

	BStringView* thanks = new BStringView("thanks",
		B_TRANSLATE("Icone vettoriali: set HVIF (hvif-store.art, MIT/DSL) e icone procedurali BeQuattro (MIT)."));
	thanks->SetFont(&small);
	thanks->SetHighColor(tint_color(ui_color(B_PANEL_TEXT_COLOR), 0.7));

	BStringView* license = new BStringView("license",
		B_TRANSLATE("Codice nuovo su licenza MIT \xC2\xB7 motore derivato da Sum-It "
			"(BSD, Hekkelman Programmatuur)."));
	license->SetFont(&small);
	license->SetHighColor(tint_color(ui_color(B_PANEL_TEXT_COLOR), 0.6));

	BButton* ok = new BButton("ok", B_TRANSLATE("OK"), new BMessage(kMsgClose));
	ok->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(hero)
		.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
			.SetInsets(B_USE_WINDOW_INSETS)
			.Add(tagline)
			.Add(features)
			.AddStrut(B_USE_SMALL_SPACING)
			.AddGroup(B_HORIZONTAL, 6).Add(new OrigAtomoBadge()).Add(author).AddGlue().End()
			.Add(link)
			.Add(coffeeLink)
			.AddStrut(B_USE_SMALL_SPACING)
			.Add(thanks)
			.Add(license)
			.AddStrut(B_USE_DEFAULT_SPACING)
			.Add(new BSeparatorView(B_HORIZONTAL))
			.AddGroup(B_HORIZONTAL, 0)
				.AddGlue()
				.Add(ok)
			.End()
		.End();

	// Invio diretto dalla tastiera oltre che dal pulsante: Esc chiude
	// come OK, stesso principio gia' usato dalle altre finestre di
	// utilita' di questo progetto (es. GoToWindow).
	AddShortcut(B_ESCAPE, 0, new BMessage(kMsgClose));
	CenterOnScreen();
}

void AboutWindow::MessageReceived(BMessage* message)
{
	switch (message->what)
	{
		case kMsgClose:
			Quit();
			break;

		case kMsgOpenLink:
		{
			const char* arg = kProjectUrl;
			be_roster->Launch("application/x-vnd.Be.URL.https", 1, const_cast<char**>(&arg));
			break;
		}

		case kMsgOpenCoffeeLink:
		{
			const char* arg = kCoffeeUrl;
			be_roster->Launch("application/x-vnd.Be.URL.https", 1, const_cast<char**>(&arg));
			break;
		}

		default:
			BWindow::MessageReceived(message);
	}
}
