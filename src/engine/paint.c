/* SPDX-License-Identifier: GPL-3.0-or-later
 * One function per GtkStyleClass slot. A function returns early (or chains to the parent)
 * for the details it does not own, so nothing here draws a widget it was not asked about. */
#include "paint.h"

#include <math.h>
#include <string.h>

#include "draw.h"
#include "elements.h"

static GtkStyleClass *g_parent;

#define IS(d, name) ((d) && strcmp((d), (name)) == 0)
#define HAS(d, prefix) ((d) && strncmp((d), (prefix), strlen(prefix)) == 0)

static void sanitize(GdkWindow *w, gint *width, gint *height)
{
    if (*width == -1 && *height == -1)
        gdk_drawable_get_size(w, width, height);
    else if (*width == -1)
        gdk_drawable_get_size(w, width, NULL);
    else if (*height == -1)
        gdk_drawable_get_size(w, NULL, height);
}

static gboolean focused(GtkWidget *w)
{
    return w && gtk_widget_has_focus(w);
}

static rg_color fg_of(GtkStyle *s, GtkStateType st)
{
    return rg_from_gdk(&s->fg[st]);
}
static rg_color bg_of(GtkStyle *s, GtkStateType st)
{
    return rg_from_gdk(&s->bg[st]);
}

/* Control outline: the border color, washed out when the control is off. */
static rg_color outline_for(const rg_theme *t, GtkStateType st)
{
    return st == GTK_STATE_INSENSITIVE ? rg_disabled_fill(t, t->border) : t->border;
}

/* [Emphasis], [Control.<emphasis>] and [Element.<id>] ----------------------------------------- */

/* The override whose paint triple (function, detail, widget class) the call matches; the most
 * specific widget class wins. NULL if no [Element.<id>] names this call. */
static const rg_element_over *over_for(GtkWidget *w, const char *fn, const char *detail)
{
    const rg_theme *t = rg_engine_theme();
    const rg_element_over *best = NULL;
    guint depth = 0;
    for (guint i = 0; i < t->elements->len; ++i) {
        const rg_element_over *o = t->elements->pdata[i];
        const rg_element_def *def = rg_element_find(o->id);
        for (const rg_hook *h = def ? def->hooks : NULL; h && h->fn; ++h) {
            if (strcmp(h->fn, fn) != 0 || !detail || strcmp(h->detail, detail) != 0)
                continue;
            GType ty = g_type_from_name(h->widget);
            if (!ty || !w || !g_type_is_a(G_OBJECT_TYPE(w), ty))
                continue;
            if (!best || g_type_depth(ty) > depth) {
                best = o;
                depth = g_type_depth(ty);
            }
        }
    }
    return best;
}

typedef struct {
    rg_color fill, edge;
    int bw;
} look;

static rg_color none_color(void)
{
    return ricecol_from_rgba16(0, 0, 0, 0);
}

static gboolean has_slots(const rg_theme *t, rg_paint_emph e)
{
    for (int s = 0; s < RG_PS_COUNT; ++s)
        if (t->paint[e][s] != RG_ROLE_UNSET)
            return TRUE;
    return FALSE;
}

/* TRUE when the producer, the config or an [Element.<id>] changes how this family looks: only then
 * a paint that has a legacy look of its own leaves it. */
static gboolean look_active(const rg_theme *t, int fam, const rg_element_over *o)
{
    static const rg_paint_emph dflt[RG_EF_COUNT] = {
        RG_PE_OUTLINE, RG_PE_OUTLINE, RG_PE_OUTLINE, RG_PE_FLAT, RG_PE_FLAT};
    return o || t->emphasis[fam] != RG_EMPH_DEFAULT || has_slots(t, dflt[fam]);
}

static rg_color over_color(const rg_theme *t, const char *css, rg_color d)
{
    rg_color c;
    return css && rg_element_color(t, css, &c) ? c : d;
}

/* What one family paints in one state. It starts from the legacy fill and edge the caller computed
 * from the style, then applies, in order: the family's [Emphasis] (or the element's), the
 * producer's [Control.<emphasis>] slots for the state, the element's Fill and Border. `selected` is
 * a toggled button, the current tab, a hovered menu item or a selected row. */
static look look_of(const rg_theme *t,
                    int fam,
                    const rg_element_over *o,
                    GtkStateType st,
                    gboolean selected,
                    rg_color fill,
                    rg_color edge)
{
    static const rg_paint_emph dflt[RG_EF_COUNT] = {
        RG_PE_OUTLINE, RG_PE_OUTLINE, RG_PE_OUTLINE, RG_PE_FLAT, RG_PE_FLAT};
    const rg_emphasis em = o && o->emphasis != RG_EMPH_DEFAULT ? o->emphasis : t->emphasis[fam];
    const rg_paint_emph pe = em == RG_EMPH_FLAT      ? RG_PE_FLAT
                             : em == RG_EMPH_SOLID   ? RG_PE_SOLID
                             : em == RG_EMPH_OUTLINE ? RG_PE_OUTLINE
                                                     : dflt[fam];
    const gboolean off = st == GTK_STATE_INSENSITIVE,
                   hov = st == GTK_STATE_PRELIGHT && t->knobs.pointer_hover,
                   press = st == GTK_STATE_ACTIVE;
    const rg_color rest = pe == RG_PE_SOLID    ? t->primary
                          : pe == RG_PE_FLAT   ? t->base
                          : fam == RG_EF_INPUT ? t->base
                                               : t->button;
    look k = {fill, edge, t->shape.border_width};
    if (em != RG_EMPH_DEFAULT) {
        k.fill = pe == RG_PE_FLAT ? none_color() : rest;
        k.edge = pe == RG_PE_OUTLINE ? t->border : pe == RG_PE_SOLID ? t->primary : none_color();
        if (hov)
            k.fill = pe == RG_PE_FLAT ? rg_hover(t, t->button) : rg_state_fill(t, rest, TRUE);
        if (press)
            k.fill = rg_state_fill(t, rest, FALSE);
        if (selected)
            k.fill = pe == RG_PE_SOLID ? t->primary : t->container;
        if (off) {
            k.fill = pe == RG_PE_FLAT ? none_color() : rg_disabled_fill(t, rest);
            k.edge = pe == RG_PE_FLAT ? none_color() : rg_disabled_fill(t, k.edge);
        }
    }
    const rg_role *sl = t->paint[(unsigned)pe < RG_PE_COUNT ? pe : RG_PE_OUTLINE];
    if (off) {
        if (sl[RG_PS_DISABLED_FILL] != RG_ROLE_UNSET)
            k.fill = rg_role_color(t, sl[RG_PS_DISABLED_FILL], rest);
        if (sl[RG_PS_DISABLED_BORDER] != RG_ROLE_UNSET)
            k.edge = rg_role_color(t, sl[RG_PS_DISABLED_BORDER], rest);
    } else if (selected) {
        if (sl[RG_PS_SELECT_FILL] != RG_ROLE_UNSET)
            k.fill = rg_role_color(t, sl[RG_PS_SELECT_FILL], rest);
        if (sl[RG_PS_SELECT_BORDER] != RG_ROLE_UNSET)
            k.edge = rg_role_color(t, sl[RG_PS_SELECT_BORDER], rest);
        else if (t->knobs.selection_boundary && em == RG_EMPH_DEFAULT && has_slots(t, pe))
            k.edge = t->primary;
    } else if (press) {
        if (sl[RG_PS_PRESSED_FILL] != RG_ROLE_UNSET)
            k.fill = rg_role_color(t, sl[RG_PS_PRESSED_FILL], rest);
        if (sl[RG_PS_PRESSED_BORDER] != RG_ROLE_UNSET)
            k.edge = rg_role_color(t, sl[RG_PS_PRESSED_BORDER], rest);
    } else if (hov) {
        if (sl[RG_PS_HOVER_BORDER] != RG_ROLE_UNSET)
            k.edge = rg_role_color(t, sl[RG_PS_HOVER_BORDER], rest);
    } else if (sl[RG_PS_REST_BORDER] != RG_ROLE_UNSET) {
        k.edge = rg_role_color(t, sl[RG_PS_REST_BORDER], rest);
    }
    if (o) {
        rg_color f;
        if (o->fill && rg_element_color(t, o->fill, &f))
            k.fill = off     ? rg_disabled_fill(t, f)
                     : press ? rg_pressed(t, f)
                     : hov   ? rg_hover(t, f)
                             : f;
        if (o->border)
            k.edge = off ? rg_disabled_fill(t, over_color(t, o->border, k.edge))
                         : over_color(t, o->border, k.edge);
        /* The ring is drawn inside the box GTK 2 hands the engine, so a wider border than the
         * style's own thickness would paint over the widget's content. */
        if (o->border_width >= 0)
            k.bw = MIN(o->border_width, t->shape.border_width + 1);
    }
    return k;
}

