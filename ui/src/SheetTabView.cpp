/*
	SheetTabView.cpp

	Vedi SheetTabView.h.

	Copyright (c) 2026 Andrea Bernardi. Licenza MIT (vedi LICENSE alla
	radice del repository).
*/

#include "SheetTabView.h"

#include <Catalog.h>
#include <ControlLook.h>
#include <Font.h>
#include <InterfaceDefs.h>
#include <Looper.h>
#include <MenuItem.h>
#include <Message.h>
#include <Messenger.h>
#include <PopUpMenu.h>
#include <Region.h>
#include <Window.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SheetTabView"

static const float kTabPadding = 14;
static const float kMinTabWidth = 50;
static const float kArrowWidth = 18;
static const float kTabHeight = 22;

SheetTabView::SheetTabView(const char* name, uint32 switchWhat, BHandler* target)
	:
	BView(name, B_WILL_DRAW | B_FRAME_EVENTS),
	fActiveIndex(0),
	fFirstVisible(0),
	fScrolling(false),
	fSwitchWhat(switchWhat),
	fTarget(target),
	fDragTabIndex(-1),
	fDropTargetIndex(-1)
{
	SetExplicitMinSize(BSize(20, kTabHeight));
	SetExplicitPreferredSize(BSize(B_SIZE_UNSET, kTabHeight));
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, kTabHeight));
}

SheetTabView::~SheetTabView()
{
}

BSize SheetTabView::MinSize()
{
	return BSize(20, kTabHeight);
}

BSize SheetTabView::MaxSize()
{
	return BSize(B_SIZE_UNLIMITED, kTabHeight);
}

BSize SheetTabView::PreferredSize()
{
	return BSize(200, kTabHeight);
}

void SheetTabView::FrameResized(float width, float height)
{
	BView::FrameResized(width, height);
	Invalidate();
}

void SheetTabView::SetSheets(const std::vector<BString>& names, int activeIndex,
	const std::vector<bool>* hasColor, const std::vector<rgb_color>* colors)
{
	fTabs.clear();
	BFont font;
	GetFont(&font);
	float closeExtra = (names.size() > 1) ? 14.0f : 0.0f;
	for (size_t i = 0; i < names.size(); i++)
	{
		TabInfo t;
		t.name = names[i];
		t.width = font.StringWidth(t.name.String()) + kTabPadding * 2 + closeExtra;
		if (t.width < kMinTabWidth + closeExtra)
			t.width = kMinTabWidth + closeExtra;
		t.hasColor = hasColor && i < hasColor->size() && (*hasColor)[i];
		t.color = { 0, 0, 0, 255 };
		if (t.hasColor && colors && i < colors->size())
			t.color = (*colors)[i];
		fTabs.push_back(t);
	}
	fActiveIndex = activeIndex;

	Layout();
	if (activeIndex >= 0 && !IsIndexVisible(activeIndex))
	{
		fFirstVisible = activeIndex;
		Layout();
	}

	Invalidate();
}

bool SheetTabView::IsIndexVisible(int index) const
{
	for (size_t i = 0; i < fVisible.size(); i++)
	{
		if (fVisible[i].index == index)
			return true;
	}
	return false;
}

BRect SheetTabView::TabRectFor(int index) const
{
	for (size_t i = 0; i < fVisible.size(); i++)
	{
		if (fVisible[i].index == index)
			return fVisible[i].rect;
	}
	return BRect(); // non visibile con l'attuale fFirstVisible: rettangolo non valido
}

BRect SheetTabView::LeftArrowRect() const
{
	BRect b = Bounds();
	return BRect(b.left, b.top, b.left + kArrowWidth, b.bottom);
}

BRect SheetTabView::RightArrowRect() const
{
	BRect b = Bounds();
	return BRect(b.left + kArrowWidth, b.top, b.left + kArrowWidth * 2, b.bottom);
}

void SheetTabView::Layout()
{
	fVisible.clear();

	if (fTabs.empty())
	{
		fScrolling = false;
		fFirstVisible = 0;
		return;
	}

	BRect b = Bounds();
	const float kAddBtnW = 24.0f;
	float total = kAddBtnW;
	for (size_t i = 0; i < fTabs.size(); i++)
		total += fTabs[i].width;

	fScrolling = total > b.Width();

	if (!fScrolling)
		fFirstVisible = 0;
	else
	{
		if (fFirstVisible < 0)
			fFirstVisible = 0;
		if (fFirstVisible >= (int)fTabs.size())
			fFirstVisible = (int)fTabs.size() - 1;
	}

	float x = fScrolling ? kArrowWidth * 2 : 0;
	float maxX = b.right - 24.0f;

	for (int i = fFirstVisible; i < (int)fTabs.size(); i++)
	{
		float w = fTabs[i].width;
		if (x + w > maxX && !fVisible.empty())
			break;
		VisibleTab v;
		v.index = i;
		v.rect = BRect(x, b.top, x + w, b.bottom);
		fVisible.push_back(v);
		x += w;
	}
	fAddBtnRect = BRect(x + 3.0f, b.top + 2.0f, x + 21.0f, b.bottom - 2.0f);
}

