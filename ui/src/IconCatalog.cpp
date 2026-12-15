/*
	IconCatalog.cpp

	Vedi IconCatalog.h.

	Copyright (c) 2026 Andrea Bernardi. Licenza MIT (vedi LICENSE alla
	radice del repository).
*/

#include "IconCatalog.h"

#include <cstring>

#include <Bitmap.h>
#include <IconUtils.h>
#include <InterfaceDefs.h>
#include <Rect.h>
#include <View.h>

namespace {
	const int kIconSize = 16;

	void AdaptBitmapToTheme(BBitmap* bitmap)
	{
		if (!bitmap) return;
		rgb_color bg = ui_color(B_PANEL_BACKGROUND_COLOR);
		if (bg.Brightness() >= 128) return;
		rgb_color fg = ui_color(B_PANEL_TEXT_COLOR);
		uint8* bits = (uint8*)bitmap->Bits();
		int32 stride = bitmap->BytesPerRow();
		int w = bitmap->Bounds().IntegerWidth() + 1, h = bitmap->Bounds().IntegerHeight() + 1;
		for (int y = 0; y < h; y++) {
			uint8* row = bits + y * stride;
			for (int x = 0; x < w; x++) {
				uint8* p = row + x * 4;
				if (p[3] == 0) continue;
				uint8 mx = p[0] > p[1] ? (p[0] > p[2] ? p[0] : p[2]) : (p[1] > p[2] ? p[1] : p[2]);
				uint8 mn = p[0] < p[1] ? (p[0] < p[2] ? p[0] : p[2]) : (p[1] < p[2] ? p[1] : p[2]);
				if ((mx - mn) < 40 && mx < 115) {
					p[0] = fg.blue;
					p[1] = fg.green;
					p[2] = fg.red;
				}
			}
		}
	}
}

static void DrawSigmaIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
	v->FillRect(BRect(3, 2, 13, 3.5f)); v->FillRect(BRect(3, 12.5f, 13, 14));
	v->FillRect(BRect(11.5f, 2, 13, 4.5f)); v->FillRect(BRect(11.5f, 11.5f, 13, 14));
	BPoint p1[4] = {BPoint(3,2), BPoint(5,2), BPoint(9.5f,8), BPoint(7.5f,8)}; v->FillPolygon(p1, 4);
	BPoint p2[4] = {BPoint(7.5f,8), BPoint(9.5f,8), BPoint(5,14), BPoint(3,14)}; v->FillPolygon(p2, 4);
}
static void DrawPivotGridIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY);
	v->SetHighColor(52, 115, 205); v->FillRect(BRect(2, 2, 14, 5)); v->FillRect(BRect(2, 2, 5, 14));
	v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
	v->FillRect(BRect(6, 7, 13, 8.5f)); v->FillRect(BRect(6, 10.5f, 11, 12));
	v->SetHighColor(40, 165, 85); BPoint ar[3] = {BPoint(11, 10), BPoint(15, 12.5f), BPoint(11, 15)}; v->FillPolygon(ar, 3);
}
static void DrawCommentBubbleIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(245, 195, 45); v->FillRect(BRect(2, 2, 14, 11));
	BPoint tail[3] = {BPoint(4, 11), BPoint(8, 11), BPoint(4, 14.5f)}; v->FillPolygon(tail, 3);
	v->SetHighColor(60, 50, 20); v->FillRect(BRect(4, 4.5f, 12, 5.8f)); v->FillRect(BRect(4, 7.5f, 10, 8.8f));
}
static void DrawInsertRowGridIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
	v->FillRect(BRect(2, 2, 14, 3)); v->FillRect(BRect(2, 13, 14, 14));
	v->FillRect(BRect(2, 2, 3, 14)); v->FillRect(BRect(13, 2, 14, 14));
	v->SetHighColor(40, 175, 85); v->FillRect(BRect(3, 6.5f, 13, 9.5f));
}
static void DrawInsertColGridIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
	v->FillRect(BRect(2, 2, 14, 3)); v->FillRect(BRect(2, 13, 14, 14));
	v->FillRect(BRect(2, 2, 3, 14)); v->FillRect(BRect(13, 2, 14, 14));
	v->SetHighColor(40, 175, 85); v->FillRect(BRect(6.5f, 3, 9.5f, 13));
}
static void DrawMergeGridIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
	v->FillRect(BRect(1, 3, 15, 4.2f)); v->FillRect(BRect(1, 11.8f, 15, 13));
	v->FillRect(BRect(1, 3, 2.2f, 13)); v->FillRect(BRect(13.8f, 3, 15, 13));
	v->SetHighColor(45, 120, 215);
	BPoint l[3] = {BPoint(7, 8), BPoint(4, 5.5f), BPoint(4, 10.5f)}; v->FillPolygon(l, 3);
	BPoint r[3] = {BPoint(9, 8), BPoint(12, 5.5f), BPoint(12, 10.5f)}; v->FillPolygon(r, 3);
}
static void DrawCondBarsIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY);
	v->SetHighColor(220, 65, 55); v->FillRect(BRect(2, 2, 14, 4.8f));
	v->SetHighColor(235, 185, 35); v->FillRect(BRect(2, 6.6f, 11, 9.4f));
	v->SetHighColor(45, 175, 85); v->FillRect(BRect(2, 11.2f, 8, 14));
}
static void DrawCoinCurrencyIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(235, 175, 25);
	v->FillEllipse(BPoint(8, 8), 6.5f, 6.5f);
	v->SetHighColor(70, 45, 0); v->FillRect(BRect(7.3f, 3.5f, 8.7f, 12.5f));
	v->FillRect(BRect(5.5f, 5, 10.5f, 6.3f)); v->FillRect(BRect(5.5f, 9.7f, 10.5f, 11));
}

