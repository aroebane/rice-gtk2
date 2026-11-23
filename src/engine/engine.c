/* The rice GTK2 theme engine: module entry, the rc style (no options of its own: the look
 * comes from the config) and the style class that installs the draw functions.
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <gmodule.h>
#include <gtk/gtk.h>

#include "draw.h"
#include "paint.h"

static rg_theme *g_theme;

const rg_theme *rg_engine_theme(void)
{
    return g_theme;
}

/* RiceStyle ----------------------------------------------------------------------- */

typedef struct {
    GtkStyle parent;
} RiceStyle;
typedef struct {
    GtkStyleClass parent;
} RiceStyleClass;

G_DEFINE_DYNAMIC_TYPE(RiceStyle, rice_style, GTK_TYPE_STYLE)

static void rice_style_init(RiceStyle *style)
{
    (void)style;
}
static void rice_style_class_finalize(RiceStyleClass *klass)
{
    (void)klass;
}

static void rice_style_class_init(RiceStyleClass *klass)
{
    rg_paint_install(GTK_STYLE_CLASS(klass), GTK_STYLE_CLASS(rice_style_parent_class));
}

/* RiceRcStyle --------------------------------------------------------------------- */

typedef struct {
    GtkRcStyle parent;
} RiceRcStyle;
typedef struct {
    GtkRcStyleClass parent;
} RiceRcStyleClass;

G_DEFINE_DYNAMIC_TYPE(RiceRcStyle, rice_rc_style, GTK_TYPE_RC_STYLE)

static void rice_rc_style_init(RiceRcStyle *rc)
{
    (void)rc;
}
static void rice_rc_style_class_finalize(RiceRcStyleClass *klass)
{
    (void)klass;
}

/* `engine "rice" { }` takes no options. Anything inside the braces is an error. */
static guint rice_rc_style_parse(GtkRcStyle *rc, GtkSettings *settings, GScanner *scanner)
{
    (void)rc;
    (void)settings;
    guint token = g_scanner_peek_next_token(scanner);
    if (token != G_TOKEN_RIGHT_CURLY)
        return G_TOKEN_RIGHT_CURLY;
    g_scanner_get_next_token(scanner);
    return G_TOKEN_NONE;
}

static GtkStyle *rice_rc_style_create_style(GtkRcStyle *rc)
{
    (void)rc;
    return GTK_STYLE(g_object_new(rice_style_get_type(), NULL));
}

static void rice_rc_style_class_init(RiceRcStyleClass *klass)
{
    GtkRcStyleClass *rc = GTK_RC_STYLE_CLASS(klass);
    rc->parse = rice_rc_style_parse;
    rc->create_style = rice_rc_style_create_style;
}

/* Module entry -------------------------------------------------------------------- */

G_MODULE_EXPORT void theme_init(GTypeModule *module)
{
    rice_rc_style_register_type(module);
    rice_style_register_type(module);
    if (!g_theme) {
        g_theme = rg_theme_load(NULL);
        if (g_getenv("RICE_GTK2_DEBUG")) {
            for (guint i = 0; i < g_theme->problems->len; ++i)
                g_printerr("rice-gtk2: %s\n", (char *)g_ptr_array_index(g_theme->problems, i));
            for (guint i = 0; i < g_theme->unknown->len; ++i)
                g_printerr("rice-gtk2: unknown key %s\n",
                           (char *)g_ptr_array_index(g_theme->unknown, i));
            for (guint i = 0; i < g_theme->downgrades->len; ++i)
                g_printerr("rice-gtk2: not drawn: %s\n",
                           (char *)g_ptr_array_index(g_theme->downgrades, i));
            for (guint i = 0; i < g_theme->corrections->len; ++i)
                g_printerr("rice-gtk2: contrast: %s\n",
                           (char *)g_ptr_array_index(g_theme->corrections, i));
        }
    }
}

G_MODULE_EXPORT void theme_exit(void) {}

G_MODULE_EXPORT GtkRcStyle *theme_create_rc_style(void)
{
    return GTK_RC_STYLE(g_object_new(rice_rc_style_get_type(), NULL));
}

G_MODULE_EXPORT const gchar *g_module_check_init(GModule *module)
{
    (void)module;
    return gtk_check_version(GTK_MAJOR_VERSION, GTK_MINOR_VERSION, 0);
}