/* The corners of a family's box: the design's, or the element's Radius. */
static ricedes_corners_t
corners_of(const rg_theme *t, int fam_design, const rg_element_over *o, double w, double h)
{
    if (!o || o->radius < 0)
        return rg_corners(t, fam_design, w, h);
    ricedes_corners_t c;
    for (int i = 0; i < 4; ++i) {
        c.treatment[i] = o->radius > 0 ? RICEDES_TR_ROUNDED : RICEDES_TR_SHARP;
        c.size[i] = o->radius;
    }
    return c;
}

/* A field that shares an edge with a button (a spin button's arrows, a combo box entry's arrow)
 * and that button are square on the shared side, so the pair reads as one control and the focus
 * ring never rounds into the seam. Corners run TL TR BR BL; the shared side is the end of the
 * text direction for the field and the start for the button. */
static void square_side(ricedes_corners_t *c, GtkWidget *widget, gboolean end)
{
    const gboolean rtl = widget && gtk_widget_get_direction(widget) == GTK_TEXT_DIR_RTL;
    const gboolean right = end != rtl;
    const int a = right ? 1 : 0, b = right ? 2 : 3;
    c->treatment[a] = c->treatment[b] = RICEDES_TR_SHARP;
    c->size[a] = c->size[b] = 0;
}

static ricedes_corners_t
field_corners(const rg_theme *t, const rg_element_over *o, GtkWidget *widget, double w, double h)
{
    ricedes_corners_t c = corners_of(t, RICEDES_INPUT, o, w, h);
    if (widget && (GTK_IS_SPIN_BUTTON(widget) ||
                   (GTK_IS_ENTRY(widget) && widget->parent && GTK_IS_COMBO_BOX(widget->parent))))
        square_side(&c, widget, TRUE);
    return c;
}

/* The button of a combo box entry. */
static gboolean is_entry_arrow(GtkWidget *widget)
{
    GtkWidget *p = widget ? gtk_widget_get_parent(widget) : NULL;
    return p && GTK_IS_COMBO_BOX(p) && GTK_IS_ENTRY(gtk_bin_get_child(GTK_BIN(p)));
}

/* What the notebook's selected tab last painted, kept for its focus ring. */
typedef struct {
    GdkRectangle r;
    GtkPositionType gap; /* the side that joins the page */
} tab_box;

/* A tab's corners: the design's tab family (or the element's Radius), but square on the side that
 * joins the page, so a tab never rounds into the page frame. Corners run TL TR BR BL. */
static ricedes_corners_t
tab_corners(const rg_theme *t, const rg_element_over *o, double w, double h, GtkPositionType gap)
{
    ricedes_corners_t c = corners_of(t, RICEDES_TAB, o, w, h);
    int a = 0, b = 0;
    switch (gap) {
    case GTK_POS_BOTTOM:
        a = 2, b = 3;
        break;
    case GTK_POS_TOP:
        a = 0, b = 1;
        break;
    case GTK_POS_RIGHT:
        a = 1, b = 2;
        break;
    default:
        a = 0, b = 3;
        break;
    }
    c.treatment[a] = c.treatment[b] = RICEDES_TR_SHARP;
    c.size[a] = c.size[b] = 0;
    return c;
}

/* The ring on a focused control. inset: the control's own edge turns to the focus colour and is as
 * wide as the focus ring (this engine's look); border: the edge turns to the focus colour at its
 * own width. Outer is read and reported but drawn as inset: GTK 2 clips a paint to the widget. */
static void focus_edge(const rg_theme *t, look *k, gboolean focus, gboolean off)
{
    if (!focus || off)
        return;
    k->edge = t->focus;
    if (t->knobs.focus_mode != RG_FOCUS_BORDER)
        k->bw = MAX(k->bw, 1);
}

/* Flat boxes -------------------------------------------------------------------- */

