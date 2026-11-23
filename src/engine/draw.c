/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "draw.h"

#include <math.h>

cairo_t *rg_begin(GdkWindow *window, const GdkRectangle *area)
{
    cairo_t *cr = gdk_cairo_create(window);
    if (area) {
        gdk_cairo_rectangle(cr, area);
        cairo_clip(cr);
    }
    cairo_set_line_width(cr, 1.0);
    cairo_set_antialias(cr, CAIRO_ANTIALIAS_DEFAULT);
    return cr;
}

void rg_set(cairo_t *cr, rg_color c)
{
    cairo_set_source_rgba(cr, c.r, c.g, c.b, c.a);
}
void rg_set_alpha(cairo_t *cr, rg_color c, double alpha)
{
    cairo_set_source_rgba(cr, c.r, c.g, c.b, c.a * alpha);
}

rg_color rg_from_gdk(const GdkColor *c)
{
    return (rg_color){c->red / 65535.0, c->green / 65535.0, c->blue / 65535.0, 1.0};
}

static void sizes(double w, double h, const ricedes_corners_t *c, double s[4])
{
    for (int i = 0; i < 4; ++i)
        s[i] = c->treatment[i] == RICEDES_TR_CAPSULE ? fmin(w, h) / 2
               : (c->treatment[i] == RICEDES_TR_SHARP || c->treatment[i] == RICEDES_TR_UNSET)
                   ? 0
                   : fmax(0, c->size[i]);
    const double sum[4] = {s[0] + s[1], s[1] + s[2], s[2] + s[3], s[3] + s[0]};
    const double len[4] = {w, h, w, h};
    double f = 1;
    for (int i = 0; i < 4; ++i)
        if (sum[i] > len[i] && sum[i] > 0)
            f = fmin(f, len[i] / sum[i]);
    for (int i = 0; i < 4; ++i)
        s[i] *= f;
}

static gboolean is_round(ricedes_treatment_t t)
{
    return t == RICEDES_TR_ROUNDED || t == RICEDES_TR_CAPSULE;
}

/* Corners in CSS order TL TR BR BL; the path runs clockwise from the top edge. */
static void path_sized(cairo_t *cr,
                       double x,
                       double y,
                       double w,
                       double h,
                       const ricedes_corners_t *c,
                       const double s[4])
{
    const double r = x + w, b = y + h;
    cairo_new_sub_path(cr);
    cairo_move_to(cr, x + s[0], y);
    cairo_line_to(cr, r - s[1], y);
    if (is_round(c->treatment[1]) && s[1] > 0)
        cairo_arc(cr, r - s[1], y + s[1], s[1], -G_PI / 2, 0);
    else
        cairo_line_to(cr, r, y + s[1]);
    cairo_line_to(cr, r, b - s[2]);
    if (is_round(c->treatment[2]) && s[2] > 0)
        cairo_arc(cr, r - s[2], b - s[2], s[2], 0, G_PI / 2);
    else
        cairo_line_to(cr, r - s[2], b);
    cairo_line_to(cr, x + s[3], b);
    if (is_round(c->treatment[3]) && s[3] > 0)
        cairo_arc(cr, x + s[3], b - s[3], s[3], G_PI / 2, G_PI);
    else
        cairo_line_to(cr, x, b - s[3]);
    cairo_line_to(cr, x, y + s[0]);
    if (is_round(c->treatment[0]) && s[0] > 0)
        cairo_arc(cr, x + s[0], y + s[0], s[0], G_PI, 3 * G_PI / 2);
    else
        cairo_line_to(cr, x + s[0], y);
    cairo_close_path(cr);
}

void rg_corners_path(
    cairo_t *cr, double x, double y, double w, double h, const ricedes_corners_t *c)
{
    double s[4];
    sizes(w, h, c, s);
    path_sized(cr, x, y, w, h, c, s);
}

void rg_fill_corners(
    cairo_t *cr, double x, double y, double w, double h, ricedes_corners_t c, rg_color col)
{
    rg_corners_path(cr, x, y, w, h, &c);
    rg_set(cr, col);
    cairo_fill(cr);
}

void rg_stroke_corners(cairo_t *cr,
                       double x,
                       double y,
                       double w,
                       double h,
                       ricedes_corners_t c,
                       double bw,
                       rg_color col)
{
    if (bw <= 0)
        return;
    double s[4];
    sizes(w, h, &c, s);
    cairo_save(cr);
    cairo_set_fill_rule(cr, CAIRO_FILL_RULE_EVEN_ODD);
    path_sized(cr, x, y, w, h, &c, s);
    /* The inner edge of the ring: every corner pulled in by the border width. */
    double in[4];
    for (int i = 0; i < 4; ++i)
        in[i] = fmax(0, s[i] - bw);
    path_sized(cr, x + bw, y + bw, w - 2 * bw, h - 2 * bw, &c, in);
    rg_set(cr, col);
    cairo_fill(cr);
    cairo_restore(cr);
}

void rg_fill_rect(cairo_t *cr, double x, double y, double w, double h, rg_color c)
{
    cairo_rectangle(cr, x, y, w, h);
    rg_set(cr, c);
    cairo_fill(cr);
}
