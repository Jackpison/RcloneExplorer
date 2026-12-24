#pragma once

#include "pch.h"

// Small movements that show where something came from. They are short, move
// pictures instead of widgets (so a frame costs one copy of an image), and are
// left out when the system asks for fewer animations, and over Remote Desktop.
namespace Motion {

bool wanted();

// The page of a stack fades in and rises a few pixels. Call it right after the
// page was changed. Clicks reach the page at once. `ground` is the theme colour
// behind the page.
void enter(QWidget *page, const char *ground);

// Every page change of the stack does that.
void animate(QStackedWidget *stack, const char *ground);

// The mouse wheel glides to where it would have jumped. Touchpads, which send
// small steps themselves, stay as they are. With `page` the wheel also works
// beside the area and over the page's title.
void smoothWheel(QAbstractScrollArea *area, QWidget *page = nullptr);

} // namespace Motion