static void draw_flat_box(GtkStyle *style,
                          GdkWindow *window,
                          GtkStateType state,
                          GtkShadowType shadow,
                          GdkRectangle *area,
                          GtkWidget *widget,
                          const gchar *detail,
                          gint x,
                          gint y,
                          gint w,
                          gint h)
{
    const rg_theme *t = rg_engine_theme();
    if (IS(detail, "tooltip")) {
        sanitize(window, &w, &h);
        cairo_t *cr = rg_begin(window, area);
        rg_fill_corners(cr, x, y, w, h, rg_corners(t, RICEDES_TOOLTIP, w, h), t->button);
        rg_stroke_corners(
            cr, x, y, w, h, rg_corners(t, RICEDES_TOOLTIP, w, h), t->shape.border_width, t->border);
        cairo_destroy(cr);
        return;
    }
    if (IS(detail, "menuitem") || (HAS(detail, "menuitem") && state == GTK_STATE_PRELIGHT)) {
        if (state != GTK_STATE_PRELIGHT)
            return;
        sanitize(window, &w, &h);
        const rg_element_over *o = over_for(widget, "flat_box", detail);
        const look k = look_of(t, RG_EF_MENUITEM, o, state, TRUE, t->container, t->container);
        cairo_t *cr = rg_begin(window, area);
        rg_fill_corners(cr, x, y, w, h, corners_of(t, RICEDES_ROW, o, w, h), k.fill);
        cairo_destroy(cr);
        return;
    }
    if (IS(detail, "checkbutton") || IS(detail, "radiobutton")) /* no hover plate behind a check */
        return;
    if (IS(detail, "entry_bg")) {
        sanitize(window, &w, &h);
        const rg_element_over *o = over_for(widget, "flat_box", detail);
        const look k =
            look_of(t,
                    RG_EF_INPUT,
                    o,
                    state,
                    FALSE,
                    state == GTK_STATE_INSENSITIVE ? rg_disabled_fill(t, t->base) : t->base,
                    t->border);
        cairo_t *cr = rg_begin(window, area);
        rg_fill_corners(cr, x, y, w, h, field_corners(t, o, widget, w, h), k.fill);
        cairo_destroy(cr);
        return;
    }
    /* A selected row (a tree view's cell background) is the Row family's. */
    if (HAS(detail, "cell_") && state == GTK_STATE_SELECTED) {
        const rg_element_over *o = over_for(widget, "flat_box", detail);
        if (look_active(t, RG_EF_ROW, o)) {
            sanitize(window, &w, &h);
            const look k = look_of(t, RG_EF_ROW, o, state, TRUE, t->selection, t->selection);
            cairo_t *cr = rg_begin(window, area);
            rg_fill_rect(cr, x, y, w, h, k.fill);
            cairo_destroy(cr);
            return;
        }
    }
    g_parent->draw_flat_box(style, window, state, shadow, area, widget, detail, x, y, w, h);
}

/* Boxes ------------------------------------------------------------------------- */

static void box_button(GtkStyle *style,
                       cairo_t *cr,
                       GtkStateType st,
                       GtkShadowType shadow,
                       GtkWidget *widget,
                       const char *detail,
                       double x,
                       double y,
                       double w,
                       double h)
{
    const rg_theme *t = rg_engine_theme();
    const rg_element_over *o = over_for(widget, "box", detail);
    rg_color fill = bg_of(style, st);
    rg_color edge = outline_for(t, st);
    const gboolean on =
        IS(detail, "togglebutton") && shadow == GTK_SHADOW_IN && st != GTK_STATE_INSENSITIVE;
    if (on) {
        fill = t->container; /* "on" looks like a selected item */
        edge = t->container;
        if (st == GTK_STATE_PRELIGHT && t->knobs.pointer_hover)
            fill = rg_hover(t, fill);
    } else if (shadow == GTK_SHADOW_IN && st == GTK_STATE_ACTIVE) {
        fill = rg_pressed(t, bg_of(style, GTK_STATE_NORMAL));
    }
    if (IS(detail, "buttondefault") && st != GTK_STATE_INSENSITIVE)
        edge = t->accent;
    look k = look_of(t, RG_EF_BUTTON, o, st, on, fill, edge);
    focus_edge(t, &k, focused(widget), st == GTK_STATE_INSENSITIVE);
    ricedes_corners_t c = corners_of(t, RICEDES_BUTTON, o, w, h);
    if (is_entry_arrow(widget))
        square_side(&c, widget, FALSE);
    rg_fill_corners(cr, x, y, w, h, c, k.fill);
    rg_stroke_corners(cr, x, y, w, h, c, k.bw, k.edge);
}

/* Corners of a thin part (slider knob, progress bar). A family left at its default is a pill, and
 * a pill on so small a box is a circle; such a part takes the indicator radius, the design's
 * radius for small round parts. The engine cannot tell a default pill from one the design asks
 * for, so both are replaced; a radius below a pill is kept. */
static ricedes_corners_t part_corners(const rg_theme *t, ricedes_family_t fam, double w, double h)
{
    const ricedes_corners_t c = rg_corners(t, fam, w, h);
    const double half = fmin(w, h) / 2.0;
    for (int i = 0; i < 4; ++i)
        if (c.treatment[i] == RICEDES_TR_CAPSULE ||
            (c.treatment[i] == RICEDES_TR_ROUNDED && c.size[i] >= half))
            return rg_corners(t, RICEDES_INDICATOR, w, h);
    return c;
}

static void box_trough(GtkStyle *style,
                       cairo_t *cr,
                       GtkStateType st,
                       GtkWidget *widget,
                       double x,
                       double y,
                       double w,
                       double h)
{
    const rg_theme *t = rg_engine_theme();
    if (widget && GTK_IS_SCALE(widget)) {
        /* As in rice-gtk3 and rice-gtk4: a square-cornered groove ScaleThickness = indicator/4. */
        const double th = MAX(t->shape.indicator_size / 4, 2);
        const gboolean horiz = w >= h;
        rg_color c = t->track_set ? t->track : rg_mix(t->window, t->text, 0.18);
        if (horiz)
            rg_fill_rect(cr, x, y + (h - th) / 2, w, th, c);
        else
            rg_fill_rect(cr, x + (w - th) / 2, y, th, h, c);
        return;
    }
    if (widget && GTK_IS_PROGRESS_BAR(widget)) {
        rg_fill_corners(cr,
                        x,
                        y,
                        w,
                        h,
                        part_corners(t, RICEDES_PROGRESS, w, h),
                        t->track_set ? t->track : rg_mix(t->window, t->text, 0.14));
        return;
    }
    /* A scrollbar's trough paints nothing, as in rice-gtk3 and rice-gtk4: the bar is only the hit
     * area round the thumb, and a painted strip would cover the edge of what it sits beside. */
    (void)cr;
    (void)style;
    (void)st;
    (void)x;
    (void)y;
    (void)w;
    (void)h;
}