void SheetTabView::Draw(BRect updateRect)
{
	Layout();

	rgb_color base = ui_color(B_PANEL_BACKGROUND_COLOR);

	BRect b = Bounds();
	SetHighColor(base);
	FillRect(b);

	// Frecce di scorrimento (Fase 33, BControlLook): stesso disegno
	// nativo usato da ogni ScrollBar/BTabView di sistema, invece di due
	// triangoli con colori RGB fissi che restavano grigi anche sotto un
	// tema scuro -- vedi il commento sopra SheetTabView.h sul perche'
	// non e' un vero BTabView (il resto -- scorrimento, colore per
	// foglio, menu contestuale -- non cambia).
	if (fScrolling)
	{
		BRect leftRect = LeftArrowRect();
		BRect rightRect = RightArrowRect();
		bool canLeft = fFirstVisible > 0;
		bool canRight = !fVisible.empty()
			&& fVisible.back().index < (int)fTabs.size() - 1;

		be_control_look->DrawArrowShape(this, leftRect, updateRect, base,
			BControlLook::B_LEFT_ARROW, canLeft ? 0 : BControlLook::B_DISABLED);
		be_control_look->DrawArrowShape(this, rightRect, updateRect, base,
			BControlLook::B_RIGHT_ARROW, canRight ? 0 : BControlLook::B_DISABLED);
	}

	BFont font;
	GetFont(&font);
	font_height fh;
	font.GetHeight(&fh);

	// Posizione (dentro fVisible, non l'indice assoluto del foglio) della
	// scheda attiva nella striscia CORRENTEMENTE visibile -- BControlLook
	// la usa per disegnare correttamente il bordo condiviso fra una
	// scheda attiva e le sue vicine (niente doppio bordo). -1 se la
	// scheda attiva non e' fra quelle visibili in questo momento
	// (scorsa fuori vista): nessuna "selected" in quel caso.
	int32 selectedPos = -1;
	for (size_t j = 0; j < fVisible.size(); j++)
	{
		if (fVisible[j].index == fActiveIndex)
		{
			selectedPos = (int32)j;
			break;
		}
	}

	for (size_t v = 0; v < fVisible.size(); v++)
	{
		const VisibleTab& tab = fVisible[v];
		const TabInfo& info = fTabs[tab.index];
		bool active = tab.index == fActiveIndex;

		BRect rect = tab.rect; // copia: DrawActiveTab/DrawInactiveTab la modificano (rimpiccioliscono al bordo interno)
		// "side" = B_BOTTOM_BORDER, non B_TOP_BORDER (bug reale segnalato
		// dall'utente guardando lo screenshot: le schede sembravano
		// "capovolte", attaccate al pavimento della striscia invece che
		// al soffitto): questa striscia sta in FONDO alla finestra, con
		// il foglio sopra e il footer sotto -- l'opposto di un BTabView
		// tipico (schede sopra, contenuto sotto). "side" indica il
		// bordo ESTERNO della striscia (quello lontano dal contenuto
		// vero), quindi va sul lato opposto a dove sta il foglio.
		//
		// La scheda ATTIVA in piu' omette il bordo SUPERIORE (quello
		// verso il foglio): e' il modo in cui una scheda "attaccata al
		// soffitto" si fonde visivamente col contenuto sopra di lei,
		// invece di restare un riquadro chiuso su tutti e quattro i
		// lati come le schede non attive -- cambiare solo "side" da
		// solo (tentativo precedente) non bastava, il parametro
		// "borders" con B_ALL_BORDERS non omette mai nulla di suo.
		if (active)
		{
			be_control_look->DrawActiveTab(this, rect, updateRect, base, 0,
				BControlLook::B_ALL_BORDERS & ~BControlLook::B_TOP_BORDER,
				BControlLook::B_BOTTOM_BORDER,
				(int32)v, selectedPos, 0, (int32)fVisible.size() - 1);
		}
		else
		{
			be_control_look->DrawInactiveTab(this, rect, updateRect, base, 0,
				BControlLook::B_ALL_BORDERS, BControlLook::B_BOTTOM_BORDER,
				(int32)v, selectedPos, 0, (int32)fVisible.size() - 1);
		}

		// Scheda colorata (import XLSX, <sheetPr><tabColor>): una barra
		// d'accento sotto il testo, MAI un riempimento a piena scheda
		// (proposta discussa e approvata dall'utente) -- BControlLook
		// deriva le sue sfumature da un "colore base" del tema, non da
		// un RGB arbitrario per scheda, quindi il colore-per-foglio non
		// puo' piu' sostituire il colore di sfondo nativo come faceva
		// prima. Stesso trattamento per la scheda attiva e per quelle
		// non attive, a differenza di prima (solo l'attiva aveva la
		// barra, le altre avevano il riempimento pieno).
		if (info.hasColor)
		{
			BRect bar(tab.rect.left + 3, tab.rect.bottom - 3, tab.rect.right - 3, tab.rect.bottom - 1);
			SetHighColor(info.color);
			FillRect(bar);
		}

		SetHighColor(active ? ui_color(B_PANEL_TEXT_COLOR)
			: tint_color(ui_color(B_PANEL_TEXT_COLOR), B_LIGHTEN_1_TINT));

		float textY = tab.rect.top
			+ (tab.rect.Height() - (fh.ascent + fh.descent)) / 2 + fh.ascent;
		float rightInset = (fTabs.size() > 1) ? (kTabPadding + 10.0f) : (kTabPadding - 4.0f);
		BRect textClip(tab.rect.left + kTabPadding - 4.0f, tab.rect.top, tab.rect.right - rightInset, tab.rect.bottom);
		ConstrainClippingRegion(NULL);
		BRegion clipRegion(textClip);
		ConstrainClippingRegion(&clipRegion);
		DrawString(fTabs[tab.index].name.String(),
			BPoint(tab.rect.left + kTabPadding, textY));
		ConstrainClippingRegion(NULL);

		if (fTabs.size() > 1) {
			float cx = tab.rect.right - 11.0f;
			float cy = (tab.rect.top + tab.rect.bottom) * 0.5f;
			SetHighColor(tint_color(ui_color(B_PANEL_TEXT_COLOR), B_LIGHTEN_1_TINT));
			StrokeLine(BPoint(cx - 3.0f, cy - 3.0f), BPoint(cx + 3.0f, cy + 3.0f));
			StrokeLine(BPoint(cx - 3.0f, cy + 3.0f), BPoint(cx + 3.0f, cy - 3.0f));
		}
	}

	if (fDragTabIndex >= 0 && fDropTargetIndex >= 0 && !fVisible.empty()) {
		float gx = fVisible.front().rect.left;
		for (size_t v = 0; v < fVisible.size(); v++) {
			if (fVisible[v].index == fDropTargetIndex) { gx = fVisible[v].rect.left; break; }
			if (fVisible[v].index < fDropTargetIndex) gx = fVisible[v].rect.right;
		}
		SetHighColor(225, 40, 40);
		SetPenSize(3.0f);
		StrokeLine(BPoint(gx, b.top + 1), BPoint(gx, b.bottom - 1));
		SetPenSize(1.0f);
	}
	if (fAddBtnRect.IsValid()) {
		SetHighColor(tint_color(base, B_DARKEN_2_TINT));
		StrokeRoundRect(fAddBtnRect, 3.0f, 3.0f);
		SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
		float px = (fAddBtnRect.left + fAddBtnRect.right) * 0.5f;
		float py = (fAddBtnRect.top + fAddBtnRect.bottom) * 0.5f;
		StrokeLine(BPoint(px - 4.0f, py), BPoint(px + 4.0f, py));
		StrokeLine(BPoint(px, py - 4.0f), BPoint(px, py + 4.0f));
	}
}

