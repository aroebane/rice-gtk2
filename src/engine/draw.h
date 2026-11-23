/* Cairo helpers shared by the draw functions. SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RICEGTK2_DRAW_H
#define RICEGTK2_DRAW_H

#include <gtk/gtk.h>

#include "../core/theme.h"

/* The theme the engine loaded at startup; never NULL after theme_init. */
const rg_theme *rg_engine_theme(void);

cairo_t *rg_begin(GdkWindow *window, const GdkRectangle *area);
void rg_set(cairo_t *cr, rg_color c);
void rg_set_alpha(cairo_t *cr, rg_color c, double alpha);
/* A square-cornered rectangle; every rounded shape goes through rg_fill_corners. */
void rg_fill_rect(cairo_t *cr, double x, double y, double w, double h, rg_color c);
/* The same for a family's corners (see rg_corners). Sizes that do not fit on an edge are scaled by
 * one common factor, as CSS does. Chamfer and cut are both a diagonal. */
void rg_corners_path(
    cairo_t *cr, double x, double y, double w, double h, const ricedes_corners_t *c);
void rg_fill_corners(
    cairo_t *cr, double x, double y, double w, double h, ricedes_corners_t c, rg_color col);
void rg_stroke_corners(cairo_t *cr,
                       double x,
                       double y,
                       double w,
                       double h,
                       ricedes_corners_t c,
                       double bw,
                       rg_color col);
rg_color rg_from_gdk(const GdkColor *c);
/* Which sides of the rectangle are drawn, for the tab and gap helpers. */
enum { RG_TOP = 1, RG_RIGHT = 2, RG_BOTTOM = 4, RG_LEFT = 8, RG_ALL = 15 };

#endif