BBitmap* IconCatalog::Render(const IconData& icon, int size)
{
	if (&icon == &kIconAutoSum) return RenderCustom(DrawSigmaIcon, size);
	if (&icon == &kIconTable) return RenderCustom(DrawPivotGridIcon, size);
	if (&icon == &kIconComment) return RenderCustom(DrawCommentBubbleIcon, size);
	if (&icon == &kIconInsertRow) return RenderCustom(DrawInsertRowGridIcon, size);
	if (&icon == &kIconInsertCol) return RenderCustom(DrawInsertColGridIcon, size);
	if (&icon == &kIconMerge) return RenderCustom(DrawMergeGridIcon, size);
	if (&icon == &kIconCondFormat) return RenderCustom(DrawCondBarsIcon, size);
	if (&icon == &kIconCurrency) return RenderCustom(DrawCoinCurrencyIcon, size);
	if (size < 8) size = kIconSize;
	if (icon.customDraw != NULL)
		return RenderCustom(icon.customDraw, size);
	BBitmap* bitmap = new BBitmap(BRect(0, 0, size - 1, size - 1), B_RGBA32);
	if (BIconUtils::GetVectorIcon(icon.bytes, icon.length, bitmap) != B_OK)
	{
		delete bitmap;
		return NULL;
	}
	AdaptBitmapToTheme(bitmap);
	return bitmap;
}

// Estratta da MainWindow.cpp (era un RenderCustomIcon file-locale usato
// solo dai pittogrammi della toolbar): stessa identica implementazione,
// ora riusabile anche da ChartWindow per le icone del tipo di grafico
// (vedi il commento in IconCatalog.h sul perche').
BBitmap* IconCatalog::RenderCustom(void (*draw)(BView*), int size)
{
	const int kSize = (size >= 8) ? size : 16;
	const int kSuper = 4;
	const int kBigSize = kSize * kSuper;

	BBitmap* big = new BBitmap(BRect(0, 0, kBigSize - 1, kBigSize - 1),
		B_RGBA32, true);
	if (!big || big->InitCheck() != B_OK) {
		delete big;
		return NULL;
	}
	uint8* bigBits = (uint8*)big->Bits();
	if (!bigBits) {
		delete big;
		return NULL;
	}
	memset(bigBits, 0, big->BitsLength());

	BView* painter = new BView(big->Bounds(), "customIconBig",
		B_FOLLOW_NONE, B_SUBPIXEL_PRECISE);
	if (!painter) {
		delete big;
		return NULL;
	}
	big->AddChild(painter);
	if (big->Lock()) {
		painter->SetScale(kSuper * (kSize / 16.0f));
		draw(painter);
		painter->Sync();
		big->Unlock();
	}
	big->RemoveChild(painter);
	delete painter;

	BBitmap* bitmap = new BBitmap(BRect(0, 0, kSize - 1, kSize - 1),
		B_RGBA32, true);
	if (!bitmap || bitmap->InitCheck() != B_OK) {
		delete big;
		delete bitmap;
		return NULL;
	}
	uint8* bits = (uint8*)bitmap->Bits();
	if (!bits) {
		delete big;
		delete bitmap;
		return NULL;
	}
	int32 bigStride = big->BytesPerRow();
	int32 stride = bitmap->BytesPerRow();
	// Media pesata sull'alpha (non una semplice media RGB): un pixel
	// completamente trasparente nel blocco 4x4 non deve schiarire il
	// colore del pittogramma, solo abbassarne la copertura (l'alpha
	// del pixel risultante) -- altrimenti i bordi vengono grigiastri
	// invece che di un nero pieno che sfuma verso il trasparente.
	for (int y = 0; y < kSize; y++)
	{
		for (int x = 0; x < kSize; x++)
		{
			uint32 sumB = 0, sumG = 0, sumR = 0, sumA = 0;
			for (int sy = 0; sy < kSuper; sy++)
			{
				const uint8* row = bigBits
					+ (y * kSuper + sy) * bigStride + (x * kSuper) * 4;
				for (int sx = 0; sx < kSuper; sx++)
				{
					const uint8* p = row + sx * 4;
					uint8 a = p[3];
					sumB += p[0] * a;
					sumG += p[1] * a;
					sumR += p[2] * a;
					sumA += a;
				}
			}
			uint8* out = bits + y * stride + x * 4;
			if (sumA > 0)
			{
				out[0] = (uint8)(sumB / sumA);
				out[1] = (uint8)(sumG / sumA);
				out[2] = (uint8)(sumR / sumA);
			}
			else
				out[0] = out[1] = out[2] = 0;
			out[3] = (uint8)(sumA / (kSuper * kSuper));
		}
	}
	delete big;
	AdaptBitmapToTheme(bitmap);
	return bitmap;
}
