/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <glib.h>
#include <glib/gstdio.h>

#include "../src/core/theme.h"

#ifndef SOFT_INI
#error SOFT_INI must name data/designs/soft.ini
#endif

/* Loads a theme from a config holding body, with the design at SOFT_INI. */
static rg_theme *load(const char *body)
{
    char *dir = g_dir_make_tmp("rice-gtk2-XXXXXX", NULL);
    char *conf = g_build_filename(dir, "gtk2.conf", NULL);
    char *text = g_strdup_printf("[Design]\nPath=%s\n%s", SOFT_INI, body);
    g_assert_true(g_file_set_contents(conf, text, -1, NULL));
    g_unsetenv("RICE_GTK2_DESIGN");
    g_unsetenv("RICE_GTK2_DESIGN_PATH");
    rg_theme *t = rg_theme_load(conf);
    g_remove(conf);
    g_rmdir(dir);
    g_free(text);
    g_free(conf);
    g_free(dir);
    return t;
}

static void test_no_design_uses_legacy(void)
{
    g_setenv("RICE_GTK2_CONFIG", "/nonexistent/gtk2.conf", TRUE);
    rg_theme *t = rg_theme_load(NULL);
    t->shape.radius = 6;
    ricedes_corners_t c = rg_corners(t, RICEDES_BUTTON, 0, 0);
    g_assert_null(t->des);
    for (int i = 0; i < 4; ++i) {
        g_assert_cmpint(c.treatment[i], ==, RICEDES_TR_ROUNDED);
        g_assert_cmpfloat(c.size[i], ==, 6);
    }
    rg_theme_free(t);
}

static void test_design_family(void)
{
    rg_theme *t = load("");
    g_assert_nonnull(t->des);
    g_assert_cmpfloat(rg_corners(t, RICEDES_BUTTON, 0, 0).size[0], ==, 8);
    g_assert_cmpint(rg_corners(t, RICEDES_TAB, 0, 0).treatment[0], ==, RICEDES_TR_CAPSULE);
    rg_theme_free(t);
}

static void test_legacy_beats_design(void)
{
    rg_theme *t = load("[Shape]\nRadius=2\n");
    g_assert_cmpfloat(rg_corners(t, RICEDES_INPUT, 0, 0).size[0], ==, 2);
    g_assert_cmpfloat(rg_corners(t, RICEDES_BUTTON, 0, 0).size[0], ==, 8); /* its own block */
    rg_theme_free(t);
}

static void test_config_block_beats_legacy(void)
{
    rg_theme *t = load("[Shape]\nRadius=2\n[Shape.button]\nRadius=5px\n");
    g_assert_cmpfloat(rg_corners(t, RICEDES_BUTTON, 0, 0).size[0], ==, 5);
    g_assert_cmpuint(t->unknown->len, ==, 0);
    rg_theme_free(t);
}

static void test_missing_design(void)
{
    g_setenv("RICE_GTK2_DESIGN_PATH", "/nonexistent/x.ini", TRUE);
    g_setenv("RICE_GTK2_CONFIG", "/nonexistent/gtk2.conf", TRUE);
    rg_theme *t = rg_theme_load("/nonexistent/gtk2.conf");
    g_unsetenv("RICE_GTK2_DESIGN_PATH");
    g_assert_null(t->des);
    rg_theme_free(t);
}

int main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);
    g_test_add_func("/design/legacy", test_no_design_uses_legacy);
    g_test_add_func("/design/family", test_design_family);
    g_test_add_func("/design/legacy-beats-design", test_legacy_beats_design);
    g_test_add_func("/design/block-beats-legacy", test_config_block_beats_legacy);
    g_test_add_func("/design/missing", test_missing_design);
    return g_test_run();
}
