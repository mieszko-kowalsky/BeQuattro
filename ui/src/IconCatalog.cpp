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

extern void DrawSheetSigma(BView* v);
extern void DrawSheetPivot(BView* v);
extern void DrawSheetInsertRow(BView* v);
extern void DrawSheetInsertCol(BView* v);
extern void DrawSheetMerge(BView* v);
extern void DrawSheetComment(BView* v);
extern void DrawSheetCondFormat(BView* v);
static void DrawCoinCurrencyIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(235,175,25); v->FillEllipse(BPoint(8,8),6.5f,6.5f); v->SetHighColor(70,45,0); v->FillRect(BRect(7.3f,3.5f,8.7f,12.5f)); v->FillRect(BRect(5.5f,5,10.5f,6.3f)); v->FillRect(BRect(5.5f,9.7f,10.5f,11)); }
static void DrawFreezeGridIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(195,222,252); v->FillRect(BRect(2,2,14,5.5f)); v->FillRect(BRect(2,2,5.5f,14)); v->SetHighColor(35,105,205); v->FillRect(BRect(2,5.2f,14,6.6f)); v->FillRect(BRect(5.2f,2,6.6f,14)); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR)); v->FillRect(BRect(2,2,14,2.8f)); v->FillRect(BRect(2,13.2f,14,14)); v->FillRect(BRect(2,2,2.8f,14)); v->FillRect(BRect(13.2f,2,14,14)); }
static void DrawBorderBoxIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR)); v->FillRect(BRect(2,2,14,3.5f)); v->FillRect(BRect(2,12.5f,14,14)); v->FillRect(BRect(2,2,3.5f,14)); v->FillRect(BRect(12.5f,2,14,14)); v->SetHighColor(150,165,185); v->FillRect(BRect(7.4f,3.5f,8.6f,12.5f)); v->FillRect(BRect(3.5f,7.4f,12.5f,8.6f)); }
static void DrawValidateCheckIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(35,165,85); v->SetPenSize(2.0f); v->StrokeLine(BPoint(2.5f,6),BPoint(4.5f,8)); v->StrokeLine(BPoint(4.5f,8),BPoint(8,3.5f)); v->SetHighColor(215,60,55); v->StrokeLine(BPoint(3,10.5f),BPoint(7,14)); v->StrokeLine(BPoint(7,10.5f),BPoint(3,14)); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR)); v->FillRect(BRect(9.5f,5,14.5f,6.5f)); v->FillRect(BRect(9.5f,11.5f,14.5f,13)); }
static void DrawFillDownIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(45,115,210); v->FillRect(BRect(6.5f,2,9.5f,10)); BPoint t[3]={BPoint(3.5f,9),BPoint(12.5f,9),BPoint(8,14.5f)}; v->FillPolygon(t,3); }
static void DrawFillRightIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(45,115,210); v->FillRect(BRect(2,6.5f,10,9.5f)); BPoint t[3]={BPoint(9,3.5f),BPoint(9,12.5f),BPoint(14.5f,8)}; v->FillPolygon(t,3); }
static void DrawFillSeriesIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(70,145,230); v->FillRect(BRect(2,10,5,14)); v->SetHighColor(45,115,210); v->FillRect(BRect(6.5f,6.5f,9.5f,14)); v->SetHighColor(30,165,90); v->FillRect(BRect(11,2.5f,14,14)); }
static void DrawSubtotalsIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR)); v->FillRect(BRect(3,2,13,3.5f)); v->FillRect(BRect(3,5.5f,11,7)); v->SetHighColor(40,110,205); v->FillRect(BRect(2,10,14,13.5f)); }
static void DrawGroupIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR)); v->FillRect(BRect(2,2,6,3.5f)); v->FillRect(BRect(2,2,3.5f,14)); v->FillRect(BRect(2,12.5f,6,14)); v->SetHighColor(35,165,80); v->FillRect(BRect(9.5f,4.5f,11.5f,11.5f)); v->FillRect(BRect(7,7,14,9)); }
static void DrawUngroupIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR)); v->FillRect(BRect(2,2,6,3.5f)); v->FillRect(BRect(2,2,3.5f,14)); v->FillRect(BRect(2,12.5f,6,14)); v->SetHighColor(215,65,55); v->FillRect(BRect(7,7,14,9)); }
static void DrawDuplicatesIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(130,150,180); v->FillRect(BRect(2,2,10,11)); v->SetHighColor(235,240,248); v->FillRect(BRect(5,5,13,14)); v->SetHighColor(215,55,50); v->SetPenSize(2); v->StrokeLine(BPoint(6,6),BPoint(13,13)); v->StrokeLine(BPoint(13,6),BPoint(6,13)); }
static void DrawTextToColsIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR)); v->FillRect(BRect(2,2,14,4)); v->SetHighColor(45,120,215); v->FillRect(BRect(7.3f,5,8.7f,14)); v->SetHighColor(40,165,90); v->FillRect(BRect(2,8,6,13)); v->FillRect(BRect(10,8,14,13)); }
static void DrawFilterFunnelIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(45,120,210); BPoint p[4]={BPoint(2,2.5f),BPoint(14,2.5f),BPoint(9.5f,8.5f),BPoint(6.5f,8.5f)}; v->FillPolygon(p,4); v->FillRect(BRect(6.8f,8.5f,9.2f,14)); }
static void DrawDeleteRowGridIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR)); v->FillRect(BRect(2,2,14,3)); v->FillRect(BRect(2,13,14,14)); v->FillRect(BRect(2,2,3,14)); v->FillRect(BRect(13,2,14,14)); v->SetHighColor(215,60,55); v->FillRect(BRect(3,6.5f,13,9.5f)); }
static void DrawDeleteColGridIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR)); v->FillRect(BRect(2,2,14,3)); v->FillRect(BRect(2,13,14,14)); v->FillRect(BRect(2,2,3,14)); v->FillRect(BRect(13,2,14,14)); v->SetHighColor(215,60,55); v->FillRect(BRect(6.5f,3,9.5f,13)); }
static void DrawProtectShieldIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(40,155,85); BPoint s[5]={BPoint(3,2),BPoint(13,2),BPoint(13,8.5f),BPoint(8,14.5f),BPoint(3,8.5f)}; v->FillPolygon(s,5); v->SetHighColor(255,255,255); v->SetPenSize(1.8f); v->StrokeLine(BPoint(5.5f,8),BPoint(7.5f,10.5f)); v->StrokeLine(BPoint(7.5f,10.5f),BPoint(11,5.5f)); }
static void DrawLockClosedIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(95,105,120); v->StrokeEllipse(BPoint(8,6),3.2f,3.5f); v->SetHighColor(230,175,35); v->FillRect(BRect(3.5f,7,12.5f,14)); }
static void DrawLockOpenIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(95,105,120); v->StrokeEllipse(BPoint(10.5f,5.2f),3.0f,3.2f); v->SetHighColor(55,175,95); v->FillRect(BRect(3.5f,7.5f,12.5f,14)); }
static void DrawDocBadgeIcon(BView* v, rgb_color col) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(235,240,246); v->FillRect(BRect(3,1.5f,13,14.5f)); v->SetHighColor(col); v->FillRect(BRect(2,6,14,12.5f)); }
static void DrawExportPdfIcon(BView* v) { DrawDocBadgeIcon(v, rgb_color{210,50,45,255}); }
static void DrawExportHtmlIcon(BView* v) { DrawDocBadgeIcon(v, rgb_color{40,115,210,255}); }
static void DrawExportCsvIcon(BView* v) { DrawDocBadgeIcon(v, rgb_color{40,160,85,255}); }
static void DrawPageBreakIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR)); v->FillRect(BRect(3,2,13,5.5f)); v->FillRect(BRect(3,10.5f,13,14)); v->SetHighColor(35,115,215); v->FillRect(BRect(1,7.2f,4,8.8f)); v->FillRect(BRect(6.5f,7.2f,9.5f,8.8f)); v->FillRect(BRect(12,7.2f,15,8.8f)); }
static void DrawCalendarIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(215,60,55); v->FillRect(BRect(2,2,14,5.5f)); v->SetHighColor(240,243,248); v->FillRect(BRect(2,5.5f,14,14)); v->SetHighColor(50,60,75); v->FillRect(BRect(4.5f,7.5f,7,10)); v->FillRect(BRect(9,7.5f,11.5f,10)); }
static void DrawClockIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(55,120,210); v->FillEllipse(BPoint(8,8),6.5f,6.5f); v->SetHighColor(255,255,255); v->FillEllipse(BPoint(8,8),4.8f,4.8f); v->SetHighColor(30,40,55); v->FillRect(BRect(7.3f,4,8.7f,8.5f)); v->FillRect(BRect(7.5f,7.3f,11.5f,8.7f)); }
static void DrawFxIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(35,115,205); v->FillRect(BRect(4,2,8,3.5f)); v->FillRect(BRect(4,2,5.5f,14)); v->FillRect(BRect(2.5f,6.5f,7.5f,8)); v->SetPenSize(1.8f); v->StrokeLine(BPoint(9,7),BPoint(14,13.5f)); v->StrokeLine(BPoint(14,7),BPoint(9,13.5f)); }
static void DrawWatchEyeIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(45,120,210); BPoint e[4]={BPoint(1.5f,8),BPoint(8,3.5f),BPoint(14.5f,8),BPoint(8,12.5f)}; v->FillPolygon(e,4); v->SetHighColor(255,255,255); v->FillEllipse(BPoint(8,8),2.5f,2.5f); }
static void DrawUnmergeIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR)); v->FillRect(BRect(1,3,15,4.2f)); v->FillRect(BRect(1,11.8f,15,13)); v->FillRect(BRect(7.4f,3,8.6f,13)); v->SetHighColor(215,85,45); BPoint l[3]={BPoint(2.5f,8),BPoint(6,5.5f),BPoint(6,10.5f)}; v->FillPolygon(l,3); BPoint r[3]={BPoint(13.5f,8),BPoint(10,5.5f),BPoint(10,10.5f)}; v->FillPolygon(r,3); }
static void DrawGoalSeekIcon(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(215,60,55); v->FillEllipse(BPoint(8,8),6.5f,6.5f); v->SetHighColor(255,255,255); v->FillEllipse(BPoint(8,8),4.0f,4.0f); v->SetHighColor(215,60,55); v->FillEllipse(BPoint(8,8),1.8f,1.8f); }
const IconData kIconFillDown={NULL,0,DrawFillDownIcon},kIconFillRight={NULL,0,DrawFillRightIcon},kIconFillSeries={NULL,0,DrawFillSeriesIcon},kIconSubtotals={NULL,0,DrawSubtotalsIcon},kIconGroup={NULL,0,DrawGroupIcon},kIconUngroup={NULL,0,DrawUngroupIcon},kIconDuplicates={NULL,0,DrawDuplicatesIcon},kIconTextToCols={NULL,0,DrawTextToColsIcon},kIconFilter={NULL,0,DrawFilterFunnelIcon},kIconDeleteRow={NULL,0,DrawDeleteRowGridIcon},kIconDeleteCol={NULL,0,DrawDeleteColGridIcon},kIconProtectSheet={NULL,0,DrawProtectShieldIcon},kIconLockCell={NULL,0,DrawLockClosedIcon},kIconUnlockCell={NULL,0,DrawLockOpenIcon},kIconExportPdf={NULL,0,DrawExportPdfIcon},kIconExportHtml={NULL,0,DrawExportHtmlIcon},kIconExportCsv={NULL,0,DrawExportCsvIcon},kIconPageBreak={NULL,0,DrawPageBreakIcon},kIconDate={NULL,0,DrawCalendarIcon},kIconTime={NULL,0,DrawClockIcon},kIconFunction={NULL,0,DrawFxIcon},kIconWatch={NULL,0,DrawWatchEyeIcon},kIconUnmerge={NULL,0,DrawUnmergeIcon},kIconGoalSeek={NULL,0,DrawGoalSeekIcon};
static void DrawSearchGlassIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(45, 125, 220);
	v->FillEllipse(BPoint(6.8f, 6.8f), 4.8f, 4.8f);
	v->SetHighColor(215, 238, 255); v->FillEllipse(BPoint(6.8f, 6.8f), 2.8f, 2.8f);
	v->SetHighColor(135, 90, 45); v->SetPenSize(2.4f); v->StrokeLine(BPoint(10.2f, 10.2f), BPoint(14.2f, 14.2f));
}
static void DrawSortAscIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(35, 155, 85);
	v->FillRect(BRect(2.5f, 3, 7.5f, 4.6f)); v->FillRect(BRect(2.5f, 6.5f, 6.0f, 8.1f)); v->FillRect(BRect(2.5f, 10, 4.5f, 11.6f));
	v->SetHighColor(45, 120, 215); v->FillRect(BRect(10.5f, 2.5f, 12.5f, 11));
	BPoint t[3] = {BPoint(8.5f, 10), BPoint(14.5f, 10), BPoint(11.5f, 14.5f)}; v->FillPolygon(t, 3);
}
static void DrawSortDescIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(215, 75, 55);
	v->FillRect(BRect(2.5f, 3, 4.5f, 4.6f)); v->FillRect(BRect(2.5f, 6.5f, 6.0f, 8.1f)); v->FillRect(BRect(2.5f, 10, 7.5f, 11.6f));
	v->SetHighColor(45, 120, 215); v->FillRect(BRect(10.5f, 5, 12.5f, 13.5f));
	BPoint t[3] = {BPoint(8.5f, 6), BPoint(14.5f, 6), BPoint(11.5f, 1.5f)}; v->FillPolygon(t, 3);
}
static void DrawGoToArrowIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(45, 125, 220); v->FillEllipse(BPoint(8, 8), 6.2f, 6.2f);
	v->SetHighColor(255, 255, 255); v->FillRect(BRect(4, 7.1f, 9.5f, 8.9f));
	BPoint t[3] = {BPoint(8.5f, 4.5f), BPoint(13, 8), BPoint(8.5f, 11.5f)}; v->FillPolygon(t, 3);
}
static void DrawNamedTagIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(240, 185, 45);
	BPoint p[5] = {BPoint(2, 5.5f), BPoint(9.5f, 2), BPoint(14, 6.5f), BPoint(6.5f, 14), BPoint(2, 9.5f)}; v->FillPolygon(p, 5);
	v->SetHighColor(255, 255, 255); v->FillEllipse(BPoint(10.2f, 5.8f), 1.4f, 1.4f);
}
static void DrawBarChartIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
	v->FillRect(BRect(2, 2, 3.2f, 14)); v->FillRect(BRect(2, 12.8f, 14.5f, 14));
	v->SetHighColor(45, 125, 220); v->FillRect(BRect(4.5f, 7.5f, 7.0f, 12.5f));
	v->SetHighColor(40, 175, 90); v->FillRect(BRect(8.0f, 3.5f, 10.5f, 12.5f));
	v->SetHighColor(235, 165, 35); v->FillRect(BRect(11.5f, 5.8f, 14.0f, 12.5f));
}
static void DrawChainLinkIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(45, 125, 220); v->SetPenSize(2.0f);
	v->StrokeRoundRect(BRect(2, 5.5f, 9.5f, 10.5f), 2.5f, 2.5f);
	v->SetHighColor(35, 165, 95);
	v->StrokeRoundRect(BRect(6.5f, 5.5f, 14, 10.5f), 2.5f, 2.5f);
}
static void DrawNewDocIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(245, 248, 252); v->FillRect(BRect(2.5f, 1.5f, 11.5f, 14.5f));
	v->SetHighColor(135, 150, 170); v->StrokeRect(BRect(2.5f, 1.5f, 11.5f, 14.5f));
	v->SetHighColor(40, 175, 85); v->FillEllipse(BPoint(11.5f, 11.5f), 3.6f, 3.6f);
	v->SetHighColor(255, 255, 255); v->FillRect(BRect(10.8f, 9.5f, 12.2f, 13.5f)); v->FillRect(BRect(9.5f, 10.8f, 13.5f, 12.2f));
}
static void DrawOpenFolderIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(235, 170, 35);
	BPoint tab[4] = {BPoint(1.5f, 3.5f), BPoint(6.5f, 3.5f), BPoint(8, 5.2f), BPoint(1.5f, 5.2f)}; v->FillPolygon(tab, 4);
	v->SetHighColor(250, 200, 60); v->FillRect(BRect(1.5f, 5.0f, 14.5f, 13.5f));
	v->SetHighColor(185, 125, 20); v->StrokeRect(BRect(1.5f, 5.0f, 14.5f, 13.5f));
}
static void DrawSaveFloppyIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(45, 115, 210); v->FillRect(BRect(2, 1.8f, 14, 14.2f));
	v->SetHighColor(235, 242, 250); v->FillRect(BRect(4.5f, 1.8f, 11.5f, 6.2f));
	v->SetHighColor(255, 255, 255); v->FillRect(BRect(4, 8.2f, 12, 13.8f));
	v->SetHighColor(215, 65, 55); v->FillRect(BRect(4, 12.2f, 12, 13.8f));
}
static void DrawPrintPrinterIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(245, 248, 252); v->FillRect(BRect(4, 1.5f, 12, 5.5f));
	v->SetHighColor(110, 125, 145); v->FillRect(BRect(2, 5.2f, 14, 11.2f));
	v->SetHighColor(45, 185, 95); v->FillEllipse(BPoint(12.2f, 7.0f), 1.0f, 1.0f);
	v->SetHighColor(255, 255, 255); v->FillRect(BRect(4.2f, 9.5f, 11.8f, 14.5f));
	v->SetHighColor(145, 160, 180); v->StrokeRect(BRect(4.2f, 9.5f, 11.8f, 14.5f));
}
static void DrawUndoCurveIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(55, 145, 240);
	BPoint h[3] = {BPoint(1.5f, 6.2f), BPoint(6.8f, 2.0f), BPoint(6.8f, 10.4f)}; v->FillPolygon(h, 3);
	v->FillRect(BRect(6.2f, 4.8f, 11.5f, 7.4f));
	BPoint tr[3] = {BPoint(11.5f, 4.8f), BPoint(14.0f, 7.3f), BPoint(11.5f, 7.4f)}; v->FillPolygon(tr, 3);
	v->FillRect(BRect(11.4f, 7.2f, 14.0f, 11.2f));
	BPoint br[3] = {BPoint(14.0f, 11.2f), BPoint(11.5f, 13.6f), BPoint(11.4f, 11.2f)}; v->FillPolygon(br, 3);
	v->FillRect(BRect(5.5f, 11.0f, 11.6f, 13.6f));
}
static void DrawRedoCurveIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(55, 145, 240);
	BPoint h[3] = {BPoint(14.5f, 6.2f), BPoint(9.2f, 2.0f), BPoint(9.2f, 10.4f)}; v->FillPolygon(h, 3);
	v->FillRect(BRect(4.5f, 4.8f, 9.8f, 7.4f));
	BPoint tl[3] = {BPoint(4.5f, 4.8f), BPoint(2.0f, 7.3f), BPoint(4.5f, 7.4f)}; v->FillPolygon(tl, 3);
	v->FillRect(BRect(2.0f, 7.2f, 4.6f, 11.2f));
	BPoint bl[3] = {BPoint(2.0f, 11.2f), BPoint(4.5f, 13.6f), BPoint(4.6f, 11.2f)}; v->FillPolygon(bl, 3);
	v->FillRect(BRect(4.4f, 11.0f, 10.5f, 13.6f));
}
static void DrawDeleteCrossIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(220, 60, 55);
	v->SetPenSize(2.6f); v->StrokeLine(BPoint(3.2f, 3.2f), BPoint(12.8f, 12.8f)); v->StrokeLine(BPoint(12.8f, 3.2f), BPoint(3.2f, 12.8f));
}
static void DrawCutScissorsIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(120, 135, 155); v->SetPenSize(1.8f);
	v->StrokeLine(BPoint(4.5f, 2.5f), BPoint(11.5f, 10.5f)); v->StrokeLine(BPoint(11.5f, 2.5f), BPoint(4.5f, 10.5f));
	v->SetHighColor(215, 65, 55); v->SetPenSize(1.7f);
	v->StrokeEllipse(BPoint(4.2f, 11.8f), 2.2f, 2.2f); v->StrokeEllipse(BPoint(11.8f, 11.8f), 2.2f, 2.2f);
}
static void DrawCopyPagesIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(235, 240, 248); v->FillRect(BRect(2, 1.5f, 9.5f, 11));
	v->SetHighColor(135, 150, 170); v->StrokeRect(BRect(2, 1.5f, 9.5f, 11));
	v->SetHighColor(255, 255, 255); v->FillRect(BRect(5.5f, 4.5f, 13.5f, 14.5f));
	v->SetHighColor(45, 115, 210); v->StrokeRect(BRect(5.5f, 4.5f, 13.5f, 14.5f));
	v->FillRect(BRect(7.2f, 7.2f, 11.8f, 8.3f)); v->FillRect(BRect(7.2f, 10.0f, 11.8f, 11.1f));
}
static void DrawPasteClipboardIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(195, 135, 65); v->FillRect(BRect(2.5f, 3, 13.5f, 14.5f));
	v->SetHighColor(255, 255, 255); v->FillRect(BRect(4.2f, 4.8f, 11.8f, 13.2f));
	v->SetHighColor(115, 130, 150); v->FillRect(BRect(5.5f, 1.5f, 10.5f, 4.0f));
	v->SetHighColor(45, 115, 210); v->FillRect(BRect(5.8f, 7.2f, 10.2f, 8.3f)); v->FillRect(BRect(5.8f, 9.8f, 10.2f, 10.9f));
}
static void DrawAutoFitColIcon(BView* v) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
	v->FillRect(BRect(1.5f, 2, 2.8f, 14)); v->FillRect(BRect(13.2f, 2, 14.5f, 14));
	v->SetHighColor(45, 120, 215); v->FillRect(BRect(4.5f, 7.2f, 11.5f, 8.8f));
	BPoint l[3] = {BPoint(3.0f, 8), BPoint(6.2f, 5.2f), BPoint(6.2f, 10.8f)}; v->FillPolygon(l, 3);
	BPoint r[3] = {BPoint(13.0f, 8), BPoint(9.8f, 5.2f), BPoint(9.8f, 10.8f)}; v->FillPolygon(r, 3);
}
const IconData kIconAutoFitCol = { NULL, 0, DrawAutoFitColIcon };
static void DrawBrdEdge(BView* v, int side) {
	v->SetDrawingMode(B_OP_COPY); v->SetHighColor(175, 185, 200);
	v->StrokeRect(BRect(2.5f, 2.5f, 13.5f, 13.5f));
	v->SetHighColor(35, 115, 215);
	if (side == 0) v->FillRect(BRect(2, 2, 14, 4.2f));
	else if (side == 1) v->FillRect(BRect(2, 2, 4.2f, 14));
	else if (side == 2) v->FillRect(BRect(2, 11.8f, 14, 14));
	else v->FillRect(BRect(11.8f, 2, 14, 14));
}
static void DrawBrdTop(BView* v) { DrawBrdEdge(v, 0); }
static void DrawBrdLeft(BView* v) { DrawBrdEdge(v, 1); }
static void DrawBrdBottom(BView* v) { DrawBrdEdge(v, 2); }
static void DrawBrdRight(BView* v) { DrawBrdEdge(v, 3); }
static void DrawBrdThin(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR)); v->FillRect(BRect(2, 7.5f, 14, 8.5f)); }
static void DrawBrdMedium(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR)); v->FillRect(BRect(2, 6.8f, 14, 9.2f)); }
static void DrawBrdThick(BView* v) { v->SetDrawingMode(B_OP_COPY); v->SetHighColor(ui_color(B_PANEL_TEXT_COLOR)); v->FillRect(BRect(2, 6.0f, 14, 10.0f)); }
const IconData kIconBorderTop = { NULL, 0, DrawBrdTop }, kIconBorderLeft = { NULL, 0, DrawBrdLeft }, kIconBorderBottom = { NULL, 0, DrawBrdBottom }, kIconBorderRight = { NULL, 0, DrawBrdRight };
const IconData kIconBorderThin = { NULL, 0, DrawBrdThin }, kIconBorderMedium = { NULL, 0, DrawBrdMedium }, kIconBorderThick = { NULL, 0, DrawBrdThick };
BBitmap* IconCatalog::Render(const IconData& icon, int size)
{
	if (&icon == &kIconAutoSum) return RenderCustom(DrawSheetSigma, size);
	if (&icon == &kIconTable) return RenderCustom(DrawSheetPivot, size);
	if (&icon == &kIconComment) return RenderCustom(DrawSheetComment, size);
	if (&icon == &kIconInsertRow) return RenderCustom(DrawSheetInsertRow, size);
	if (&icon == &kIconInsertCol) return RenderCustom(DrawSheetInsertCol, size);
	if (&icon == &kIconMerge) return RenderCustom(DrawSheetMerge, size);
	if (&icon == &kIconCondFormat) return RenderCustom(DrawSheetCondFormat, size);
	if (&icon == &kIconCurrency) return RenderCustom(DrawCoinCurrencyIcon, size);
	if (&icon == &kIconFreeze) return RenderCustom(DrawFreezeGridIcon, size);
	if (&icon == &kIconBorderColor) return RenderCustom(DrawBorderBoxIcon, size);
	if (&icon == &kIconValidate) return RenderCustom(DrawValidateCheckIcon, size);
	if (&icon == &kIconNew) return RenderCustom(DrawNewDocIcon, size);
	if (&icon == &kIconOpen) return RenderCustom(DrawOpenFolderIcon, size);
	if (&icon == &kIconSave) return RenderCustom(DrawSaveFloppyIcon, size);
	if (&icon == &kIconPrint) return RenderCustom(DrawPrintPrinterIcon, size);
	if (&icon == &kIconCut) return RenderCustom(DrawCutScissorsIcon, size);
	if (&icon == &kIconCopy) return RenderCustom(DrawCopyPagesIcon, size);
	if (&icon == &kIconPaste) return RenderCustom(DrawPasteClipboardIcon, size);
	if (&icon == &kIconDelete) return RenderCustom(DrawDeleteCrossIcon, size);
	if (&icon == &kIconUndo) return RenderCustom(DrawUndoCurveIcon, size);
	if (&icon == &kIconRedo) return RenderCustom(DrawRedoCurveIcon, size);
	if (&icon == &kIconFind) return RenderCustom(DrawSearchGlassIcon, size);
	if (&icon == &kIconSortAscending) return RenderCustom(DrawSortAscIcon, size);
	if (&icon == &kIconSortDescending) return RenderCustom(DrawSortDescIcon, size);
	if (&icon == &kIconGoTo) return RenderCustom(DrawGoToArrowIcon, size);
	if (&icon == &kIconNamedRange) return RenderCustom(DrawNamedTagIcon, size);
	if (&icon == &kIconChart) return RenderCustom(DrawBarChartIcon, size);
	if (&icon == &kIconHyperlink) return RenderCustom(DrawChainLinkIcon, size);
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
