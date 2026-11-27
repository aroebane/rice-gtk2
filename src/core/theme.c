/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "theme.h"

#include <stddef.h>

#include <rice-ini/rice-ini.h>
#include <stdlib.h>
#include <string.h>

#include "elements.h"

static rg_color rgb(uint32_t v)
{
    return ricecol_from_rgb8(v);
}

rg_color rg_mix(rg_color a, rg_color b, double bias)
{
    return ricecol_mix(a, b, bias);
}
double rg_contrast(rg_color a, rg_color b)
{
    return ricecol_contrast_ratio(a, b);
}

rg_color rg_readable_on(rg_color fill, rg_color dark, rg_color light)
{
    return ricecol_contrast_ratio(fill, dark) >= ricecol_contrast_ratio(fill, light) ? dark : light;
}

rg_color rg_hover(const rg_theme *t, rg_color fill)
{
    return rg_mix(fill, t->text, t->knobs.hover_layer);
}
rg_color rg_pressed(const rg_theme *t, rg_color fill)
{
    return rg_mix(fill, t->text, t->knobs.pressed_layer);
}

/* A disabled container is the text colour at disabled_container over the window. The fill passed in
 * is unused; every disabled surface reads the same. */
rg_color rg_disabled_fill(const rg_theme *t, rg_color fill)
{
    (void)fill;
    return rg_mix(t->window, t->text, t->knobs.disabled_container);
}

rg_color rg_disabled_text(const rg_theme *t, rg_color text)
{
    return rg_mix(t->window, text, t->knobs.disabled_content);
}

rg_color rg_ctl_or(const rg_theme *t, rg_ctl i, rg_color d)
{
    return ((t->ctl_set >> (unsigned)i) & 1U) != 0U ? t->ctl[i] : d;
}

static gboolean same_color(rg_color a, rg_color b)
{
    char x[8], y[8];
    rg_hex(a, x);
    rg_hex(b, y);
    return strcmp(x, y) == 0;
}

/* A fill's hover or pressed colour: the producer's own state colour when the fill is the surface,
 * container or primary it was computed from, else the engine's layer over the fill. */
rg_color rg_state_fill(const rg_theme *t, rg_color fill, gboolean hover)
{
    if (same_color(fill, t->primary))
        return rg_ctl_or(t,
                         hover ? RG_CTL_PRIMARY_HOVER : RG_CTL_PRIMARY_PRESSED,
                         hover ? rg_hover(t, fill) : rg_pressed(t, fill));
    if (same_color(fill, t->container))
        return rg_ctl_or(t,
                         hover ? RG_CTL_CONTAINER_HOVER : RG_CTL_CONTAINER_PRESSED,
                         hover ? rg_hover(t, fill) : rg_pressed(t, fill));
    if (same_color(fill, t->window))
        return rg_ctl_or(t,
                         hover ? RG_CTL_HOVER_SURFACE : RG_CTL_PRESSED_SURFACE,
                         hover ? rg_hover(t, fill) : rg_pressed(t, fill));
    return hover ? rg_hover(t, fill) : rg_pressed(t, fill);
}

/* Text on a disabled control: the producer's colour for the plain text, else the weighted mix. */
rg_color rg_state_text(const rg_theme *t, rg_color text)
{
    if (same_color(text, t->text))
        return rg_ctl_or(t, RG_CTL_DISABLED_TEXT, rg_disabled_text(t, text));
    return rg_disabled_text(t, text);
}

/* The colour the engine gives a role name of the producer's behaviour profile. The producer chooses
 * the role (what each emphasis paints in each state); the colour stays the engine's own, so its
 * [Colors] overrides, the contrast guard and the amounts apply. */
rg_color rg_role_color(const rg_theme *t, rg_role r, rg_color base)
{
    switch (r) {
    case RG_ROLE_NONE:
        return ricecol_from_rgba16(0, 0, 0, 0);
    case RG_ROLE_SURFACE:
        return base;
    case RG_ROLE_HOVER_SURFACE:
    case RG_ROLE_FOCUS_SURFACE:
        return rg_ctl_or(t, RG_CTL_HOVER_SURFACE, rg_hover(t, base));
    case RG_ROLE_PRESSED_SURFACE:
        return rg_ctl_or(t, RG_CTL_PRESSED_SURFACE, rg_pressed(t, base));
    case RG_ROLE_CONTAINER:
    case RG_ROLE_CURRENT_CONTAINER:
        return t->container;
    case RG_ROLE_CONTAINER_HOVER:
        return rg_ctl_or(t, RG_CTL_CONTAINER_HOVER, rg_hover(t, t->container));
    case RG_ROLE_CONTAINER_PRESSED:
        return rg_ctl_or(t, RG_CTL_CONTAINER_PRESSED, rg_pressed(t, t->container));
    case RG_ROLE_DISABLED_SURFACE:
        return rg_disabled_fill(t, t->base);
    case RG_ROLE_PRIMARY:
    case RG_ROLE_CURRENT:
        return t->primary;
    case RG_ROLE_PRIMARY_HOVER:
    case RG_ROLE_PRIMARY_FOCUS:
        return rg_ctl_or(t, RG_CTL_PRIMARY_HOVER, rg_hover(t, t->primary));
    case RG_ROLE_PRIMARY_PRESSED:
        return rg_ctl_or(t, RG_CTL_PRIMARY_PRESSED, rg_pressed(t, t->primary));
    case RG_ROLE_TEXT:
        return t->text;
    case RG_ROLE_MUTED:
        return t->muted;
    case RG_ROLE_CONTAINER_TEXT:
    case RG_ROLE_CURRENT_TEXT:
        return t->container_text;
    case RG_ROLE_DISABLED_TEXT:
        return rg_ctl_or(t, RG_CTL_DISABLED_TEXT, rg_disabled_text(t, t->text));
    case RG_ROLE_PRIMARY_TEXT:
        return t->primary_text;
    case RG_ROLE_OUTLINE:
        return t->border;
    case RG_ROLE_FOCUS:
        return t->focus;
    case RG_ROLE_HOVER:
        return rg_mix(t->border, t->text, 2 * t->knobs.hover_layer);
    case RG_ROLE_DISABLED_BORDER:
        /* The enabled boundary dimmed like disabled text, so a disabled control keeps an outline
         * (one equal to its fill would vanish). */
        return rg_disabled_text(t, t->border);
    case RG_ROLE_UNSET:
    case RG_ROLE_COUNT:
        break;
    }
    return t->text;
}

void rg_hex(rg_color c, char buf[8])
{
    uint32_t v = ricecol_to_argb8(c);
    g_snprintf(buf, 8, "#%02x%02x%02x", (v >> 16U) & 255U, (v >> 8U) & 255U, v & 255U);
}

char *rg_config_path(void)
{
    const char *e = g_getenv("RICE_GTK2_CONFIG");
    if (e && *e)
        return g_strdup(e);
    const char *x = g_getenv("XDG_CONFIG_HOME");
    if (x && *x)
        return g_build_filename(x, "rice", "gtk2.conf", NULL);
    return g_build_filename(g_get_home_dir(), ".config", "rice", "gtk2.conf", NULL);
}

static void problem(rg_theme *t, const char *section, const char *key, const char *why)
{
    g_ptr_array_add(t->problems, g_strdup_printf("[%s] %s: %s", section, key, why));
}

/* The keys each section reads: anything else is reported as unknown. */
static const char *const k_sections[] = {"Source",
                                         "Shape",
                                         "Colors",
                                         "Style",
                                         "Fonts",
                                         "Icons",
                                         "Export",
                                         "Palette",
                                         "Control",
                                         "Theme",
                                         "State",
                                         "Contrast",
                                         "Focus",
                                         "Selection",
                                         "Motion",
                                         "Emphasis",
                                         NULL};