static void draw_box(GtkStyle *style,
                     GdkWindow *window,
                     GtkStateType state,
                     GtkShadowType shadow,
                     GdkRectangle *area,
                     GtkWidget *widget,
                     const gchar *detail,
                     gint x,
                     gint y,
                     gint w,
                     gint h)
{
    const rg_theme *t = rg_engine_theme();
    sanitize(window, &w, &h);
    cairo_t *cr = rg_begin(window, area);
    if (IS(detail, "button") || IS(detail, "buttondefault") || IS(detail, "togglebutton") ||
        IS(detail, "optionmenu")) {
        box_button(style, cr, state, shadow, widget, detail, x, y, w, h);
    } else if (HAS(detail, "spinbutton")) {
        rg_color c = bg_of(style, state);
        rg_fill_rect(cr, x, y, w, h, c);
        rg_set(cr, outline_for(t, state));
        cairo_rectangle(cr, x, y, t->shape.border_width, h);
        cairo_fill(cr);
    } else if (HAS(detail, "trough")) {
        box_trough(style, cr, state, widget, x, y, w, h);
    } else if (IS(detail, "bar")) {
        rg_fill_corners(cr,
                        x,
                        y,
                        w,
                        h,
                        part_corners(t, RICEDES_PROGRESS, w, h),
                        state == GTK_STATE_INSENSITIVE ? t->disabled_strong : t->primary);
    } else if (IS(detail, "menu")) {
        rg_fill_corners(
            cr, x, y, w, h, rg_corners(t, RICEDES_MENU, w, h), bg_of(style, GTK_STATE_NORMAL));
        rg_stroke_corners(
            cr, x, y, w, h, rg_corners(t, RICEDES_MENU, w, h), t->shape.border_width, t->border);
    } else if (IS(detail, "menuitem")) {
        if (state == GTK_STATE_PRELIGHT) {
            const rg_element_over *o = over_for(widget, "box", detail);
            const look k = look_of(t, RG_EF_MENUITEM, o, state, TRUE, t->container, t->container);
            rg_fill_corners(cr, x, y, w, h, corners_of(t, RICEDES_ROW, o, w, h), k.fill);
        }
    } else if (IS(detail, "menubar") || IS(detail, "toolbar") || IS(detail, "handlebox_bin") ||
               IS(detail, "dockitem_bin")) {
        rg_fill_rect(cr, x, y, w, h, t->window);
    } else if (HAS(detail, "hscrollbar") || HAS(detail, "vscrollbar")) {
        /* Nothing: a scrollbar is transparent where its thumb is not. */
    } else if (IS(detail, "notebook")) {
        rg_fill_rect(cr, x, y, w, h, t->window);
    } else {
        rg_fill_rect(cr, x, y, w, h, bg_of(style, state));
    }
    cairo_destroy(cr);
}

/* Shadows ----------------------------------------------------------------------- */

static void draw_shadow(GtkStyle *style,
                        GdkWindow *window,
                        GtkStateType state,
                        GtkShadowType shadow,
                        GdkRectangle *area,
                        GtkWidget *widget,
                        const gchar *detail,
                        gint x,
                        gint y,
                        gint w,
                        gint h)
{
    const rg_theme *t = rg_engine_theme();
    (void)style;
    if (shadow == GTK_SHADOW_NONE)
        return;
    sanitize(window, &w, &h);
    cairo_t *cr = rg_begin(window, area);
    const rg_element_over *o = over_for(widget, "shadow", detail);
    const gboolean field = IS(detail, "entry") || IS(detail, "spinbutton");
    look k = {t->base, outline_for(t, state), t->shape.border_width};
    if (field) {
        k = look_of(t, RG_EF_INPUT, o, state, FALSE, k.fill, k.edge);
        if (focused(widget) && state != GTK_STATE_INSENSITIVE) {
            k.edge = t->focus;
            if (t->knobs.focus_mode != RG_FOCUS_BORDER)
                k.bw = MAX(k.bw, t->shape.focus_width > 1 ? 2 : 1);
        }
    }
    rg_color edge = k.edge;
    int bw = k.bw;
    rg_stroke_corners(cr,
                      x,
                      y,
                      w,
                      h,
                      field ? field_corners(t, o, widget, w, h)
                            : corners_of(t, RICEDES_INPUT, NULL, w, h),
                      bw,
                      edge);
    cairo_destroy(cr);
}

/* Lines ------------------------------------------------------------------------- */

static void draw_hline(GtkStyle *style,
                       GdkWindow *window,
                       GtkStateType state,
                       GdkRectangle *area,
                       GtkWidget *widget,
                       const gchar *detail,
                       gint x1,
                       gint x2,
                       gint y)
{
    const rg_theme *t = rg_engine_theme();
    (void)style;
    (void)widget;
    (void)detail;
    cairo_t *cr = rg_begin(window, area);
    rg_set_alpha(cr, outline_for(t, state), 0.7);
    cairo_rectangle(cr, MIN(x1, x2), y, abs(x2 - x1) + 1, 1);
    cairo_fill(cr);
    cairo_destroy(cr);
}

static void draw_vline(GtkStyle *style,
                       GdkWindow *window,
                       GtkStateType state,
                       GdkRectangle *area,
                       GtkWidget *widget,
                       const gchar *detail,
                       gint y1,
                       gint y2,
                       gint x)
{
    const rg_theme *t = rg_engine_theme();
    (void)style;
    (void)widget;
    (void)detail;
    cairo_t *cr = rg_begin(window, area);
    rg_set_alpha(cr, outline_for(t, state), 0.7);
    cairo_rectangle(cr, x, MIN(y1, y2), 1, abs(y2 - y1) + 1);
    cairo_fill(cr);
    cairo_destroy(cr);
}

/* Check and option -------------------------------------------------------------- */

static void draw_tick(cairo_t *cr, double x, double y, double s, rg_color c)
{
    cairo_set_line_width(cr, fmax(1.5, s / 8.0));
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_move_to(cr, x + s * 0.24, y + s * 0.54);
    cairo_line_to(cr, x + s * 0.44, y + s * 0.74);
    cairo_line_to(cr, x + s * 0.78, y + s * 0.28);
    rg_set(cr, c);
    cairo_stroke(cr);
}

