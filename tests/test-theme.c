/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <glib.h>
#include <glib/gstdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/core/elements.h"
#include "../src/core/exportenv.h"
#include "../src/core/theme.h"

static void test_defaults(void)
{
    g_setenv("RICE_GTK2_CONFIG", "/nonexistent/gtk2.conf", TRUE);
    rg_theme *t = rg_theme_load(NULL);
    g_assert_nonnull(t);
    g_assert_cmpint(t->shape.border_width, >=, 1);
    rg_theme_free(t);
}

static void test_rc(void)
{
    g_setenv("RICE_GTK2_CONFIG", "/nonexistent/gtk2.conf", TRUE);
    rg_theme *t = rg_theme_load(NULL);
    char *rc = rg_build_gtkrc(t);
    g_assert_nonnull(strstr(rc, "engine \"rice\""));
    g_assert_nonnull(strstr(rc, "gtk-color-scheme"));
    g_assert_null(strstr(rc, "(null)"));
    g_free(rc);
    rg_theme_free(t);
}

static void test_fallback(void)
{
    g_setenv("RICE_GTK2_CONFIG", "/nonexistent/gtk2.conf", TRUE);
    rg_theme *t = rg_theme_load(NULL);
    char *rc = rg_build_gtkrc_ex(t, FALSE);
    g_assert_null(strstr(rc, "engine "));
    g_assert_nonnull(strstr(rc, "style \"rice-button\""));
    g_free(rc);
    rg_theme_free(t);
}

/* The ythickness a named rc style sets, or -1 when the style is absent. */
static int style_ythickness(const char *rc, const char *name)
{
    char *head = g_strdup_printf("style \"%s\" {", name);
    const char *at = strstr(rc, head);
    g_free(head);
    if (!at)
        return -1;
    const char *y = strstr(at, "ythickness = ");
    return y ? atoi(y + strlen("ythickness = ")) : -1;
}

/* A menu row is as tall as a button: it gets the room a button's inner border and focus line give,
 * from the same shape numbers, and a separator keeps the plain style. */
static void test_menu_item_room(void)
{
    g_setenv("RICE_GTK2_CONFIG", "/nonexistent/gtk2.conf", TRUE);
    rg_theme *t = rg_theme_load(NULL);
    char *rc = rg_build_gtkrc(t);
    const rg_shape *sh = &t->shape;
    g_assert_cmpint(style_ythickness(rc, "rice-button"), ==, sh->border_width + 1);
    g_assert_cmpint(style_ythickness(rc, "rice-menuitem"),
                    ==,
                    sh->border_width + 1 + sh->padding / 2 + sh->focus_width + sh->focus_offset);
    g_assert_nonnull(strstr(rc, "widget_class \"*<GtkMenuItem>*\" style \"rice-menuitem\""));
    g_assert_nonnull(strstr(rc, "widget_class \"*<GtkSeparatorMenuItem>*\" style \"rice-button\""));
    g_free(rc);
    rg_theme_free(t);
}

static void test_export_env(void)
{
    char *dir = g_dir_make_tmp("rice-gtk2-env-XXXXXX", NULL);
    char *eng = g_build_filename(dir, "gtk", "2.10.0", "engines", NULL);
    char *lib = g_build_filename(dir, "lib", NULL);
    g_mkdir_with_parents(eng, 0700);
    g_mkdir_with_parents(lib, 0700);
    g_file_set_contents(g_build_filename(eng, "librice.so", NULL), "", 0, NULL);
    g_file_set_contents(g_build_filename(lib, "librice-colors.so.0", NULL), "", 0, NULL);
    g_file_set_contents(g_build_filename(lib, "librice-ini.so.0", NULL), "", 0, NULL);
    g_file_set_contents(g_build_filename(dir, "rice-gtk2.gtkrc", NULL), "", 0, NULL);
    char *conf = g_build_filename(dir, "gtk2.conf", NULL);
    char *body = g_strdup_printf("[Export]\nGTK_PATH=%s/gtk\nLD_LIBRARY_PATH=%s\n", dir, lib);
    g_file_set_contents(conf, body, -1, NULL);
    rg_theme *t = rg_theme_load(conf);
    GPtrArray *errors = g_ptr_array_new_with_free_func(g_free);
    char *env = rg_build_export_env(t, errors);
    g_assert_cmpuint(errors->len, ==, 0);
    g_assert_nonnull(strstr(env, "GTK2_RC_FILES="));
    g_assert_nonnull(strstr(env, "GTK_PATH="));
    g_free(env);
    rg_theme_free(t);
    /* A directory without the engine is refused. */
    char *bad = g_strdup_printf("[Export]\nGTK_PATH=%s\nLD_LIBRARY_PATH=%s\n", lib, lib);
    g_file_set_contents(conf, bad, -1, NULL);
    t = rg_theme_load(conf);
    g_assert_null(rg_build_export_env(t, errors));
    g_assert_cmpuint(errors->len, >, 0);
    rg_theme_free(t);
}

