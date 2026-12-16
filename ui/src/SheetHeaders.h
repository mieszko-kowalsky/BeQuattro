#ifndef SHEET_HEADERS_H
#define SHEET_HEADERS_H

#include <View.h>

class SheetView;

class CornerHeaderView : public BView {
public:
	CornerHeaderView(SheetView* sheet);
	virtual void Draw(BRect updateRect);
	virtual void MouseDown(BPoint where);
private:
	SheetView* fSheet;
};

class ColumnHeaderView : public BView {
public:
	ColumnHeaderView(SheetView* sheet);
	virtual void Draw(BRect updateRect);
	virtual void MouseDown(BPoint where);
	virtual void MouseMoved(BPoint where, uint32 transit, const BMessage* dragMsg);
	virtual void MouseUp(BPoint where);
private:
	SheetView* fSheet;
};

class RowHeaderView : public BView {
public:
	RowHeaderView(SheetView* sheet);
	virtual void Draw(BRect updateRect);
	virtual void MouseDown(BPoint where);
	virtual void MouseMoved(BPoint where, uint32 transit, const BMessage* dragMsg);
	virtual void MouseUp(BPoint where);
private:
	SheetView* fSheet;
};

class FrozenCornerView : public BView {
public:
	FrozenCornerView(SheetView* sheet);
	virtual void Draw(BRect updateRect);
	virtual void MouseDown(BPoint where);
private:
	SheetView* fSheet;
};

class FrozenTopView : public BView {
public:
	FrozenTopView(SheetView* sheet);
	virtual void Draw(BRect updateRect);
	virtual void MouseDown(BPoint where);
private:
	SheetView* fSheet;
};

class FrozenLeftView : public BView {
public:
	FrozenLeftView(SheetView* sheet);
	virtual void Draw(BRect updateRect);
	virtual void MouseDown(BPoint where);
private:
	SheetView* fSheet;
};

#endif