static void draw_check(GtkStyle *style,
                       GdkWindow *window,
                       GtkStateType state,
                       GtkShadowType shadow,
                       GdkRectangle *area,
                       GtkWidget *widget,
                       const gchar *detail,
                       gint x,
                       gint y,
                       gint w,
                       gint h)
{
    const rg_theme *t = rg_engine_theme();
    (void)widget;
    (void)detail;
    sanitize(window, &w, &h);
    const double s = fmin(w, h), px = x + (w - s) / 2, py = y + (h - s) / 2;
    const gboolean on = shadow == GTK_SHADOW_IN, mixed = shadow == GTK_SHADOW_ETCHED_IN;
    const gboolean off = state == GTK_STATE_INSENSITIVE;
    cairo_t *cr = rg_begin(window, area);
    const ricedes_corners_t r = rg_corners(t, RICEDES_CHECK, s, s);
    if (on || mixed) {
        rg_color fill = off ? t->disabled_strong
                            : (state == GTK_STATE_PRELIGHT ? rg_hover(t, t->primary) : t->primary);
        rg_fill_corners(cr, px, py, s, s, r, fill);
        if (mixed) {
            rg_set(cr, t->primary_text);
            cairo_rectangle(cr, px + s * 0.25, py + s / 2 - 1, s * 0.5, 2);
            cairo_fill(cr);
        } else {
            draw_tick(cr, px, py, s, off ? rg_disabled_text(t, t->primary_text) : t->primary_text);
        }
    } else {
        rg_fill_corners(cr,
                        px,
                        py,
                        s,
                        s,
                        r,
                        off ? rg_disabled_fill(t, t->base)
                            : (state == GTK_STATE_PRELIGHT ? rg_hover(t, t->base) : t->base));
        rg_stroke_corners(cr,
                          px,
                          py,
                          s,
                          s,
                          r,
                          t->shape.border_width,
                          off ? rg_disabled_fill(t, t->border) : t->border);
    }
    (void)style;
    cairo_destroy(cr);
}

static void draw_option(GtkStyle *style,
                        GdkWindow *window,
                        GtkStateType state,
                        GtkShadowType shadow,
                        GdkRectangle *area,
                        GtkWidget *widget,
                        const gchar *detail,
                        gint x,
                        gint y,
                        gint w,
                        gint h)
{
    const rg_theme *t = rg_engine_theme();
    (void)widget;
    (void)detail;
    (void)style;
    sanitize(window, &w, &h);
    const double s = fmin(w, h), px = x + (w - s) / 2.0, py = y + (h - s) / 2.0;
    const gboolean on = shadow == GTK_SHADOW_IN, off = state == GTK_STATE_INSENSITIVE;
    cairo_t *cr = rg_begin(window, area);
    /* The design's radio corners: round when the design says so, square when it does not. */
    const ricedes_corners_t rc = rg_corners(t, RICEDES_RADIO, s, s);
    if (on) {
        rg_fill_corners(cr,
                        px,
                        py,
                        s,
                        s,
                        rc,
                        off ? t->disabled_strong
                            : (state == GTK_STATE_PRELIGHT ? rg_hover(t, t->primary) : t->primary));
        const double d = fmax(s * 0.38, 2), o = (s - d) / 2;
        rg_fill_corners(cr,
                        px + o,
                        py + o,
                        d,
                        d,
                        rg_corners(t, RICEDES_RADIO, d, d),
                        off ? rg_disabled_text(t, t->primary_text) : t->primary_text);
    } else {
        rg_fill_corners(cr,
                        px,
                        py,
                        s,
                        s,
                        rc,
                        off ? rg_disabled_fill(t, t->base)
                            : (state == GTK_STATE_PRELIGHT ? rg_hover(t, t->base) : t->base));
        rg_stroke_corners(cr,
                          px,
                          py,
                          s,
                          s,
                          rc,
                          t->shape.border_width,
                          off ? rg_disabled_fill(t, t->border) : t->border);
    }
    cairo_destroy(cr);
}

/* Arrows ------------------------------------------------------------------------ */

static void draw_arrow(GtkStyle *style,
                       GdkWindow *window,
                       GtkStateType state,
                       GtkShadowType shadow,
                       GdkRectangle *area,
                       GtkWidget *widget,
                       const gchar *detail,
                       GtkArrowType arrow,
                       gboolean fill,
                       gint x,
                       gint y,
                       gint w,
                       gint h)
{
    (void)shadow;
    (void)widget;
    (void)detail;
    (void)fill;
    if (arrow == GTK_ARROW_NONE)
        return;
    sanitize(window, &w, &h);
    const double s = fmin(w, h) * 0.5; /* the triangle is half the box: the box is padded already */
    const double cx = x + w / 2.0, cy = y + h / 2.0;
    cairo_t *cr = rg_begin(window, area);
    rg_color c = fg_of(style, state);
    rg_set(cr, c);
    switch (arrow) {
    case GTK_ARROW_UP:
        cairo_move_to(cr, cx - s, cy + s / 2);
        cairo_line_to(cr, cx + s, cy + s / 2);
        cairo_line_to(cr, cx, cy - s / 2);
        break;
    case GTK_ARROW_DOWN:
        cairo_move_to(cr, cx - s, cy - s / 2);
        cairo_line_to(cr, cx + s, cy - s / 2);
        cairo_line_to(cr, cx, cy + s / 2);
        break;
    case GTK_ARROW_LEFT:
        cairo_move_to(cr, cx + s / 2, cy - s);
        cairo_line_to(cr, cx + s / 2, cy + s);
        cairo_line_to(cr, cx - s / 2, cy);
        break;
    default:
        cairo_move_to(cr, cx - s / 2, cy - s);
        cairo_line_to(cr, cx - s / 2, cy + s);
        cairo_line_to(cr, cx + s / 2, cy);
        break;
    }
    cairo_close_path(cr);
    cairo_fill(cr);
    cairo_destroy(cr);
}

static void draw_tab(GtkStyle *style,
                     GdkWindow *window,
                     GtkStateType state,
                     GtkShadowType shadow,
                     GdkRectangle *area,
                     GtkWidget *widget,
                     const gchar *detail,
                     gint x,
                     gint y,
                     gint w,
                     gint h)
{
    /* The option menu's double arrow, drawn as one down triangle. */
    draw_arrow(
        style, window, state, shadow, area, widget, detail, GTK_ARROW_DOWN, TRUE, x, y, w, h);
}

/* Sliders ----------------------------------------------------------------------- */