static const char *const k_keys[] = {"Design:Name",
                                     "Design:Path",
                                     "Source:Path",
                                     "Shape:Radius",
                                     "Shape:BorderWidth",
                                     "Shape:FocusWidth",
                                     "Shape:FocusOffset",
                                     "Shape:Spacing",
                                     "Shape:Padding",
                                     "Shape:ControlHeight",
                                     "Shape:ScrollBarWidth",
                                     "Shape:IndicatorSize",
                                     "Colors:Window",
                                     "Colors:Text",
                                     "Colors:Base",
                                     "Colors:Button",
                                     "Colors:Accent",
                                     "Colors:Border",
                                     "Colors:Focus",
                                     "Colors:Container",
                                     "Colors:ContainerText",
                                     "Colors:Primary",
                                     "Colors:PrimaryText",
                                     "Theme:Mode",
                                     "Style:ColorScheme",
                                     "Fonts:General",
                                     "Icons:Theme",
                                     "Export:GTK_PATH",
                                     "Export:LD_LIBRARY_PATH",
                                     "State:HoverLayer",
                                     "State:PressedLayer",
                                     "State:DisabledContent",
                                     "State:DisabledContainer",
                                     "State:StatusTint",
                                     "State:PointerHover",
                                     "Contrast:Text",
                                     "Contrast:Boundary",
                                     "Contrast:Enforce",
                                     "Focus:Mode",
                                     "Focus:Visible",
                                     "Selection:Mode",
                                     "Selection:Boundary",
                                     "Motion:Enabled",
                                     "Motion:Duration",
                                     NULL};

static gboolean known(const char *section, const char *key)
{
    if (!strcmp(section, "Palette") || !strcmp(section, "Control") ||
        !strncmp(section, "Control.", 8) ||
        !strncmp(section, "Shape.", 6)) /* rice-design judges the family blocks */
        return TRUE;
    /* [Emphasis] and [Element.<id>] are checked key by key in read_overrides(). */
    if (!strcmp(section, "Emphasis") || !strncmp(section, "Element.", 8))
        return TRUE;
    char *id = g_strdup_printf("%s:%s", section, key);
    gboolean ok = FALSE;
    for (int i = 0; k_keys[i] && !ok; ++i)
        ok = !strcmp(k_keys[i], id);
    g_free(id);
    return ok;
}

static gboolean get_color(const riceini_t *ini, const char *s, const char *k, rg_color *out)
{
    const char *v = riceini_get(ini, s, k);
    uint8_t c[4];
    if (!v || !*v || !riceini_to_color(v, c))
        return FALSE;
    *out = ricecol_from_argb8(((uint32_t)c[3] << 24U) | ((uint32_t)c[0] << 16U) |
                              ((uint32_t)c[1] << 8U) | c[2]);
    return TRUE;
}

static void get_int(rg_theme *t, const riceini_t *ini, const char *k, int *out, int lo, int hi)
{
    const char *v = riceini_get(ini, "Shape", k);
    int64_t n;
    if (!v || !*v)
        return;
    if (!riceini_to_int(v, &n) || n < lo || n > hi) {
        problem(t, "Shape", k, "not an integer in range");
        return;
    }
    *out = (int)n;
}

static void defaults(rg_theme *t)
{
    memset(t, 0, sizeof *t);
    t->window = rgb(0x1e1e2e);
    t->text = rgb(0xcdd6f4);
    t->base = rgb(0x181825);
    t->button = rgb(0x313244);
    t->accent = rgb(0xb4befe);
    t->border = rgb(0x6c7086);
    t->focus = rgb(0xb4befe);
    t->muted = rgb(0xa6adc8);
    t->positive = rgb(0xa6e3a1);
    t->warning = rgb(0xf9e2af);
    t->negative = rgb(0xf38ba8);
    t->surface_variant = rgb(0x45475a);
    t->scrim = rgb(0x000000);
    t->shape = (rg_shape){0, 1, 2, 1, 6, 6, 28, 12, 16};
    t->knobs = (rg_knobs){0.08,
                          0.14,
                          0.38,
                          0.12,
                          4.5,
                          3.0,
                          TRUE,
                          RG_FOCUS_INSET,
                          FALSE,
                          TRUE,
                          TRUE,
                          80,
                          0.16,
                          TRUE,
                          FALSE};
    t->dark = TRUE;
}

static const double k_tint = 0.22, k_text_tint = 0.55, k_text_contrast = 4.5;

static const char *const k_ctl_names[RG_CTL_COUNT] = {"hoverSurface",
                                                      "pressedSurface",
                                                      "containerHover",
                                                      "containerPressed",
                                                      "primaryHover",
                                                      "primaryPressed",
                                                      "disabledText"};

/* The palette file's [Control.<emphasis>] sections, their keys and the role names they may hold, in
 * rg_paint_emph, rg_paint_slot and rg_role order. */
static const char *const k_paint_sections[RG_PE_COUNT] = {
    "Control.outline", "Control.flat", "Control.solid"};
static const char *const k_paint_keys[RG_PS_COUNT] = {"restBorder",
                                                      "hoverBorder",
                                                      "pressedFill",
                                                      "pressedBorder",
                                                      "selectFill",
                                                      "selectText",
                                                      "selectBorder",
                                                      "disabledFill",
                                                      "disabledBorder"};
static const char *const k_role_names[RG_ROLE_COUNT] = {NULL,
                                                        "none",
                                                        "surface",
                                                        "hoverSurface",
                                                        "focusSurface",
                                                        "pressedSurface",
                                                        "container",
                                                        "containerHover",
                                                        "containerPressed",
                                                        "currentContainer",
                                                        "disabledSurface",
                                                        "primary",
                                                        "primaryHover",
                                                        "primaryFocus",
                                                        "primaryPressed",
                                                        "text",
                                                        "muted",
                                                        "containerText",
                                                        "currentText",
                                                        "disabledText",
                                                        "primaryText",
                                                        "outline",
                                                        "focus",
                                                        "hover",
                                                        "current",
                                                        "disabledBorder"};

/* What the producer says one emphasis paints in one state: a role name, resolved by rg_role_color.
 */
static void read_paint(rg_theme *t, const riceini_t *pal)
{
    for (int e = 0; e < RG_PE_COUNT; ++e)
        for (int s = 0; s < RG_PS_COUNT; ++s) {
            const char *v = riceini_get(pal, k_paint_sections[e], k_paint_keys[s]);
            if (!v || !*v)
                continue;
            for (int r = RG_ROLE_NONE; r < RG_ROLE_COUNT; ++r)
                if (!strcmp(v, k_role_names[r]))
                    t->paint[e][s] = (rg_role)r;
            if (t->paint[e][s] == RG_ROLE_UNSET)
                problem(t, k_paint_sections[e], k_paint_keys[s], "unknown role name");
        }
}

static void set_ctl(rg_theme *t, rg_ctl i, rg_color v)
{
    t->ctl[i] = v;
    t->ctl_set |= 1U << (unsigned)i;
}

/* A colour the config or the contrast guard changed after the producer computed its state colours
 * from the old one: the producer's states no longer fit it, so the engine derives them again. */