static void test_contrast(void)
{
    rg_color w = rg_readable_on(
        rg_theme_load(NULL)->window, rg_theme_load(NULL)->window, rg_theme_load(NULL)->text);
    (void)w;
}

/* Loads a config given as text; the palette file, when given, is named by [Source] Path. */
static rg_theme *load_text(const char *conf)
{
    char *path = g_build_filename(g_get_tmp_dir(), "rice-gtk2-test.conf", NULL);
    g_assert_true(g_file_set_contents(path, conf, -1, NULL));
    g_setenv("RICE_GTK2_CONFIG", path, TRUE);
    rg_theme *t = rg_theme_load(NULL);
    g_remove(path);
    g_free(path);
    return t;
}

static rg_theme *load_pair(const char *conf, const char *palette)
{
    char *ppath = g_build_filename(g_get_tmp_dir(), "rice-gtk2-test-palette.ini", NULL);
    char *full = g_strdup_printf("[Source]\nPath=%s\n%s", ppath, conf);
    g_assert_true(g_file_set_contents(ppath, palette, -1, NULL));
    rg_theme *t = load_text(full);
    g_remove(ppath);
    g_free(full);
    g_free(ppath);
    return t;
}

static gboolean same(rg_color a, rg_color b)
{
    return rg_contrast(a, b) < 1.0001;
}

static gboolean mentions(GPtrArray *a, const char *what)
{
    for (guint i = 0; i < a->len; ++i)
        if (strstr(g_ptr_array_index(a, i), what))
            return TRUE;
    return FALSE;
}

static const char *const k_pale =
    "[Colors]\nWindow=#f2f2f2\nBase=#ffffff\nText=#202020\nBorder=#dddddd\nFocus=#cccccc\n";

static const char *const k_states =
    "[Palette]\nbackground=#101010\nsurface=#202020\ntext=#e0e0e0\naccent=#80c0ff\n"
    "[State]\nHoverLayer=0.2\n"
    "[Control]\nprimary=#80c0ff\nprimaryHover=#123456\n"
    "primaryPressed=#654321\nhoverSurface=#345678\ndisabledText=#555555\n";

static const char *const k_paint = "[Control.outline]\nrestBorder=none\nhoverBorder="
                                   "outline\nselectFill=container\nselectBorder=outline\n"
                                   "disabledBorder=disabledBorder\n"
                                   "[Control.flat]\nselectFill=primaryPressed\nselectBorder=none\n";

static void test_knob_defaults(void)
{
    g_setenv("RICE_GTK2_CONFIG", "/nonexistent/gtk2.conf", TRUE);
    rg_theme *t = rg_theme_load(NULL);
    g_assert_cmpfloat(t->knobs.hover_layer, ==, 0.08);
    g_assert_cmpfloat(t->knobs.pressed_layer, ==, 0.14);
    g_assert_true(t->knobs.pointer_hover);
    g_assert_cmpuint(t->elements->len, ==, 0);
    rg_theme_free(t);
}

static void test_knob_range(void)
{
    rg_theme *t = load_text("[State]\nHoverLayer=0.9\n[Focus]\nMode=wavy\n");
    g_assert_cmpuint(t->problems->len, ==, 2);
    g_assert_cmpfloat(t->knobs.hover_layer, ==, 0.08);
    rg_theme_free(t);
}

static void test_guard_raises(void)
{
    rg_theme *t = load_text(k_pale);
    g_assert_cmpuint(t->corrections->len, >, 0);
    g_assert_cmpfloat(rg_contrast(t->border, t->window), >=, 3.0);
    g_assert_cmpfloat(rg_contrast(t->focus, t->base), >=, 3.0);
    rg_theme_free(t);
}