static void draw_slider(GtkStyle *style,
                        GdkWindow *window,
                        GtkStateType state,
                        GtkShadowType shadow,
                        GdkRectangle *area,
                        GtkWidget *widget,
                        const gchar *detail,
                        gint x,
                        gint y,
                        gint w,
                        gint h,
                        GtkOrientation orientation)
{
    const rg_theme *t = rg_engine_theme();
    (void)style;
    (void)shadow;
    (void)orientation;
    sanitize(window, &w, &h);
    cairo_t *cr = rg_begin(window, area);
    const gboolean scale =
        (widget && GTK_IS_SCALE(widget)) || HAS(detail, "hscale") || HAS(detail, "vscale");
    if (scale) {
        const double s = fmin(w, h), kx = x + (w - s) / 2.0, ky = y + (h - s) / 2.0;
        rg_color c = state == GTK_STATE_INSENSITIVE ? t->disabled_strong
                     : state == GTK_STATE_ACTIVE    ? rg_pressed(t, t->primary)
                     : state == GTK_STATE_PRELIGHT  ? rg_hover(t, t->primary)
                                                    : t->primary;
        rg_fill_corners(cr, kx, ky, s, s, part_corners(t, RICEDES_SLIDER, s, s), c);
    } else {
        /* Scrollbar thumb: the bar is exactly as thick as the thumb (ScrollBarWidth/2, set in the
         * rc), so the thumb fills it, with the corners of a button. Nothing else is painted: the
         * trough is transparent. */
        rg_color c = state == GTK_STATE_ACTIVE     ? t->thumb_active
                     : state == GTK_STATE_PRELIGHT ? t->thumb_hover
                                                   : t->thumb;
        if (state == GTK_STATE_INSENSITIVE)
            c = rg_disabled_fill(t, c);
        rg_fill_corners(cr, x, y, w, h, rg_corners(t, RICEDES_BUTTON, w, h), c);
    }
    cairo_destroy(cr);
}

/* Handles and grips ------------------------------------------------------------- */

static void dots(cairo_t *cr, double cx, double cy, gboolean horiz, rg_color c)
{
    rg_set(cr, c);
    for (int i = -1; i <= 1; ++i) {
        cairo_rectangle(cr, (horiz ? cx + i * 5 : cx) - 1, (horiz ? cy : cy + i * 5) - 1, 2, 2);
        cairo_fill(cr);
    }
}

static void draw_handle(GtkStyle *style,
                        GdkWindow *window,
                        GtkStateType state,
                        GtkShadowType shadow,
                        GdkRectangle *area,
                        GtkWidget *widget,
                        const gchar *detail,
                        gint x,
                        gint y,
                        gint w,
                        gint h,
                        GtkOrientation orientation)
{
    const rg_theme *t = rg_engine_theme();
    (void)style;
    (void)shadow;
    (void)widget;
    (void)detail;
    sanitize(window, &w, &h);
    cairo_t *cr = rg_begin(window, area);
    dots(cr,
         x + w / 2.0,
         y + h / 2.0,
         orientation == GTK_ORIENTATION_HORIZONTAL,
         outline_for(t, state));
    cairo_destroy(cr);
}

static void draw_resize_grip(GtkStyle *style,
                             GdkWindow *window,
                             GtkStateType state,
                             GdkRectangle *area,
                             GtkWidget *widget,
                             const gchar *detail,
                             GdkWindowEdge edge,
                             gint x,
                             gint y,
                             gint w,
                             gint h)
{
    const rg_theme *t = rg_engine_theme();
    (void)style;
    (void)widget;
    (void)detail;
    if (edge != GDK_WINDOW_EDGE_SOUTH_EAST)
        return;
    cairo_t *cr = rg_begin(window, area);
    rg_set(cr, outline_for(t, state));
    const double r = x + w - 2, b = y + h - 2;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j <= i; ++j) {
            cairo_rectangle(cr, r - j * 4 - 1, b - (i - j) * 4 - 1, 2, 2);
            cairo_fill(cr);
        }
    cairo_destroy(cr);
}

/* Focus ------------------------------------------------------------------------- */

/* The ring of a focused scale hugs the knob, drawn the way the knob is: the knob's corners, grown
 * by the ring's reach. GTK 2 hands the engine the whole trough instead. */
static void
scale_ring(cairo_t *cr, const rg_theme *t, GtkWidget *widget, int x, int y, int w, int h)
{
    GtkRange *range = (GtkRange *)widget;
    int start = 0, end = 0, thick = 0;
    gtk_range_get_slider_range(range, &start, &end);
    gtk_widget_style_get(widget, "slider-width", &thick, NULL);
    const gboolean horiz = w >= h;
    const double len = end - start, s = fmin(len, thick);
    const double cx = horiz ? widget->allocation.x + start + len / 2.0 : x + w / 2.0;
    const double cy = horiz ? y + h / 2.0 : widget->allocation.y + start + len / 2.0;
    const int fw = MIN(t->shape.focus_width, 2);
    /* Room to grow before the widget's own edge; the ring never outgrows it. */
    const double room =
        (horiz ? widget->allocation.height : widget->allocation.width) / 2.0 - s / 2.0;
    const double grow = fmin(fw + MAX(t->shape.focus_offset, 0), MAX(room, fw));
    ricedes_corners_t c = part_corners(t, RICEDES_SLIDER, s, s);
    for (int i = 0; i < 4; ++i)
        if (c.size[i] > 0)
            c.size[i] += grow;
    rg_stroke_corners(
        cr, cx - s / 2.0 - grow, cy - s / 2.0 - grow, s + 2 * grow, s + 2 * grow, c, fw, t->focus);
}