static void drop_ctl(rg_theme *t, unsigned mask)
{
    t->ctl_set &= ~mask;
}
#define RG_BIT(i) (1U << (unsigned)(i))
#define RG_PRIMARY_STATES (RG_BIT(RG_CTL_PRIMARY_HOVER) | RG_BIT(RG_CTL_PRIMARY_PRESSED))
#define RG_CONTAINER_STATES (RG_BIT(RG_CTL_CONTAINER_HOVER) | RG_BIT(RG_CTL_CONTAINER_PRESSED))
#define RG_BASE_STATES (RG_BIT(RG_CTL_HOVER_SURFACE) | RG_BIT(RG_CTL_PRESSED_SURFACE))

static void get_real(rg_theme *t,
                     const riceini_t *ini,
                     const char *s,
                     const char *k,
                     double *out,
                     double lo,
                     double hi)
{
    const char *v = riceini_get(ini, s, k);
    double d;
    if (!v || !*v)
        return;
    if (!riceini_to_double(v, &d) || d < lo || d > hi) {
        problem(t, s, k, "not a number in range");
        return;
    }
    *out = d;
}

static void get_bool(rg_theme *t, const riceini_t *ini, const char *s, const char *k, gboolean *out)
{
    const char *v = riceini_get(ini, s, k);
    if (!v || !*v)
        return;
    int b;
    if (riceini_to_bool(v, &b))
        *out = b != 0;
    else
        problem(t, s, k, "expected true or false");
}

/* [State] [Contrast] [Focus] [Selection] [Motion]: every key optional, every value checked. */
static void read_knobs(rg_theme *t, const riceini_t *cfg, gboolean report)
{
    rg_knobs *k = &t->knobs;
    get_real(t, cfg, "State", "HoverLayer", &k->hover_layer, 0.0, 0.5);
    get_real(t, cfg, "State", "PressedLayer", &k->pressed_layer, 0.0, 0.5);
    get_real(t, cfg, "State", "DisabledContent", &k->disabled_content, 0.0, 1.0);
    get_real(t, cfg, "State", "DisabledContainer", &k->disabled_container, 0.0, 1.0);
    get_real(t, cfg, "State", "StatusTint", &k->status_tint, 0.0, 1.0);
    get_real(t, cfg, "Contrast", "Text", &k->text_contrast, 1.0, 21.0);
    get_real(t, cfg, "Contrast", "Boundary", &k->boundary_contrast, 1.0, 21.0);
    get_bool(t, cfg, "Contrast", "Enforce", &k->enforce);
    get_bool(t, cfg, "Selection", "Boundary", &k->selection_boundary);
    get_bool(t, cfg, "Motion", "Enabled", &k->motion);
    get_bool(t, cfg, "State", "PointerHover", &k->pointer_hover);
    /* Asked for in gtk2.conf, so said not to be drawn: a paint hook of GTK 2 is one call with no
     * time and no status-filled widget. The producer's palette file carries these every time. */
    if (report && riceini_get(cfg, "Motion", "Enabled") && k->motion)
        g_ptr_array_add(t->downgrades,
                        g_strdup("[Motion] Enabled=true: GTK 2 engine paint calls are one-shot "
                                 "draws, no transition is drawn"));
    if (report && riceini_get(cfg, "State", "StatusTint"))
        g_ptr_array_add(t->downgrades,
                        g_strdup("[State] StatusTint: GTK 2 has no status-filled widget; "
                                 "read and checked by the contrast guard, not painted"));
    const char *v = riceini_get(cfg, "Focus", "Mode");
    if (v && *v) {
        if (!strcmp(v, "inset"))
            k->focus_mode = RG_FOCUS_INSET;
        else if (!strcmp(v, "outer"))
            k->focus_mode = RG_FOCUS_OUTER;
        else if (!strcmp(v, "border"))
            k->focus_mode = RG_FOCUS_BORDER;
        else
            problem(t, "Focus", "Mode", "expected inset, outer or border");
        if (report && k->focus_mode == RG_FOCUS_OUTER)
            g_ptr_array_add(t->downgrades,
                            g_strdup("[Focus] Mode=outer: GTK 2 clips a paint to the widget's "
                                     "box, so the ring is drawn inside it, as inset"));
    }
    v = riceini_get(cfg, "Focus", "Visible");
    if (v && *v) {
        if (!strcmp(v, "keyboard"))
            k->focus_always = FALSE;
        else if (!strcmp(v, "always")) {
            /* GTK 2.24 has no visible-focus notion (nothing of the kind in gtk/): a widget paints
             * its focus whenever it has it, so the engine cannot tell keyboard focus from pointer
             * focus and cannot choose between them. */
            k->focus_always = TRUE;
            g_ptr_array_add(
                t->downgrades,
                g_strdup("[Focus] Visible=always: GTK 2 has no keyboard/pointer focus distinction; "
                         "the ring shows wherever the widget has focus"));
        } else
            problem(t, "Focus", "Visible", "expected keyboard or always");
    }
    v = riceini_get(cfg, "Selection", "Mode");
    if (v && *v) {
        if (!strcmp(v, "tonal"))
            k->selection_solid = FALSE;
        else if (!strcmp(v, "solid"))
            k->selection_solid = TRUE;
        else
            problem(t, "Selection", "Mode", "expected tonal or solid");
    }
    v = riceini_get(cfg, "Motion", "Duration");
    if (v && *v) {
        int64_t n;
        if (riceini_to_int(v, &n) && n >= 0 && n <= 1000)
            k->motion_ms = (int)n;
        else
            problem(t, "Motion", "Duration", "not an integer in 0..1000");
    }
}

/* Contrast guard. A role that misses its floor against the surfaces it sits on is moved toward
 * the text colour in 2% steps until it passes (the nearest passing tone, no other theme is
 * chosen). With Enforce=false it is only reported. Always reported, so nothing is silent. */
static rg_color guard_role(rg_theme *t,
                           const char *name,
                           rg_color c,
                           const rg_color *surf,
                           int n,
                           double floor,
                           gboolean *changed)
{
    double worst = 1e9;
    for (int i = 0; i < n; ++i)
        worst = MIN(worst, rg_contrast(c, surf[i]));
    if (worst >= floor)
        return c;
    rg_color out = c;
    double now = worst;
    for (int step = 1; step <= 50 && now < floor; ++step) {
        out = rg_mix(c, t->text, step * 0.02);
        now = 1e9;
        for (int i = 0; i < n; ++i)
            now = MIN(now, rg_contrast(out, surf[i]));
    }
    g_ptr_array_add(t->corrections,
                    g_strdup_printf("%s %s: %.2f:1 is below %.2f:1%s",
                                    name,
                                    t->knobs.enforce ? "raised" : "fails",
                                    worst,
                                    floor,
                                    t->knobs.enforce ? "" : " (Enforce=false, left as is)"));
    if (!t->knobs.enforce)
        return c;
    *changed = TRUE;
    return out;
}

/* GTK 2 has no widget filled with a status colour (no infobar fill), so StatusTint reaches no
 * paint; the guard still checks it, so a file that carries it for another engine stays honest. */
static void guard_status_tint(rg_theme *t)
{
    const rg_color st[4] = {t->accent, t->positive, t->warning, t->negative};
    const double want = t->knobs.status_tint, floor = t->knobs.text_contrast;
    double tint = want;
    for (;;) {
        gboolean ok = TRUE;
        for (int i = 0; i < 4 && ok; ++i) {
            rg_color fill = rg_mix(t->base, st[i], tint);
            ok = rg_contrast(rg_readable_on(fill, t->window, t->text), fill) >= floor;
        }
        if (ok || tint <= 0.0)
            break;
        tint = MAX(0.0, tint - 0.02);
    }
    if (tint >= want)
        return;
    g_ptr_array_add(
        t->corrections,
        g_strdup_printf("StatusTint %s: %.2f gives text below %.2f:1 on a status fill, %.2f does%s",
                        t->knobs.enforce ? "lowered" : "fails",
                        want,
                        floor,
                        tint,
                        t->knobs.enforce ? "" : " (Enforce=false, left as is)"));
    if (t->knobs.enforce)
        t->knobs.status_tint = tint;
}

