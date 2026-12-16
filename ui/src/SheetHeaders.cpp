#include "SheetHeaders.h"
#include "SheetView.h"
#include <Cursor.h>
#include <Window.h>

CornerHeaderView::CornerHeaderView(SheetView* sheet)
	: BView("cornerHeader", B_WILL_DRAW), fSheet(sheet)
{
	SetViewColor(230, 230, 230);
	SetExplicitMinSize(BSize(48, 20));
	SetExplicitMaxSize(BSize(48, 20));
}

void CornerHeaderView::Draw(BRect)
{
	BRect b = Bounds();
	SetHighColor(230, 230, 230); FillRect(b);
	SetHighColor(195, 195, 195);
	StrokeLine(BPoint(b.right, 0), BPoint(b.right, b.bottom));
	StrokeLine(BPoint(0, b.bottom), BPoint(b.right, b.bottom));
	BPoint tri[3] = { BPoint(b.right - 5, b.bottom - 13), BPoint(b.right - 5, b.bottom - 4), BPoint(b.right - 14, b.bottom - 4) };
	SetHighColor(155, 155, 155); FillPolygon(tri, 3);
}

void CornerHeaderView::MouseDown(BPoint) { if (fSheet) fSheet->SelectAll(); }

ColumnHeaderView::ColumnHeaderView(SheetView* sheet)
	: BView("colHeader", B_WILL_DRAW | B_FRAME_EVENTS), fSheet(sheet)
{
	SetViewColor(230, 230, 230);
	SetExplicitMinSize(BSize(50, 20));
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, 20));
}

void ColumnHeaderView::Draw(BRect updateRect) { if (fSheet) fSheet->DrawExternalColumnHeader(this, updateRect); }
void ColumnHeaderView::MouseDown(BPoint w) { if (fSheet) fSheet->HandleExternalColumnHeaderMouseDown(this, w); }
void ColumnHeaderView::MouseMoved(BPoint w, uint32 tr, const BMessage* m) { if (fSheet) fSheet->HandleExternalColumnHeaderMouseMoved(this, w, tr, m); }
void ColumnHeaderView::MouseUp(BPoint w) { if (fSheet) fSheet->HandleExternalColumnHeaderMouseUp(w); }

RowHeaderView::RowHeaderView(SheetView* sheet)
	: BView("rowHeader", B_WILL_DRAW | B_FRAME_EVENTS), fSheet(sheet)
{
	SetViewColor(230, 230, 230);
	SetExplicitMinSize(BSize(48, 50));
	SetExplicitMaxSize(BSize(48, B_SIZE_UNLIMITED));
}

void RowHeaderView::Draw(BRect updateRect) { if (fSheet) fSheet->DrawExternalRowHeader(this, updateRect); }
void RowHeaderView::MouseDown(BPoint w) { if (fSheet) fSheet->HandleExternalRowHeaderMouseDown(this, w); }
void RowHeaderView::MouseMoved(BPoint w, uint32 tr, const BMessage* m) { if (fSheet) fSheet->HandleExternalRowHeaderMouseMoved(this, w, tr, m); }
void RowHeaderView::MouseUp(BPoint w) { if (fSheet) fSheet->HandleExternalRowHeaderMouseUp(w); }

FrozenCornerView::FrozenCornerView(SheetView* sheet)
	: BView("frozenCorner", B_WILL_DRAW), fSheet(sheet)
{
	SetViewColor(230, 230, 230);
	SetExplicitMinSize(BSize(48, 0));
	SetExplicitMaxSize(BSize(48, 0));
}

void FrozenCornerView::Draw(BRect updateRect) { if (fSheet) fSheet->DrawExternalFrozenCorner(this, updateRect); }
void FrozenCornerView::MouseDown(BPoint w) { if (fSheet) fSheet->HandleExternalFrozenCornerMouseDown(this, w); }

FrozenTopView::FrozenTopView(SheetView* sheet)
	: BView("frozenTop", B_WILL_DRAW | B_FRAME_EVENTS), fSheet(sheet)
{
	SetViewColor(255, 255, 255);
	SetExplicitMinSize(BSize(0, 0));
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, 0));
}

void FrozenTopView::Draw(BRect updateRect) { if (fSheet) fSheet->DrawExternalFrozenTop(this, updateRect); }
void FrozenTopView::MouseDown(BPoint w) { if (fSheet) fSheet->HandleExternalFrozenTopMouseDown(this, w); }

FrozenLeftView::FrozenLeftView(SheetView* sheet)
	: BView("frozenLeft", B_WILL_DRAW | B_FRAME_EVENTS), fSheet(sheet)
{
	SetViewColor(255, 255, 255);
	SetExplicitMinSize(BSize(0, 0));
	SetExplicitMaxSize(BSize(0, B_SIZE_UNLIMITED));
}

void FrozenLeftView::Draw(BRect updateRect) { if (fSheet) fSheet->DrawExternalFrozenLeft(this, updateRect); }
void FrozenLeftView::MouseDown(BPoint w) { if (fSheet) fSheet->HandleExternalFrozenLeftMouseDown(this, w); }