static void draw_focus(GtkStyle *style,
                       GdkWindow *window,
                       GtkStateType state,
                       GdkRectangle *area,
                       GtkWidget *widget,
                       const gchar *detail,
                       gint x,
                       gint y,
                       gint w,
                       gint h)
{
    const rg_theme *t = rg_engine_theme();
    (void)style;
    (void)state;
    /* Buttons, entries and ranges show focus on their own edge (see the box and shadow code). */
    if (IS(detail, "button") || IS(detail, "entry") || IS(detail, "spinbutton") ||
        IS(detail, "scale") || IS(detail, "slider"))
        return;
    if (widget && (GTK_IS_BUTTON(widget) || GTK_IS_ENTRY(widget)) && !GTK_IS_CHECK_BUTTON(widget))
        return;
    sanitize(window, &w, &h);
    if (t->shape.focus_width <= 0)
        return;
    if (widget && IS(detail, "trough") && GTK_IS_SCALE(widget)) {
        cairo_t *rc = rg_begin(window, area);
        scale_ring(rc, t, widget, x, y, w, h);
        cairo_destroy(rc);
        return;
    }
    /* The ring takes the corners of the element it encloses, so it never rounds where the element
     * is square; only a ring with no element of its own reads the focus family. */
    ricedes_family_t fam = RICEDES_FOCUS;
    const tab_box *tab_ring = NULL;
    if (IS(detail, "treeview") || IS(detail, "icon_view") || IS(detail, "iconview") ||
        (detail && !strncmp(detail, "cell", 4)))
        fam = RICEDES_ROW;
    /* GTK 2 draws these around the label, not around the element; the ring belongs on the
     * element, as in rice-gtk3 and rice-gtk4. */
    if (widget && IS(detail, "checkbutton")) {
        const int b = (int)gtk_container_get_border_width(GTK_CONTAINER(widget));
        x = widget->allocation.x + b;
        y = widget->allocation.y + b;
        w = widget->allocation.width - 2 * b;
        h = widget->allocation.height - 2 * b;
        fam =
            RICEDES_CHECK; /* the whole row, not a round dot: a radio button's ring is not a pill */
    } else if (widget && IS(detail, "expander") && GTK_IS_EXPANDER(widget)) {
        const int left =
            widget->allocation.x + (int)gtk_container_get_border_width(GTK_CONTAINER(widget));
        if (left < x) {
            w += x - left;
            x = left;
        }
    } else if (widget && IS(detail, "tab") && GTK_IS_NOTEBOOK(widget)) {
        const tab_box *tb = g_object_get_data((GObject *)widget, "rice-gtk2-tab");
        if (tb && x >= tb->r.x && y >= tb->r.y && x + w <= tb->r.x + tb->r.width + 4 &&
            y + h <= tb->r.y + tb->r.height + 4) {
            /* The tab's own box, drawn the way the tab is, and kept off the page frame. */
            const int edge = MAX(t->shape.border_width, 1);
            x = tb->r.x;
            y = tb->r.y;
            w = tb->r.width;
            h = tb->r.height;
            switch (tb->gap) {
            case GTK_POS_BOTTOM:
                h -= edge;
                break;
            case GTK_POS_TOP:
                y += edge;
                h -= edge;
                break;
            case GTK_POS_RIGHT:
                w -= edge;
                break;
            default:
                x += edge;
                w -= edge;
                break;
            }
            tab_ring = tb;
        }
    }
    if (w <= 0 || h <= 0)
        return;
    cairo_t *cr = rg_begin(window, area);
    const int fw = MIN(t->shape.focus_width, 2);
    const ricedes_corners_t rc =
        tab_ring ? tab_corners(t, over_for(widget, "extension", detail), w, h, tab_ring->gap)
                 : rg_corners(t, fam, w, h);
    rg_stroke_corners(cr, x, y, w, h, rc, fw, t->focus);
    cairo_destroy(cr);
}

/* Text -------------------------------------------------------------------------- */

/* The Text of the [Element.<id>] whose widget class holds this label (the label itself, or any
 * ancestor): GTK 2 paints a label with gtk_paint_layout on the label, not on the button around it,
 * so the element is found by walking up. The deepest widget class wins. */
static const rg_element_over *text_over_for(GtkWidget *w)
{
    const rg_theme *t = rg_engine_theme();
    const rg_element_over *best = NULL;
    guint depth = 0;
    for (GtkWidget *p = w; p && t->elements->len; p = gtk_widget_get_parent(p)) {
        for (guint i = 0; i < t->elements->len; ++i) {
            const rg_element_over *o = t->elements->pdata[i];
            const rg_element_def *def = o->text ? rg_element_find(o->id) : NULL;
            for (const rg_hook *h = def ? def->hooks : NULL; h && h->fn; ++h) {
                GType ty = g_type_from_name(h->widget);
                if (ty && g_type_is_a(G_OBJECT_TYPE(p), ty) &&
                    (!best || g_type_depth(ty) > depth)) {
                    best = o;
                    depth = g_type_depth(ty);
                }
            }
        }
        if (best)
            return best;
    }
    return NULL;
}

static void draw_layout(GtkStyle *style,
                        GdkWindow *window,
                        GtkStateType state,
                        gboolean use_text,
                        GdkRectangle *area,
                        GtkWidget *widget,
                        const gchar *detail,
                        gint x,
                        gint y,
                        PangoLayout *layout)
{
    const rg_theme *t = rg_engine_theme();
    const rg_element_over *o = IS(detail, "label") ? text_over_for(widget) : NULL;
    rg_color c;
    if (!o || state == GTK_STATE_INSENSITIVE || !rg_element_color(t, o->text, &c)) {
        g_parent->draw_layout(style, window, state, use_text, area, widget, detail, x, y, layout);
        return;
    }
    /* The parent draws with the style's own colour: hand it ours for this one call. */
    GdkColor *slot = use_text ? &style->text[state] : &style->fg[state];
    const GdkColor saved = *slot;
    slot->red = (guint16)(c.r * 65535.0 + 0.5);
    slot->green = (guint16)(c.g * 65535.0 + 0.5);
    slot->blue = (guint16)(c.b * 65535.0 + 0.5);
    g_parent->draw_layout(style, window, state, use_text, area, widget, detail, x, y, layout);
    *slot = saved;
}

/* Notebook ---------------------------------------------------------------------- */