static void guard(rg_theme *t)
{
    const rg_color surf[2] = {t->window, t->base};
    gboolean changed = FALSE, primary_changed = FALSE;
    const double b = t->knobs.boundary_contrast, x = t->knobs.text_contrast;
    t->border = guard_role(t, "border", t->border, surf, 2, b, &changed);
    t->focus = guard_role(t, "focus", t->focus, surf, 2, b, &changed);
    t->accent = guard_role(t, "accent", t->accent, surf, 2, b, &changed);
    t->primary = guard_role(t, "primary", t->primary, surf, 2, b, &primary_changed);
    t->muted = guard_role(t, "muted", t->muted, surf, 2, x, &changed);
    if (primary_changed) {
        t->primary_text = rg_readable_on(t->primary, t->window, t->text);
        drop_ctl(t, RG_PRIMARY_STATES);
    }
    guard_status_tint(t);
}

static void derive(rg_theme *t, const riceini_t *pal, const riceini_t *cfg)
{
    rg_color v, win_text;
    /* The thirteen palette roles; absent ones keep the built-in value. */
    if (get_color(pal, "Palette", "background", &v))
        t->window = v;
    if (get_color(pal, "Palette", "text", &v))
        t->text = v;
    if (get_color(pal, "Palette", "surface", &v))
        t->base = v;
    if (get_color(pal, "Palette", "elevated", &v))
        t->button = v;
    if (get_color(pal, "Palette", "accent", &v))
        t->accent = v;
    if (get_color(pal, "Palette", "outline", &v))
        t->border = v;
    if (get_color(pal, "Palette", "focus", &v))
        t->focus = v;
    if (get_color(pal, "Palette", "textMuted", &v))
        t->muted = v;
    if (get_color(pal, "Palette", "positive", &v))
        t->positive = v;
    if (get_color(pal, "Palette", "warning", &v))
        t->warning = v;
    if (get_color(pal, "Palette", "negative", &v))
        t->negative = v;
    /* Derived roles from the producer win over the engine's own derivation. */
    for (int i = 0; i < RG_CTL_COUNT; ++i)
        if (get_color(pal, "Control", k_ctl_names[i], &v))
            set_ctl(t, (rg_ctl)i, v);
    read_paint(t, pal);
    if (get_color(pal, "Control", "text", &v))
        t->text = v;
    if (get_color(pal, "Control", "outline", &v))
        t->border = v;
    if (get_color(pal, "Control", "focus", &v))
        t->focus = v;
    if (get_color(pal, "Control", "muted", &v))
        t->muted = v;
    /* [Colors] in the config overrides key by key. */
    if (get_color(cfg, "Colors", "Window", &v))
        t->window = v;
    if (get_color(cfg, "Colors", "Text", &v))
        t->text = v;
    if (get_color(cfg, "Colors", "Base", &v)) {
        t->base = v;
        drop_ctl(t, RG_BASE_STATES);
    }
    if (get_color(cfg, "Colors", "Button", &v))
        t->button = v;
    if (get_color(cfg, "Colors", "Accent", &v))
        t->accent = v;
    if (get_color(cfg, "Colors", "Border", &v))
        t->border = v;
    if (get_color(cfg, "Colors", "Focus", &v))
        t->focus = v;

    win_text = t->text;
    t->container = rg_mix(t->window, t->accent, k_tint);
    rg_color on = rg_mix(win_text, t->accent, k_text_tint);
    if (rg_contrast(on, t->container) < k_text_contrast)
        on = win_text;
    if (rg_contrast(on, t->container) < k_text_contrast)
        on = rg_readable_on(t->container, t->window, t->text);
    t->container_text = on;
    t->primary = t->accent;
    t->primary_text = rg_readable_on(t->primary, t->window, t->text);
    if (get_color(pal, "Control", "container", &v))
        t->container = v;
    if (get_color(pal, "Control", "containerText", &v))
        t->container_text = v;
    if (get_color(pal, "Control", "primary", &v)) {
        t->primary = v;
        t->primary_text = rg_readable_on(v, t->window, t->text);
    }
    if (get_color(pal, "Control", "primaryText", &v))
        t->primary_text = v;
    /* The extension keys: the producer's value, else the engine's own derivation. */
    if (get_color(pal, "Palette", "selection", &v)) {
        t->selection = v;
        t->selection_set = TRUE;
    }
    if (get_color(pal, "Control", "selection", &v)) {
        t->selection = v;
        t->selection_set = TRUE;
    }
    if (t->selection_set)
        t->selection_text = rg_readable_on(t->selection, t->window, t->text);
    if (get_color(pal, "Control", "selectionText", &v)) {
        t->selection_text = v;
        t->selection_text_set = TRUE;
    }
    if (get_color(pal, "Palette", "surfaceVariant", &v))
        t->surface_variant = v;
    if (get_color(pal, "Palette", "scrim", &v))
        t->scrim = v;
    t->track = rg_mix(t->window, t->text, 0.14);
    /* The scrollbar thumb colours are rice-gtk3's and rice-gtk4's. */
    t->thumb = rg_mix(t->window, t->text, 0.35);
    t->thumb_hover = rg_mix(t->window, t->text, 0.5);
    t->thumb_active = rg_mix(t->window, t->text, 0.65);
    t->track_hover = rg_hover(t, t->track);
    if (get_color(pal, "Control", "track", &v)) {
        t->track = v;
        t->track_set = TRUE;
        t->track_hover = rg_hover(t, v);
    }
    if (get_color(pal, "Control", "trackHover", &v))
        t->track_hover = v;
    if (get_color(pal, "Control", "thumb", &v))
        t->thumb = v;
    if (get_color(pal, "Control", "thumbHover", &v))
        t->thumb_hover = v;
    if (get_color(pal, "Control", "thumbActive", &v))
        t->thumb_active = v;
    if (!t->knobs.pointer_hover)
        t->thumb_hover = t->thumb;
    if (get_color(pal, "Control", "borderSubtle", &v))
        t->border_subtle = v;
    if (get_color(pal, "Control", "borderRule", &v))
        t->border_rule = v;
    if (get_color(pal, "Control", "borderRestingLink", &v))
        t->border_resting_link = v;
    if (get_color(cfg, "Colors", "Container", &v)) {
        t->container = v;
        drop_ctl(t, RG_CONTAINER_STATES);
    }
    if (get_color(cfg, "Colors", "ContainerText", &v))
        t->container_text = v;
    if (get_color(cfg, "Colors", "Primary", &v)) {
        drop_ctl(t, RG_PRIMARY_STATES);
        t->primary = v;
        t->primary_text = rg_readable_on(v, t->window, t->text);
    }
    if (get_color(cfg, "Colors", "PrimaryText", &v))
        t->primary_text = v;
}

/* ---- [Emphasis] and [Element.<id>] ------------------------------------------------- */

static const char *const k_emph_keys[RG_EF_COUNT] = {"Button", "Input", "Tab", "Row", "MenuItem"};

/* Colour names an override may use. */
static const char *const k_paint_roles[] = {
    "window",         "text",     "base",    "button",        "elevated",       "accent",
    "border",         "focus",    "muted",   "container",     "container_text", "primary",
    "primary_text",   "positive", "warning", "negative",      "info",           "selection",
    "selection_text", "track",    "thumb",   "border_subtle", "border_rule",    NULL};

