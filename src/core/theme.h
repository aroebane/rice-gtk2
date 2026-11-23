/* rice-gtk2 core: config + palette file -> one theme record, derived with rice-colors.
 * No GTK in here, so the generator tools stay small.
 * SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RICEGTK2_THEME_H
#define RICEGTK2_THEME_H

#include <glib.h>
#include <rice-colors/rice-colors.h>
#include <rice-design/rice-design.h>

typedef ricecol_rgba_t rg_color;

/* The producer's own state colours ([Control] hoverSurface ... disabledText); each replaces the
 * engine's derivation of the same name. */
typedef enum {
    RG_CTL_HOVER_SURFACE,
    RG_CTL_PRESSED_SURFACE,
    RG_CTL_CONTAINER_HOVER,
    RG_CTL_CONTAINER_PRESSED,
    RG_CTL_PRIMARY_HOVER,
    RG_CTL_PRIMARY_PRESSED,
    RG_CTL_DISABLED_TEXT,
    RG_CTL_COUNT
} rg_ctl;

/* What the producer's behaviour profile paints, per emphasis and state ([Control.outline],
 * [Control.flat], [Control.solid] of the palette file). The file names a role; the engine gives the
 * colour, so its own overrides and the contrast guard still apply. */
typedef enum { RG_PE_OUTLINE, RG_PE_FLAT, RG_PE_SOLID, RG_PE_COUNT } rg_paint_emph;
typedef enum {
    RG_PS_REST_BORDER,
    RG_PS_HOVER_BORDER,
    RG_PS_PRESSED_FILL,
    RG_PS_PRESSED_BORDER,
    RG_PS_SELECT_FILL,
    RG_PS_SELECT_TEXT,
    RG_PS_SELECT_BORDER,
    RG_PS_DISABLED_FILL,
    RG_PS_DISABLED_BORDER,
    RG_PS_COUNT
} rg_paint_slot;
typedef enum {
    RG_ROLE_UNSET, /* the slot was not given: the engine's own look */
    RG_ROLE_NONE,
    RG_ROLE_SURFACE,
    RG_ROLE_HOVER_SURFACE,
    RG_ROLE_FOCUS_SURFACE,
    RG_ROLE_PRESSED_SURFACE,
    RG_ROLE_CONTAINER,
    RG_ROLE_CONTAINER_HOVER,
    RG_ROLE_CONTAINER_PRESSED,
    RG_ROLE_CURRENT_CONTAINER,
    RG_ROLE_DISABLED_SURFACE,
    RG_ROLE_PRIMARY,
    RG_ROLE_PRIMARY_HOVER,
    RG_ROLE_PRIMARY_FOCUS,
    RG_ROLE_PRIMARY_PRESSED,
    RG_ROLE_TEXT,
    RG_ROLE_MUTED,
    RG_ROLE_CONTAINER_TEXT,
    RG_ROLE_CURRENT_TEXT,
    RG_ROLE_DISABLED_TEXT,
    RG_ROLE_PRIMARY_TEXT,
    RG_ROLE_OUTLINE,
    RG_ROLE_FOCUS,
    RG_ROLE_HOVER,
    RG_ROLE_CURRENT,
    RG_ROLE_DISABLED_BORDER,
    RG_ROLE_COUNT
} rg_role;

/* Config-driven behaviour of the states (sections [State] [Contrast] [Focus] [Selection] [Motion]
 * of gtk2.conf). Every field has a range check. */
typedef enum { RG_FOCUS_INSET, RG_FOCUS_OUTER, RG_FOCUS_BORDER } rg_focus_mode;

typedef struct {
    double hover_layer;        /* text washed over a fill on hover, 0..0.5 */
    double pressed_layer;      /* same, pressed, 0..0.5 */
    double disabled_content;   /* text weight of a disabled control over its surface, 0..1 */
    double disabled_container; /* fill weight of a disabled control over the window, 0..1 */
    double text_contrast;      /* floor for text roles against their surfaces, 1..21 */
    double boundary_contrast;  /* floor for borders, focus and accent, 1..21 */
    gboolean enforce;          /* TRUE: raise a failing role; FALSE: only report it */
    rg_focus_mode focus_mode;
    gboolean selection_solid;    /* TRUE: selection is the primary fill, FALSE: tonal container */
    gboolean selection_boundary; /* a selected control draws a boundary in the primary colour */
    gboolean motion;             /* read and reported: GTK 2 paint code has no animation */
    int motion_ms;               /* 0..1000 */
    double status_tint;          /* read and reported: GTK 2 has no status-filled widget */
    /* FALSE: a hovered control looks like a resting one (keyboard-first) */
    gboolean pointer_hover;
    /* the ring shows on a pointer-focused control too, not only by keyboard */
    gboolean focus_always;
} rg_knobs;

/* [Emphasis]: how a family of controls rests. DEFAULT leaves the engine's choice. */
typedef enum { RG_EMPH_DEFAULT, RG_EMPH_OUTLINE, RG_EMPH_FLAT, RG_EMPH_SOLID } rg_emphasis;
typedef enum {
    RG_EF_BUTTON,
    RG_EF_INPUT,
    RG_EF_TAB,
    RG_EF_ROW,
    RG_EF_MENUITEM,
    RG_EF_COUNT
} rg_emph_family;