static void test_guard_report_only(void)
{
    char *conf = g_strconcat(k_pale, "[Contrast]\nEnforce=false\n", NULL);
    rg_theme *t = load_text(conf);
    g_free(conf);
    g_assert_cmpuint(t->corrections->len, >, 0);
    g_assert_cmpfloat(rg_contrast(t->border, t->window), <, 3.0);
    rg_theme_free(t);
}

static void test_emphasis(void)
{
    rg_theme *t = load_text("[Emphasis]\nButton=solid\nInput=flat\n");
    g_assert_cmpuint(t->problems->len, ==, 0);
    g_assert_cmpint(t->emphasis[RG_EF_BUTTON], ==, RG_EMPH_SOLID);
    g_assert_cmpint(t->emphasis[RG_EF_INPUT], ==, RG_EMPH_FLAT);
    g_assert_cmpint(t->emphasis[RG_EF_TAB], ==, RG_EMPH_DEFAULT);
    rg_theme_free(t);
    t = load_text("[Emphasis]\nButton=loud\nWidget=flat\n");
    g_assert_cmpuint(t->problems->len, ==, 1);
    g_assert_cmpuint(t->unknown->len, ==, 1);
    rg_theme_free(t);
}

static void test_manifest_table(void)
{
    const rg_element_def *d = rg_element_find("button");
    g_assert_nonnull(d);
    g_assert_nonnull(d->hooks[0].fn);
    g_assert_null(rg_element_find("no-such-element"));
    g_assert_cmpuint(rg_element_def_count, ==, 191);
}

static void test_element_override(void)
{
    rg_theme *t = load_text("[Element.button]\nFill=@primary\nText=#ffffff\nRadius=2\nBorder=none\n"
                            "BorderWidth=1\nPaddingX=4\n");
    g_assert_cmpuint(t->problems->len, ==, 0);
    g_assert_cmpuint(t->elements->len, ==, 1);
    const rg_element_over *o = rg_element_over_for(t, "button");
    g_assert_nonnull(o);
    g_assert_cmpint(o->radius, ==, 2);
    g_assert_cmpint(o->border_width, ==, 1);
    rg_color c;
    g_assert_true(rg_element_color(t, o->fill, &c));
    g_assert_true(same(c, t->primary));
    /* A key GTK 2 cannot honour is named, not silently dropped; the others are not. */
    g_assert_true(mentions(t->downgrades, "PaddingX"));
    g_assert_false(mentions(t->downgrades, "BorderWidth"));
    rg_theme_free(t);
}

static void test_element_rejects(void)
{
    rg_theme *t = load_text("[Element.no-such-element]\nFill=@primary\n"
                            "[Element.button]\nFill=chartreuse\nRadius=999\nGlow=1\n");
    g_assert_cmpuint(t->problems->len, ==, 3); /* unknown id, bad colour, radius out of range */
    g_assert_cmpuint(t->unknown->len, ==, 1);  /* Glow */
    g_assert_null(rg_element_over_for(t, "no-such-element"));
    rg_theme_free(t);
}

static void test_producer_states(void)
{
    rg_theme *t = load_pair("", k_states);
    g_assert_cmpfloat(t->knobs.hover_layer, ==, 0.2);
    g_assert_true(t->ctl_set & (1u << RG_CTL_PRIMARY_HOVER));
    g_assert_true(same(rg_state_fill(t, t->primary, TRUE), t->ctl[RG_CTL_PRIMARY_HOVER]));
    g_assert_true(same(rg_state_fill(t, t->primary, FALSE), t->ctl[RG_CTL_PRIMARY_PRESSED]));
    rg_theme_free(t);
}

static void test_producer_states_yield(void)
{
    /* The config's amount beats the palette's, and a config colour makes the producer's states for
     * that colour stale: the engine derives them again. */
    rg_theme *t = load_pair("[State]\nHoverLayer=0.1\n[Colors]\nPrimary=#ff0000\n", k_states);
    g_assert_cmpfloat(t->knobs.hover_layer, ==, 0.1);
    g_assert_false(t->ctl_set & (1u << RG_CTL_PRIMARY_HOVER));
    g_assert_true(t->ctl_set & (1u << RG_CTL_HOVER_SURFACE));
    rg_theme_free(t);
}