static gboolean parse_emphasis(const char *v, rg_emphasis *out)
{
    if (!strcmp(v, "outline"))
        *out = RG_EMPH_OUTLINE;
    else if (!strcmp(v, "flat"))
        *out = RG_EMPH_FLAT;
    else if (!strcmp(v, "solid"))
        *out = RG_EMPH_SOLID;
    else if (!strcmp(v, "default"))
        *out = RG_EMPH_DEFAULT;
    else
        return FALSE;
    return TRUE;
}

/* A role name, `transparent`/`none`, or a hex colour, as validated text (`@role`, `transparent`,
 * `#rrggbb` or `#aarrggbb`, the forms rice-ini reads); NULL if it is none of these. */
static char *parse_paint(const char *v)
{
    if (!strcmp(v, "none") || !strcmp(v, "transparent"))
        return g_strdup("transparent");
    const char *role = (*v == '@') ? v + 1 : v; /* `@primary` and `primary` both name a role */
    for (int i = 0; k_paint_roles[i]; ++i)
        if (!strcmp(role, k_paint_roles[i]))
            return g_strdup_printf("@%s", role);
    uint8_t c[4];
    if (*v != '#' || !riceini_to_color(v, c))
        return NULL;
    if (c[3] == 255)
        return g_strdup_printf("#%02x%02x%02x", c[0], c[1], c[2]);
    return g_strdup_printf("#%02x%02x%02x%02x", c[3], c[0], c[1], c[2]); /* #aarrggbb */
}

static void element_int(
    rg_theme *t, const riceini_t *cfg, const char *sec, const char *key, int *out, int lo, int hi)
{
    const char *v = riceini_get(cfg, sec, key);
    int64_t n;
    if (!v || !*v)
        return;
    if (riceini_to_int(v, &n) && n >= lo && n <= hi)
        *out = (int)n;
    else {
        char *why = g_strdup_printf("not an integer in %d..%d", lo, hi);
        problem(t, sec, key, why);
        g_free(why);
    }
}

static void
element_paint(rg_theme *t, const riceini_t *cfg, const char *sec, const char *key, char **out)
{
    const char *v = riceini_get(cfg, sec, key);
    if (!v || !*v)
        return;
    char *p = parse_paint(v);
    if (p) {
        g_free(*out);
        *out = p;
    } else
        problem(t, sec, key, "expected a role name, transparent, #rrggbb or #aarrggbb");
}

void rg_element_over_free(gpointer p)
{
    rg_element_over *e = p;
    g_free(e->id);
    g_free(e->fill);
    g_free(e->text);
    g_free(e->border);
    g_free(e);
}

static const char *const k_element_keys[] = {"Fill",
                                             "Text",
                                             "Border",
                                             "Radius",
                                             "BorderWidth",
                                             "PaddingX",
                                             "PaddingY",
                                             "MinHeight",
                                             "Emphasis",
                                             NULL};

/* GTK 2 hands a paint hook a box to fill and no say over the widget's size: the metrics of a widget
 * are set by its style (xthickness, ythickness) and style properties for a whole class, never for
 * one element. BorderWidth is a stroke width in the paint, so it is applied (up to the style's
 * thickness); these three are read and checked, then reported, not applied. */
static const char *const k_element_size_keys[] = {"PaddingX", "PaddingY", "MinHeight"};

static void read_overrides(rg_theme *t, const riceini_t *cfg)
{
    for (int f = 0; f < RG_EF_COUNT; ++f) {
        const char *v = riceini_get(cfg, "Emphasis", k_emph_keys[f]);
        if (v && *v && !parse_emphasis(v, &t->emphasis[f]))
            problem(t, "Emphasis", k_emph_keys[f], "expected outline, flat, solid or default");
    }
    for (size_t i = 0; i < riceini_entry_count(cfg); ++i) {
        const char *s = riceini_entry_section(cfg, i), *k = riceini_entry_key(cfg, i);
        if (s && !strcmp(s, "Emphasis")) {
            gboolean ok = FALSE;
            for (int f = 0; f < RG_EF_COUNT && !ok; ++f)
                ok = !strcmp(k_emph_keys[f], k);
            if (!ok)
                g_ptr_array_add(t->unknown, g_strdup_printf("[%s] %s", s, k));
            continue;
        }
        if (!s || strncmp(s, "Element.", 8) != 0)
            continue;
        const char *id = s + 8;
        const rg_element_def *def = rg_element_find(id);
        if (!def) {
            /* Reported once per section, on its first key. */
            gboolean first = TRUE;
            for (size_t j = 0; j < i; ++j)
                if (!strcmp(riceini_entry_section(cfg, j), s))
                    first = FALSE;
            if (first)
                problem(t, s, "(section)", "not an element id of element-hooks.yaml");
            continue;
        }
        gboolean ok = FALSE;
        for (int j = 0; k_element_keys[j] && !ok; ++j)
            ok = !strcmp(k_element_keys[j], k);
        if (!ok)
            g_ptr_array_add(t->unknown, g_strdup_printf("[%s] %s", s, k));
        rg_element_over *e = NULL;
        for (guint j = 0; j < t->elements->len && !e; ++j)
            if (!strcmp(((rg_element_over *)t->elements->pdata[j])->id, id))
                e = t->elements->pdata[j];
        if (e)
            continue; /* the section was already read whole */
        e = g_new0(rg_element_over, 1);
        e->id = g_strdup(id);
        e->radius = e->border_width = e->pad_x = e->pad_y = e->min_height = -1;
        element_paint(t, cfg, s, "Fill", &e->fill);
        element_paint(t, cfg, s, "Text", &e->text);
        element_paint(t, cfg, s, "Border", &e->border);
        element_int(t, cfg, s, "Radius", &e->radius, 0, 64);
        element_int(t, cfg, s, "BorderWidth", &e->border_width, 0, 8);
        element_int(t, cfg, s, "PaddingX", &e->pad_x, 0, 64);
        element_int(t, cfg, s, "PaddingY", &e->pad_y, 0, 64);
        element_int(t, cfg, s, "MinHeight", &e->min_height, 0, 256);
        const char *v = riceini_get(cfg, s, "Emphasis");
        if (v && *v && !parse_emphasis(v, &e->emphasis))
            problem(t, s, "Emphasis", "expected outline, flat, solid or default");
        const int *size[3] = {&e->pad_x, &e->pad_y, &e->min_height};
        for (int j = 0; j < 3; ++j)
            if (*size[j] >= 0)
                g_ptr_array_add(t->downgrades,
                                g_strdup_printf("[%s] %s: GTK 2 sets a widget's size by class "
                                                "style, not per element; read, not applied",
                                                s,
                                                k_element_size_keys[j]));
        if (!def->hooks[0].fn &&
            (e->fill || e->text || e->border || e->radius >= 0 || e->emphasis != RG_EMPH_DEFAULT))
            g_ptr_array_add(t->downgrades,
                            g_strdup_printf("[%s]: this element has no paint call of its own in "
                                            "GTK 2.24; read, not applied",
                                            s));
        g_ptr_array_add(t->elements, e);
    }
}