/* [Element.<manifest id>]: per-element override of the resting look. Colours are validated role
 * names or "#rrggbb" (resolved against the theme when drawn), numbers are -1 when unset. */
typedef struct {
    char *id; /* a manifest id, checked against element-hooks.yaml */
    char *fill, *text, *border;
    int radius, border_width, pad_x, pad_y, min_height;
    rg_emphasis emphasis;
} rg_element_over;

typedef struct {
    double radius;
    int border_width, focus_width, focus_offset, spacing, padding;
    int control_height, scrollbar_width, indicator_size;
} rg_shape;

typedef struct {
    /* The fills and text the toolkit's five states are built from. */
    rg_color window, text, base, button, accent, border, focus, muted;
    rg_color container, container_text, primary, primary_text;
    rg_color positive, warning, negative;
    /* Optional producer roles: surfaceVariant, scrim, and the [Control] extension keys. Each
     * *_set flag says the producer gave the value; the colour is the engine's own otherwise. */
    rg_color surface_variant, scrim;
    rg_color selection, selection_text, track, track_hover, thumb, thumb_hover, thumb_active;
    rg_color visited, tab_text, disabled_strong, border_subtle, border_rule, border_resting_link;
    gboolean selection_set, selection_text_set, track_set;
    rg_color ctl[RG_CTL_COUNT];
    guint32 ctl_set; /* bit i: ctl[i] was given */
    rg_role paint[RG_PE_COUNT][RG_PS_COUNT];
    rg_knobs knobs;
    rg_emphasis emphasis[RG_EF_COUNT];
    GPtrArray *elements;    /* rg_element_over*, in file order */
    GPtrArray *corrections; /* roles the contrast guard raised or found failing */
    GPtrArray *downgrades;  /* what the file asks and GTK 2 cannot draw */
    rg_shape shape;
    gboolean dark;
    ricedes_t *des;      /* the design profile in use, NULL: none */
    gboolean radius_set; /* the config names [Shape] Radius: it beats the design's radii */
    char *font_general;  /* NULL: leave GTK's choice */
    char *icon_theme;    /* NULL: leave GTK's choice */
    /* Each "[Section] Key" no reader used, for a typo report. */
    GPtrArray *unknown;
    GPtrArray *problems;
    char *config_path;
    char *export_gtk_path, *export_ld_path;
} rg_theme;

/* $RICE_GTK2_CONFIG, else $XDG_CONFIG_HOME/rice/gtk2.conf, else ~/.config/rice/gtk2.conf. */
char *rg_config_path(void);
/* Loads path (NULL: rg_config_path()). Never fails: missing files give the built-in look. */
rg_theme *rg_theme_load(const char *path);
void rg_theme_free(rg_theme *t);

/* What family f asks for in a w x h px box (0: unknown; only the adaptive preset reads it), in CSS
 * corner order. Cairo draws every treatment exactly (a cut is drawn as a chamfer) and takes
 * fractional lengths, so nothing is downgraded; a capsule corner has size 0 and is half the short
 * side at draw time. Without a design every corner is the legacy [Shape] Radius. */
ricedes_corners_t rg_corners(const rg_theme *t, ricedes_family_t f, double w, double h);

/* State layers: text washed over the fill (knobs.hover_layer, knobs.pressed_layer). */
rg_color rg_hover(const rg_theme *t, rg_color fill);
rg_color rg_pressed(const rg_theme *t, rg_color fill);
/* The disabled amount of the window; the fill passed in is unused (every disabled surface reads the
 * same). */
rg_color rg_disabled_fill(const rg_theme *t, rg_color fill);
rg_color rg_disabled_text(const rg_theme *t, rg_color text);
rg_color rg_mix(rg_color a, rg_color b, double bias_to_b);
double rg_contrast(rg_color a, rg_color b);
rg_color rg_readable_on(rg_color fill, rg_color dark, rg_color light);

/* The producer's [Control] state colour i, else NULL-safe fallback d. */
rg_color rg_state_fill(const rg_theme *t, rg_color fill, gboolean hover);
rg_color rg_state_text(const rg_theme *t, rg_color text);
rg_color rg_ctl_or(const rg_theme *t, rg_ctl i, rg_color d);
/* The colour a role name of a [Control.<emphasis>] profile gives; base is what "surface" means. */
rg_color rg_role_color(const rg_theme *t, rg_role r, rg_color base);
/* One element override by id, NULL when the file gives none. */
/* The colour of a validated override text (`@role`, `transparent`, `#rrggbb[aa]`). */
gboolean rg_element_color(const rg_theme *t, const char *css, rg_color *out);
const rg_element_over *rg_element_over_for(const rg_theme *t, const char *id);
void rg_element_over_free(gpointer p);

/* "#rrggbb" into buf (at least 8 bytes). */
void rg_hex(rg_color c, char buf[8]);

/* The gtkrc text for this theme: five states of fg/bg/text/base, thickness, widget
 * style properties, and the engine line. Caller frees with g_free. */
char *rg_build_gtkrc(const rg_theme *t);
/* engine FALSE: the same colors and style properties without `engine "rice"`, for a machine
 * where librice.so is not installed. Stock drawing then, but the colors still apply. */
char *rg_build_gtkrc_ex(const rg_theme *t, gboolean engine);

#endif
