#pragma once

#include "ui/ui_ctx.h"

namespace hanabi {

Rc Card(UiCtx& c, int id, Rc r, bool hoverLift = true);

void SectionLabel(UiCtx& c, Rc r, const char* caps, const char* cn);

bool Toggle(UiCtx& c, int id, Rc r, bool& on, bool big = false);

bool Slider(UiCtx& c, int id, Rc labelRow, Rc track, float& v, float vmin, float vmax,
            const char* label, const char* unit, int decimals);

bool Segment(UiCtx& c, int id, Rc r, int& sel, const char* const* items, int n);

void Select(UiCtx& c, int id, Rc r, int& sel, const char* const* items, int n);

void SelectOverlay(UiCtx& c);

void CloseSelect(UiCtx& c);

bool Chip(UiCtx& c, int id, Rc r, bool& sel, const char* label, int icon);

bool Slots(UiCtx& c, int idBase, Rc r, int& sel, int n, int cols = 6);

void Dot(UiCtx& c, ImVec2 p, float rad, ImU32 col, float glowK);

}