/* The colour a validated override paint resolves to; FALSE for what is not a colour. */
gboolean rg_element_color(const rg_theme *t, const char *css, rg_color *out)
{
    const struct {
        const char *name;
        rg_color c;
    } roles[] = {{"window", t->window},
                 {"text", t->text},
                 {"base", t->base},
                 {"button", t->button},
                 {"elevated", t->button},
                 {"accent", t->accent},
                 {"info", t->accent},
                 {"border", t->border},
                 {"focus", t->focus},
                 {"muted", t->muted},
                 {"container", t->container},
                 {"container_text", t->container_text},
                 {"primary", t->primary},
                 {"primary_text", t->primary_text},
                 {"positive", t->positive},
                 {"warning", t->warning},
                 {"negative", t->negative},
                 {"selection", t->selection},
                 {"selection_text", t->selection_text},
                 {"track", t->track},
                 {"thumb", t->thumb},
                 {"border_subtle", t->border_subtle},
                 {"border_rule", t->border_rule}};
    if (!strcmp(css, "transparent")) {
        *out = ricecol_from_rgba16(0, 0, 0, 0);
        return TRUE;
    }
    if (*css == '@') {
        for (guint i = 0; i < G_N_ELEMENTS(roles); ++i)
            if (!strcmp(css + 1, roles[i].name)) {
                *out = roles[i].c;
                return TRUE;
            }
        return FALSE;
    }
    uint8_t c[4];
    if (*css != '#' || !riceini_to_color(css, c))
        return FALSE;
    *out = ricecol_from_argb8(((uint32_t)c[3] << 24U) | ((uint32_t)c[0] << 16U) |
                              ((uint32_t)c[1] << 8U) | c[2]);
    return TRUE;
}

/* Overrides are held to the same floors as the palette: a Text that misses the text floor on its
 * Fill is replaced by the readable one, a Border that misses the boundary floor is raised. A pair
 * with only one side given, or a side that is transparent or has alpha, is not checked. */
static gboolean opaque_color(const rg_theme *t, const char *css, rg_color *out)
{
    return strcmp(css, "transparent") != 0 && (*css != '#' || strlen(css) == 7) &&
           rg_element_color(t, css, out);
}

static void guard_overrides(rg_theme *t)
{
    const rg_color surf[2] = {t->window, t->base};
    for (guint i = 0; i < t->elements->len; ++i) {
        rg_element_over *e = t->elements->pdata[i];
        rg_color fill, text, border;
        if (e->fill && e->text && opaque_color(t, e->fill, &fill) &&
            opaque_color(t, e->text, &text) && rg_contrast(text, fill) < t->knobs.text_contrast) {
            rg_color fixed = rg_readable_on(fill, t->window, t->text);
            g_ptr_array_add(
                t->corrections,
                g_strdup_printf("[Element.%s] Text %s: %.2f:1 on its Fill is below %.2f:1%s",
                                e->id,
                                t->knobs.enforce ? "replaced" : "fails",
                                rg_contrast(text, fill),
                                t->knobs.text_contrast,
                                t->knobs.enforce ? "" : " (Enforce=false, left as is)"));
            if (t->knobs.enforce) {
                char hex[8];
                rg_hex(fixed, hex);
                g_free(e->text);
                e->text = g_strdup(hex);
            }
        }
        if (e->border && opaque_color(t, e->border, &border)) {
            gboolean changed = FALSE;
            char *nm = g_strdup_printf("[Element.%s] Border", e->id);
            rg_color fixed =
                guard_role(t, nm, border, surf, 2, t->knobs.boundary_contrast, &changed);
            g_free(nm);
            if (changed) {
                char hex[8];
                rg_hex(fixed, hex);
                g_free(e->border);
                e->border = g_strdup(hex);
            }
        }
    }
}

const rg_element_def *rg_element_find(const char *id)
{
    for (unsigned i = 0; i < rg_element_def_count; ++i)
        if (!strcmp(rg_element_defs[i].id, id))
            return &rg_element_defs[i];
    return NULL;
}

const rg_element_over *rg_element_over_for(const rg_theme *t, const char *id)
{
    for (guint i = 0; i < t->elements->len; ++i)
        if (!strcmp(((const rg_element_over *)t->elements->pdata[i])->id, id))
            return t->elements->pdata[i];
    return NULL;
}

/* The roles derived from ones the contrast guard may have moved (accent, muted, primary), read
 * again after it so they follow the corrected colour; a producer value still wins. */
static void derive_late(rg_theme *t, const riceini_t *pal)
{
    rg_color v;
    t->visited = rg_mix(t->accent, t->muted, 0.5);
    t->tab_text = rg_mix(t->muted, t->text, 0.6);
    t->disabled_strong = rg_disabled_fill(t, t->primary);
    if (get_color(pal, "Control", "visited", &v))
        t->visited = v;
    if (get_color(pal, "Control", "tabText", &v))
        t->tab_text = v;
    if (get_color(pal, "Control", "disabledStrong", &v))
        t->disabled_strong = v;
    /* Selection follows the tonal container (the primary fill when Selection Mode=solid) unless
     * the producer named it. */
    if (t->knobs.selection_solid && !t->selection_set) {
        t->container = t->primary;
        t->container_text = t->primary_text;
        drop_ctl(t, RG_CONTAINER_STATES);
    }
    if (!t->selection_set)
        t->selection = t->container;
    if (!t->selection_set && !t->selection_text_set)
        t->selection_text = t->container_text;
}

/* RICE_GTK2_DESIGN_PATH (a file) > RICE_GTK2_DESIGN (a name) > [Design] Path > [Design] Name.
 * Search dirs: $RICE_GTK2_DESIGN_DIR (':' list), <config folder>/designs, RG_DESIGN_DIR. */
static void load_design(rg_theme *t, const riceini_t *cfg, const char *cfgdir)
{
    const char *start = g_getenv("RICE_GTK2_DESIGN_PATH");
    int is_path = start && *start;
    if (!is_path)
        start = g_getenv("RICE_GTK2_DESIGN");
    if (!start || !*start) {
        const char *p = riceini_get(cfg, "Design", "Path"), *n = riceini_get(cfg, "Design", "Name");
        is_path = p && *p;
        start = is_path ? p : n;
    }
    if (!start || !*start)
        return;
    char *abs =
        (is_path && !g_path_is_absolute(start)) ? g_build_filename(cfgdir, start, NULL) : NULL;
    GPtrArray *dirs = g_ptr_array_new_with_free_func(g_free);
    const char *env = g_getenv("RICE_GTK2_DESIGN_DIR");
    if (env && *env) {
        char **parts = g_strsplit(env, ":", -1);
        for (char **p = parts; *p; ++p)
            if (**p)
                g_ptr_array_add(dirs, g_strdup(*p));
        g_strfreev(parts);
    }
    g_ptr_array_add(dirs, g_build_filename(cfgdir, "designs", NULL));
#ifdef RG_DESIGN_DIR
    g_ptr_array_add(dirs, g_strdup(RG_DESIGN_DIR));
#endif
    g_ptr_array_add(dirs, NULL);
    ricedes_t *d = ricedes_new();
    if (d) {
        ricedes_load(d, abs ? abs : start, is_path, (const char *const *)dirs->pdata);
        ricedes_apply_config(d, cfg, t->config_path);
        static const char *const tag[] = {"design: ", "design: unknown key ", "design: clamped "};
        for (int k = 0; k < RICEDES_D_COUNT; ++k)
            for (size_t i = 0; i < ricedes_diag_count(d, (ricedes_diag_t)k); ++i)
                g_ptr_array_add(
                    t->problems,
                    g_strconcat(tag[k], ricedes_diag_at(d, (ricedes_diag_t)k, i), NULL));
        if (ricedes_name(d)) {
            t->des = d;
            static const struct {
                ricedes_metric_t m;
                size_t off;
            } map[] = {{RICEDES_M_BORDER_WIDTH, offsetof(rg_shape, border_width)},
                       {RICEDES_M_SPACING, offsetof(rg_shape, spacing)},
                       {RICEDES_M_PADDING, offsetof(rg_shape, padding)},
                       {RICEDES_M_CONTROL_HEIGHT, offsetof(rg_shape, control_height)},
                       {RICEDES_M_SCROLLBAR_WIDTH, offsetof(rg_shape, scrollbar_width)},
                       {RICEDES_M_INDICATOR_SIZE, offsetof(rg_shape, indicator_size)},
                       {RICEDES_M_FOCUS_WIDTH, offsetof(rg_shape, focus_width)},
                       {RICEDES_M_FOCUS_OFFSET, offsetof(rg_shape, focus_offset)}};
            for (size_t i = 0; i < G_N_ELEMENTS(map); ++i) {
                int v;
                if (ricedes_metric(d, map[i].m, &v))
                    *(int *)((char *)&t->shape + map[i].off) = v;
            }
            if (ricedes_font(d) && !t->font_general)
                t->font_general = g_strdup(ricedes_font(d));
        } else {
            ricedes_free(d);
        }
    }
    g_ptr_array_free(dirs, TRUE);
    g_free(abs);
}