static void test_pointer_hover_off(void)
{
    rg_theme *t = load_pair("[State]\nPointerHover=false\n", k_states);
    g_assert_cmpuint(t->problems->len, ==, 0);
    g_assert_false(t->knobs.pointer_hover);
    rg_theme_free(t);
}

static void test_paint_table(void)
{
    rg_theme *t = load_pair("", g_strconcat(k_states, k_paint, NULL));
    g_assert_cmpuint(t->problems->len, ==, 0);
    g_assert_cmpint(t->paint[RG_PE_OUTLINE][RG_PS_REST_BORDER], ==, RG_ROLE_NONE);
    g_assert_cmpint(t->paint[RG_PE_OUTLINE][RG_PS_SELECT_FILL], ==, RG_ROLE_CONTAINER);
    g_assert_cmpint(t->paint[RG_PE_FLAT][RG_PS_SELECT_FILL], ==, RG_ROLE_PRIMARY_PRESSED);
    /* A slot the producer did not name keeps the engine's own look. */
    g_assert_cmpint(t->paint[RG_PE_SOLID][RG_PS_PRESSED_FILL], ==, RG_ROLE_UNSET);
    g_assert_true(same(rg_role_color(t, RG_ROLE_PRIMARY_PRESSED, t->primary),
                       t->ctl[RG_CTL_PRIMARY_PRESSED]));
    rg_theme_free(t);
}

static void test_paint_unknown_name(void)
{
    rg_theme *t =
        load_pair("", g_strconcat(k_states, "[Control.flat]\nselectFill=sparkle\n", NULL));
    g_assert_cmpuint(t->problems->len, ==, 1);
    rg_theme_free(t);
}

static void test_downgrades(void)
{
    rg_theme *t = load_text("[Focus]\nMode=outer\nVisible=always\n[Motion]\nEnabled=true\n"
                            "[State]\nStatusTint=0.2\n");
    g_assert_true(mentions(t->downgrades, "Mode=outer"));
    g_assert_true(mentions(t->downgrades, "Visible=always"));
    g_assert_true(mentions(t->downgrades, "Motion"));
    g_assert_true(mentions(t->downgrades, "StatusTint"));
    rg_theme_free(t);
    t = load_text("");
    g_assert_cmpuint(t->downgrades->len, ==, 0);
    rg_theme_free(t);
}

static void test_disabled_follows_knobs(void)
{
    rg_theme *a = load_text("[State]\nDisabledContainer=0.2\n");
    rg_theme *b = load_text("[State]\nDisabledContainer=0.6\n");
    g_assert_false(same(rg_disabled_fill(a, a->button), rg_disabled_fill(b, b->button)));
    rg_theme_free(a);
    rg_theme_free(b);
}

int main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);
    g_test_add_func("/theme/defaults", test_defaults);
    g_test_add_func("/theme/rc", test_rc);
    g_test_add_func("/theme/fallback", test_fallback);
    g_test_add_func("/theme/menu-item-room", test_menu_item_room);
    g_test_add_func("/theme/export-env", test_export_env);
    g_test_add_func("/theme/contrast", test_contrast);
    g_test_add_func("/knobs/defaults", test_knob_defaults);
    g_test_add_func("/knobs/range", test_knob_range);
    g_test_add_func("/guard/raises", test_guard_raises);
    g_test_add_func("/guard/report-only", test_guard_report_only);
    g_test_add_func("/override/emphasis", test_emphasis);
    g_test_add_func("/override/manifest", test_manifest_table);
    g_test_add_func("/override/element", test_element_override);
    g_test_add_func("/override/rejects", test_element_rejects);
    g_test_add_func("/state/producer", test_producer_states);
    g_test_add_func("/state/producer-yields", test_producer_states_yield);
    g_test_add_func("/state/pointer-hover-off", test_pointer_hover_off);
    g_test_add_func("/state/disabled-knobs", test_disabled_follows_knobs);
    g_test_add_func("/paint/table", test_paint_table);
    g_test_add_func("/paint/unknown-name", test_paint_unknown_name);
    g_test_add_func("/report/downgrades", test_downgrades);
    return g_test_run();
}