void SheetTabView::MouseDown(BPoint where)
{
	if (fScrolling)
	{
		if (LeftArrowRect().Contains(where))
		{
			if (fFirstVisible > 0)
			{
				fFirstVisible--;
				Invalidate();
			}
			return;
		}
		if (RightArrowRect().Contains(where))
		{
			if (!fVisible.empty() && fVisible.back().index < (int)fTabs.size() - 1)
			{
				fFirstVisible++;
				Invalidate();
			}
			return;
		}
	}

	// Tasto destro: menu contestuale (Fase 13) invece del cambio scheda
	// -- stesso principio di "buttons"/"modifiers" gia' letti da
	// MainWindow su Window()->CurrentMessage() per Maiusc+click, qui
	// per il tasto secondario invece del tasto di Maiuscole. Sincrono
	// (asynchronous=false), stesso schema di
	// SheetView::ShowAutoFilterMenu: Go() blocca finche' l'utente non
	// sceglie una voce, restituendola direttamente, niente passaggio
	// di messaggi da gestire altrove.
	int32 buttons = 0;
	int32 clicks = 1;
	BMessage* msg = Window() ? Window()->CurrentMessage() : NULL;
	if (msg)
	{
		msg->FindInt32("buttons", &buttons);
		msg->FindInt32("clicks", &clicks);
	}

	if (!(buttons & B_SECONDARY_MOUSE_BUTTON) && fAddBtnRect.Contains(where) && fTarget) {
		BMessenger(fTarget).SendMessage(kMsgAddSheetTabRequest);
		return;
	}

	for (size_t i = 0; i < fVisible.size(); i++)
	{
		if (fVisible[i].rect.Contains(where))
		{
			if (!(buttons & B_SECONDARY_MOUSE_BUTTON) && fTabs.size() > 1 && fTarget) {
				BRect closeR(fVisible[i].rect.right - 18.0f, fVisible[i].rect.top + 3.0f,
					fVisible[i].rect.right - 4.0f, fVisible[i].rect.bottom - 3.0f);
				if (closeR.Contains(where)) {
					BMessage delReq(kMsgDeleteSheetRequest);
					delReq.AddInt32("index", fVisible[i].index);
					BMessenger(fTarget).SendMessage(&delReq);
					return;
				}
			}
			if (buttons & B_SECONDARY_MOUSE_BUTTON)
			{
				BPopUpMenu menu("sheetTabContext");
				BMenuItem* renameItem = new BMenuItem(B_TRANSLATE("Rinomina foglio" B_UTF8_ELLIPSIS), NULL);
				menu.AddItem(renameItem);
				BMenuItem* dupItem = new BMenuItem(B_TRANSLATE("Duplica foglio"), NULL);
				menu.AddItem(dupItem);
				BMenuItem* colorItem = new BMenuItem(B_TRANSLATE("Colore scheda" B_UTF8_ELLIPSIS), NULL);
				menu.AddItem(colorItem);
				menu.AddSeparatorItem();
				BMenuItem* deleteItem = new BMenuItem(B_TRANSLATE("Elimina foglio"), NULL);
				menu.AddItem(deleteItem);

				BPoint screenAnchor = where;
				ConvertToScreen(&screenAnchor);
				BMenuItem* chosen = menu.Go(screenAnchor, false, false, false);

				if (chosen && fTarget)
				{
					uint32 what = kMsgDeleteSheetRequest;
					if (chosen == renameItem)
						what = kMsgRenameSheetRequest;
					else if (chosen == dupItem)
						what = kMsgDuplicateSheetRequest;
					else if (chosen == colorItem)
						what = kMsgTabColorRequest;
					BMessage request(what);
					request.AddInt32("index", fVisible[i].index);
					BMessenger(fTarget).SendMessage(&request);
				}
			}
			// Doppio clic sinistro: rinomina diretta, come il doppio clic
			// su una scheda in Excel/LibreOffice Calc, in aggiunta (non al
			// posto di) alla voce "Rinomina foglio..." del menu contestuale
			// sopra -- stesso "clicks" gia' letto da SheetView::MouseDown
			// per lo stesso scopo sulle celle.
			else if (clicks >= 2 && fTarget)
			{
				BMessage request(kMsgRenameSheetRequest);
				request.AddInt32("index", fVisible[i].index);
				BMessenger(fTarget).SendMessage(&request);
			}
			else if (fTarget)
			{
				fDragTabIndex = fVisible[i].index;
				fDropTargetIndex = fVisible[i].index;
				fDragStartPt = where;
				SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
				BMessage switchMsg(fSwitchWhat);
				switchMsg.AddInt32("index", fVisible[i].index);
				BMessenger(fTarget).SendMessage(&switchMsg);
			}
			break;
		}
	}
}

void SheetTabView::MouseMoved(BPoint where, uint32 transit, const BMessage* dragMessage)
{
	if (fDragTabIndex >= 0 && !fVisible.empty()) {
		int target = fDragTabIndex;
		for (size_t v = 0; v < fVisible.size(); v++) {
			float mid = (fVisible[v].rect.left + fVisible[v].rect.right) * 0.5f;
			if (where.x < mid) { target = fVisible[v].index; break; }
			target = fVisible[v].index + 1;
		}
		if (target != fDropTargetIndex) { fDropTargetIndex = target; Invalidate(); }
		return;
	}
	BView::MouseMoved(where, transit, dragMessage);
}

void SheetTabView::MouseUp(BPoint where)
{
	if (fDragTabIndex >= 0) {
		int from = fDragTabIndex, to = fDropTargetIndex;
		fDragTabIndex = -1; fDropTargetIndex = -1;
		Invalidate();
		if (fTarget && to >= 0 && to != from && to != from + 1) {
			BMessage mv(kMsgMoveSheetRequest);
			mv.AddInt32("from", from); mv.AddInt32("to", to);
			BMessenger(fTarget).SendMessage(&mv);
		}
	}
	BView::MouseUp(where);
}