ricedes_corners_t rg_corners(const rg_theme *t, ricedes_family_t f, double w, double h)
{
    ricedes_corners_t c;
    if (t->des) {
        ricedes_resolve(t->des, f, t->radius_set ? t->shape.radius : -1, w, h, &c);
        return c;
    }
    for (int i = 0; i < 4; ++i) {
        c.treatment[i] = t->shape.radius > 0 ? RICEDES_TR_ROUNDED : RICEDES_TR_SHARP;
        c.size[i] = t->shape.radius;
    }
    return c;
}

rg_theme *rg_theme_load(const char *path)
{
    rg_theme *t = g_new0(rg_theme, 1);
    defaults(t);
    t->unknown = g_ptr_array_new_with_free_func(g_free);
    t->problems = g_ptr_array_new_with_free_func(g_free);
    t->corrections = g_ptr_array_new_with_free_func(g_free);
    t->downgrades = g_ptr_array_new_with_free_func(g_free);
    t->elements = g_ptr_array_new_with_free_func(rg_element_over_free);
    t->config_path = path ? g_strdup(path) : rg_config_path();

    riceini_t *cfg = riceini_load(t->config_path);
    if (!cfg)
        return t;
    const char *src = riceini_get(cfg, "Source", "Path");
    char *dir = g_path_get_dirname(t->config_path);
    char *ppath = (src && *src)
                      ? (g_path_is_absolute(src) ? g_strdup(src) : g_build_filename(dir, src, NULL))
                      : g_build_filename(dir, "gtk2-palette.ini", NULL);
    riceini_t *pal = riceini_load(ppath);
    if (!pal)
        pal = riceini_parse("", 0);
    read_knobs(t, pal, FALSE); /* the producer's amounts (its tuning) ... */
    read_knobs(t, cfg, TRUE);  /* ... and gtk2.conf wins, as with the colours */
    read_overrides(t, cfg);
    derive(t, pal, cfg);
    guard(t);
    derive_late(t, pal);
    guard_overrides(t);

    get_int(t, cfg, "BorderWidth", &t->shape.border_width, 0, 8);
    get_int(t, cfg, "FocusWidth", &t->shape.focus_width, 0, 8);
    get_int(t, cfg, "FocusOffset", &t->shape.focus_offset, -4, 8);
    get_int(t, cfg, "Spacing", &t->shape.spacing, 0, 64);
    get_int(t, cfg, "Padding", &t->shape.padding, 0, 64);
    get_int(t, cfg, "ControlHeight", &t->shape.control_height, 12, 128);
    get_int(t, cfg, "ScrollBarWidth", &t->shape.scrollbar_width, 4, 64);
    get_int(t, cfg, "IndicatorSize", &t->shape.indicator_size, 8, 64);
    const char *r = riceini_get(cfg, "Shape", "Radius");
    double d;
    t->radius_set = r && *r;
    load_design(t, cfg, dir);
    if (r && *r) {
        if (riceini_to_double(r, &d) && d >= 0 && d <= 64)
            t->shape.radius = d;
        else
            problem(t, "Shape", "Radius", "not a number in range");
    }
    const char *mode = riceini_get(pal, "Theme", "Mode");
    if (mode && *mode) {
        if (!strcmp(mode, "dark"))
            t->dark = TRUE;
        else if (!strcmp(mode, "light"))
            t->dark = FALSE;
        else
            problem(t, "Theme", "Mode", "expected dark or light");
    }
    const char *cs = riceini_get(cfg, "Style", "ColorScheme");
    if (cs && *cs) {
        if (!strcmp(cs, "dark"))
            t->dark = TRUE;
        else if (!strcmp(cs, "light"))
            t->dark = FALSE;
        else
            problem(t, "Style", "ColorScheme", "expected dark or light");
    }
    const char *f = riceini_get(cfg, "Fonts", "General");
    if (f && *f) {
        g_free(t->font_general);
        t->font_general = g_strdup(f);
    }
    const char *ic = riceini_get(cfg, "Icons", "Theme");
    if (ic && *ic)
        t->icon_theme = g_strdup(ic);
    const char *e = riceini_get(cfg, "Export", "GTK_PATH");
    if (e && *e)
        t->export_gtk_path = g_strdup(e);
    e = riceini_get(cfg, "Export", "LD_LIBRARY_PATH");
    if (e && *e)
        t->export_ld_path = g_strdup(e);

    for (size_t i = 0; i < riceini_entry_count(cfg); ++i) {
        const char *s = riceini_entry_section(cfg, i), *k = riceini_entry_key(cfg, i);
        if (!known(s, k))
            g_ptr_array_add(t->unknown, g_strdup_printf("[%s] %s", s, k));
    }
    (void)k_sections;
    riceini_free(pal);
    riceini_free(cfg);
    g_free(dir);
    g_free(ppath);
    return t;
}

void rg_theme_free(rg_theme *t)
{
    if (!t)
        return;
    ricedes_free(t->des);
    g_free(t->font_general);
    g_free(t->icon_theme);
    g_free(t->config_path);
    g_free(t->export_gtk_path);
    g_free(t->export_ld_path);
    g_ptr_array_free(t->unknown, TRUE);
    g_ptr_array_free(t->problems, TRUE);
    g_ptr_array_free(t->corrections, TRUE);
    g_ptr_array_free(t->downgrades, TRUE);
    g_ptr_array_free(t->elements, TRUE);
    g_free(t);
}

/* gtkrc text -------------------------------------------------------------------- */

static void put_state(GString *s, const char *prop, const char *state, rg_color c)
{
    char h[8];
    rg_hex(c, h);
    g_string_append_printf(s, "  %s[%s] = \"%s\"\n", prop, state, h);
}

/* `extra_y` is added to the style's vertical thickness: the room a widget gets above and below its
 * content (a button gets the same from GtkButton::inner-border, a menu item has no such property).
 */