static void draw_extension(GtkStyle *style,
                           GdkWindow *window,
                           GtkStateType state,
                           GtkShadowType shadow,
                           GdkRectangle *area,
                           GtkWidget *widget,
                           const gchar *detail,
                           gint x,
                           gint y,
                           gint w,
                           gint h,
                           GtkPositionType gap_side)
{
    const rg_theme *t = rg_engine_theme();
    (void)shadow;
    if (!IS(detail, "tab")) {
        g_parent->draw_extension(
            style, window, state, shadow, area, widget, detail, x, y, w, h, gap_side);
        return;
    }
    sanitize(window, &w, &h);
    cairo_t *cr = rg_begin(window, area);
    const gboolean selected = state == GTK_STATE_NORMAL;
    if (selected) {
        /* GTK 2 gives the current tab the thickness of the page frame on top of the others, so it
         * stands taller and overlaps its surroundings; paint it the size of the rest. */
        const int th = style->ythickness, tw = style->xthickness;
        switch (gap_side) {
        case GTK_POS_BOTTOM:
            y += th;
            h -= th;
            break;
        case GTK_POS_TOP:
            h -= th;
            break;
        case GTK_POS_RIGHT:
            x += tw;
            w -= tw;
            break;
        default:
            w -= tw;
            break;
        }
        if (w <= 0 || h <= 0) {
            cairo_destroy(cr);
            return;
        }
    }
    if (selected && widget && GTK_IS_NOTEBOOK(widget)) {
        tab_box *tab = g_object_get_data((GObject *)widget, "rice-gtk2-tab");
        if (!tab) {
            tab = g_new0(tab_box, 1);
            g_object_set_data_full((GObject *)widget, "rice-gtk2-tab", tab, g_free);
        }
        tab->r = (GdkRectangle){x, y, w, h};
        tab->gap = gap_side;
    }
    rg_color fill =
        selected ? t->container
                 : (state == GTK_STATE_PRELIGHT && t->knobs.pointer_hover ? rg_hover(t, t->window)
                                                                          : t->window);
    const rg_element_over *o = over_for(widget, "extension", detail);
    if (look_active(t, RG_EF_TAB, o))
        fill = look_of(t, RG_EF_TAB, o, selected ? GTK_STATE_ACTIVE : state, selected, fill, fill)
                   .fill;
    const ricedes_corners_t corners = tab_corners(t, o, w, h, gap_side);
    rg_fill_corners(cr, x, y, w, h, corners, fill);
    if (selected) {
        /* The selection mark: an accent line along the edge away from the page, inside the tab
         * and clipped to its corners. */
        const double bar = MAX(t->shape.border_width, 2);
        cairo_save(cr);
        rg_corners_path(cr, x, y, w, h, &corners);
        cairo_clip(cr);
        rg_set(cr, t->accent);
        switch (gap_side) {
        case GTK_POS_BOTTOM:
            cairo_rectangle(cr, x, y, w, bar);
            break;
        case GTK_POS_TOP:
            cairo_rectangle(cr, x, y + h - bar, w, bar);
            break;
        case GTK_POS_RIGHT:
            cairo_rectangle(cr, x, y, bar, h);
            break;
        default:
            cairo_rectangle(cr, x + w - bar, y, bar, h);
            break;
        }
        cairo_fill(cr);
        cairo_restore(cr);
    }
    cairo_destroy(cr);
}

/* The notebook's page frame, unbroken: GTK 2 opens a gap in it under the current tab so the tab
 * runs into the page, which here would draw the tab over the frame. */
static void page_frame(cairo_t *cr, const rg_theme *t, double x, double y, double w, double h)
{
    const double b = t->shape.border_width;
    rg_set(cr, t->border);
    cairo_rectangle(cr, x, y, w, b);
    cairo_rectangle(cr, x, y + h - b, w, b);
    cairo_rectangle(cr, x, y, b, h);
    cairo_rectangle(cr, x + w - b, y, b, h);
    cairo_fill(cr);
}

static void draw_box_gap(GtkStyle *style,
                         GdkWindow *window,
                         GtkStateType state,
                         GtkShadowType shadow,
                         GdkRectangle *area,
                         GtkWidget *widget,
                         const gchar *detail,
                         gint x,
                         gint y,
                         gint w,
                         gint h,
                         GtkPositionType gap_side,
                         gint gap_x,
                         gint gap_width)
{
    const rg_theme *t = rg_engine_theme();
    (void)gap_side;
    (void)gap_x;
    (void)gap_width;
    (void)style;
    (void)state;
    (void)widget;
    (void)detail;
    sanitize(window, &w, &h);
    cairo_t *cr = rg_begin(window, area);
    if (shadow != GTK_SHADOW_NONE) {
        rg_fill_rect(cr, x, y, w, h, t->window);
        page_frame(cr, t, x, y, w, h);
    }
    cairo_destroy(cr);
}

static void draw_shadow_gap(GtkStyle *style,
                            GdkWindow *window,
                            GtkStateType state,
                            GtkShadowType shadow,
                            GdkRectangle *area,
                            GtkWidget *widget,
                            const gchar *detail,
                            gint x,
                            gint y,
                            gint w,
                            gint h,
                            GtkPositionType gap_side,
                            gint gap_x,
                            gint gap_width)
{
    const rg_theme *t = rg_engine_theme();
    (void)gap_side;
    (void)gap_x;
    (void)gap_width;
    (void)style;
    (void)state;
    (void)widget;
    (void)detail;
    sanitize(window, &w, &h);
    if (shadow == GTK_SHADOW_NONE)
        return;
    cairo_t *cr = rg_begin(window, area);
    page_frame(cr, t, x, y, w, h);
    cairo_destroy(cr);
}

/* Expanders --------------------------------------------------------------------- */

static void draw_expander(GtkStyle *style,
                          GdkWindow *window,
                          GtkStateType state,
                          GdkRectangle *area,
                          GtkWidget *widget,
                          const gchar *detail,
                          gint x,
                          gint y,
                          GtkExpanderStyle style_kind)
{
    (void)widget;
    (void)detail;
    /* x,y is the centre. Collapsed points right; expanded points down; the semi states lean
     * between. */
    double turn;
    switch (style_kind) {
    case GTK_EXPANDER_COLLAPSED:
        turn = 0;
        break;
    case GTK_EXPANDER_SEMI_COLLAPSED:
        turn = G_PI / 6;
        break;
    case GTK_EXPANDER_SEMI_EXPANDED:
        turn = G_PI / 3;
        break;
    default:
        turn = G_PI / 2;
        break;
    }
    cairo_t *cr = rg_begin(window, area);
    cairo_translate(cr, x, y);
    cairo_rotate(cr, turn);
    const double s = 4.5;
    cairo_move_to(cr, -s / 2, -s);
    cairo_line_to(cr, -s / 2, s);
    cairo_line_to(cr, s, 0);
    cairo_close_path(cr);
    rg_set(cr,
           state == GTK_STATE_INSENSITIVE
               ? rg_disabled_text(rg_engine_theme(), fg_of(style, GTK_STATE_NORMAL))
               : fg_of(style, state));
    cairo_fill(cr);
    cairo_destroy(cr);
}

void rg_paint_install(GtkStyleClass *k, GtkStyleClass *parent)
{
    g_parent = parent;
    k->draw_flat_box = draw_flat_box;
    k->draw_box = draw_box;
    k->draw_shadow = draw_shadow;
    k->draw_hline = draw_hline;
    k->draw_vline = draw_vline;
    k->draw_check = draw_check;
    k->draw_option = draw_option;
    k->draw_arrow = draw_arrow;
    k->draw_tab = draw_tab;
    k->draw_slider = draw_slider;
    k->draw_handle = draw_handle;
    k->draw_resize_grip = draw_resize_grip;
    k->draw_focus = draw_focus;
    k->draw_extension = draw_extension;
    k->draw_box_gap = draw_box_gap;
    k->draw_shadow_gap = draw_shadow_gap;
    k->draw_expander = draw_expander;
    k->draw_layout = draw_layout;
}
