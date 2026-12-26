#pragma once
#include <cairo.h>

namespace hud {
// Construct the condensed technical faces in their original logical cells.
// Width and height are ink extents, not advances.
bool technical(cairo_t *cr,char code,int face,double width,double height);
}