static void put_style(GString *s,
                      const rg_theme *t,
                      gboolean engine,
                      const char *name,
                      rg_color fill,
                      rg_color base,
                      int extra_y)
{
    rg_color txt = t->text;
    g_string_append_printf(s, "style \"%s\" {\n", name);
    put_state(s, "fg", "NORMAL", txt);
    put_state(s, "fg", "PRELIGHT", txt);
    put_state(s, "fg", "ACTIVE", txt);
    put_state(s, "fg", "SELECTED", t->selection_text);
    put_state(s, "fg", "INSENSITIVE", rg_state_text(t, txt));
    put_state(s, "bg", "NORMAL", fill);
    put_state(s, "bg", "PRELIGHT", t->knobs.pointer_hover ? rg_state_fill(t, fill, TRUE) : fill);
    put_state(s, "bg", "ACTIVE", rg_state_fill(t, fill, FALSE));
    put_state(s, "bg", "SELECTED", t->selection);
    put_state(s, "bg", "INSENSITIVE", rg_disabled_fill(t, fill));
    put_state(s, "base", "NORMAL", base);
    put_state(s, "base", "PRELIGHT", base);
    put_state(s, "base", "ACTIVE", t->container);
    put_state(s, "base", "SELECTED", t->selection);
    put_state(s, "base", "INSENSITIVE", rg_disabled_fill(t, base));
    put_state(s, "text", "NORMAL", txt);
    put_state(s, "text", "PRELIGHT", txt);
    put_state(s, "text", "ACTIVE", t->container_text);
    put_state(s, "text", "SELECTED", t->selection_text);
    put_state(s, "text", "INSENSITIVE", rg_state_text(t, txt));
    g_string_append_printf(s,
                           "  xthickness = %d\n  ythickness = %d\n%s}\n",
                           t->shape.border_width + 1,
                           t->shape.border_width + 1 + extra_y,
                           engine ? "  engine \"rice\" { }\n" : "");
}

char *rg_build_gtkrc_ex(const rg_theme *t, gboolean engine)
{
    GString *s = g_string_new("# Generated by rice-gtk2-rc. Do not edit.\n");
    char h[8], h2[8], h3[8], h4[8];
    if (t->font_general)
        g_string_append_printf(s, "gtk-font-name = \"%s\"\n", t->font_general);
    if (t->icon_theme)
        g_string_append_printf(s, "gtk-icon-theme-name = \"%s\"\n", t->icon_theme);
    g_string_append_printf(s, "gtk-button-images = 1\ngtk-menu-images = 1\n");
    rg_hex(t->text, h);
    rg_hex(t->window, h2);
    rg_hex(t->base, h3);
    g_string_append_printf(
        s, "gtk-color-scheme = \"fg_color:%s\\nbg_color:%s\\nbase_color:%s\\n", h, h2, h3);
    rg_hex(t->text, h);
    rg_hex(t->selection, h2);
    rg_hex(t->selection_text, h3);
    g_string_append_printf(
        s, "text_color:%s\\nselected_bg_color:%s\\nselected_fg_color:%s\\n", h, h2, h3);
    rg_hex(t->button, h);
    rg_hex(t->window, h2);
    g_string_append_printf(s, "tooltip_bg_color:%s\\ntooltip_fg_color:", h);
    rg_hex(t->text, h);
    g_string_append_printf(s, "%s", h);
    /* GTK 2 widgets read no status colors; the names are for rc files and apps (GTK 3 names). */
    rg_hex(t->positive, h);
    g_string_append_printf(s, "\\nsuccess_color:%s", h);
    rg_hex(t->warning, h);
    g_string_append_printf(s, "\\nwarning_color:%s", h);
    rg_hex(t->negative, h);
    g_string_append_printf(s, "\\nerror_color:%s\"\n\n", h);

    put_style(s, t, engine, "rice", t->window, t->base, 0);
    put_style(s, t, engine, "rice-button", t->button, t->base, 0);
    put_style(s, t, engine, "rice-entry", t->base, t->base, 0);
    put_style(s, t, engine, "rice-tooltip", t->button, t->button, 0);
    /* A menu row is as tall as a button: the vertical room a button gets from its inner border and
     * its focus line (a menu item has neither property). */
    put_style(s,
              t,
              engine,
              "rice-menuitem",
              t->button,
              t->base,
              t->shape.padding / 2 + t->shape.focus_width + t->shape.focus_offset);
    g_string_append_printf(
        s,
        "style \"rice-props\" {\n"
        "  GtkScrollbar::has-backward-stepper = 0\n  GtkScrollbar::has-forward-stepper = 0\n"
        "  GtkScrollbar::has-secondary-backward-stepper = 0\n  "
        "GtkScrollbar::has-secondary-forward-stepper = 0\n"
        "  GtkScrollbar::trough-border = 0\n  GtkScrollbar::slider-width = %d\n  "
        "GtkScrollbar::min-slider-length = %d\n"
        "  GtkRange::slider-width = %d\n  GtkRange::trough-border = 0\n  GtkRange::stepper-size = "
        "0\n"
        "  GtkWidget::focus-line-width = %d\n  GtkWidget::focus-padding = %d\n  "
        "GtkWidget::interior-focus = 1\n"
        "  GtkButton::inner-border = {%d, %d, %d, %d}\n  GtkButton::default-border = {0, 0, 0, 0}\n"
        "  GtkButton::default-outside-border = {0, 0, 0, 0}\n  GtkButton::child-displacement-x = "
        "0\n  GtkButton::child-displacement-y = 0\n"
        "  GtkCheckButton::indicator-size = %d\n  GtkRadioButton::indicator-size = %d\n"
        "  GtkCheckButton::indicator-spacing = %d\n  GtkMenuItem::selected-shadow-type = none\n"
        "  GtkScale::slider-length = %d\n  GtkProgressBar::min-horizontal-bar-height = %d\n  "
        "GtkProgressBar::min-vertical-bar-width = %d\n"
        "  GtkTreeView::odd-row-color = \"%s\"\n  GtkTreeView::even-row-color = \"%s\"\n  "
        "GtkTreeView::row-ending-details = 1\n"
        "  GtkTreeView::expander-size = 12\n  GtkExpander::expander-size = 12\n"
        "  GtkWidget::link-color = \"%s\"\n  GtkWidget::visited-link-color = \"%s\"\n"
        "  GtkNotebook::tab-overlap = 0\n  GtkNotebook::tab-curvature = 0\n  "
        "GtkScrolledWindow::scrollbar-spacing = 0\n  "
        "GtkSpinButton::shadow-type = none\n"
        "}\n",
        MAX(t->shape.scrollbar_width / 2, 2), /* the bar is as thick as its thumb */
        3 * t->shape.scrollbar_width,
        t->shape.scrollbar_width,
        t->shape.focus_width,
        t->shape.focus_offset,
        t->shape.padding,
        t->shape.padding,
        t->shape.padding / 2,
        t->shape.padding / 2,
        t->shape.indicator_size,
        t->shape.indicator_size,
        t->shape.spacing / 2,
        t->shape.indicator_size + 4,
        t->shape.border_width * 4 + 4,
        t->shape.border_width * 4 + 4,
        (rg_hex(t->base, h), h),
        (rg_hex(t->base, h2), h2),
        (rg_hex(t->accent, h3), h3),
        (rg_hex(t->visited, h4), h4));
    g_string_append(s,
                    "\nclass \"GtkWidget\" style \"rice\"\n"
                    "class \"GtkWidget\" style \"rice-props\"\n"
                    "class \"GtkButton\" style \"rice-button\"\n"
                    "class \"GtkRange\" style \"rice-button\"\n"
                    "class \"GtkEntry\" style \"rice-entry\"\n"
                    "class \"GtkTreeView\" style \"rice-entry\"\n"
                    "class \"GtkTextView\" style \"rice-entry\"\n"
                    "widget_class \"*<GtkMenu>*\" style \"rice-button\"\n"
                    "widget_class \"*<GtkMenuItem>*\" style \"rice-menuitem\"\n"
                    "widget_class \"*<GtkSeparatorMenuItem>*\" style \"rice-button\"\n"
                    "widget \"gtk-tooltip*\" style \"rice-tooltip\"\n"
                    "widget_class \"*<GtkNotebook>*<GtkButton>\" style \"rice-button\"\n");
    return g_string_free(s, FALSE);
}

char *rg_build_gtkrc(const rg_theme *t)
{
    return rg_build_gtkrc_ex(t, TRUE);
}
