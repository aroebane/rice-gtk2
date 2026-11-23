/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "exportenv.h"

#include <string.h>

static gboolean holds(const char *dir, const char *subdir, const char *glob)
{
    char *d = g_build_filename(dir, subdir, NULL);
    GDir *gd = g_dir_open(d, 0, NULL);
    gboolean found = FALSE;
    if (gd) {
        for (const char *n; !found && (n = g_dir_read_name(gd));)
            found = g_pattern_match_simple(glob, n);
        g_dir_close(gd);
    }
    g_free(d);
    return found;
}

/* Returns the cleaned, existing directories of a ':' list, reporting the rest. */
static GPtrArray *dirs_of(const char *key, const char *raw, GPtrArray *errors)
{
    GPtrArray *dirs = g_ptr_array_new_with_free_func(g_free);
    char **parts = g_strsplit(raw, ":", -1);
    for (char **p = parts; *p; ++p) {
        char *e = g_strstrip(*p);
        if (!*e)
            continue;
        char *abs = NULL;
        if (!strcmp(e, "~") || g_str_has_prefix(e, "~/"))
            abs = g_build_filename(g_get_home_dir(), e + (e[1] ? 2 : 1), NULL);
        else if (g_path_is_absolute(e))
            abs = g_strdup(e);
        else {
            g_ptr_array_add(errors,
                            g_strdup_printf("[Export] %s: '%s' is not an absolute path", key, e));
            continue;
        }
        char *clean = g_canonicalize_filename(abs, NULL);
        g_free(abs);
        if (!g_file_test(clean, G_FILE_TEST_IS_DIR)) {
            g_ptr_array_add(errors,
                            g_strdup_printf("[Export] %s: %s is not a directory", key, clean));
            g_free(clean);
            continue;
        }
        gboolean dup = FALSE;
        for (guint i = 0; i < dirs->len; ++i)
            dup = dup || !strcmp(g_ptr_array_index(dirs, i), clean);
        if (dup)
            g_free(clean);
        else
            g_ptr_array_add(dirs, clean);
    }
    g_strfreev(parts);
    return dirs;
}

static void
need(const char *key, GPtrArray *dirs, const char *subdir, const char *glob, GPtrArray *errors)
{
    for (guint i = 0; i < dirs->len; ++i)
        if (holds(g_ptr_array_index(dirs, i), subdir, glob))
            return;
    if (dirs->len)
        g_ptr_array_add(errors,
                        g_strdup_printf("[Export] %s: none of its directories holds %s%s%s",
                                        key,
                                        *subdir ? subdir : "",
                                        *subdir ? "/" : "",
                                        glob));
}

char *rg_export_env_path(const rg_theme *t)
{
    char *dir = g_path_get_dirname(t->config_path);
    char *p = g_build_filename(dir, "rice-gtk2.env", NULL);
    g_free(dir);
    return p;
}

char *rg_build_export_env(const rg_theme *t, GPtrArray *errors)
{
    const guint before = errors->len;
    for (guint i = 0; i < t->unknown->len; ++i) {
        const char *u = g_ptr_array_index(t->unknown, i);
        if (g_str_has_prefix(u, "[Export] "))
            g_ptr_array_add(
                errors, g_strdup_printf("%s is unknown; expected GTK_PATH, LD_LIBRARY_PATH", u));
    }
    const struct {
        const char *key, *raw;
    } vars[] = {{"GTK_PATH", t->export_gtk_path}, {"LD_LIBRARY_PATH", t->export_ld_path}};
    char *rc = g_build_filename(g_path_get_dirname(t->config_path), "rice-gtk2.gtkrc", NULL);
    if (!g_file_test(rc, G_FILE_TEST_IS_REGULAR))
        g_ptr_array_add(errors, g_strdup_printf("%s is missing: run rice-gtk2-rc first", rc));
    GString *out = g_string_new(NULL);
    g_string_append_printf(out, "GTK2_RC_FILES=%s\n", rc);
    g_free(rc);
    for (int v = 0; v < 2; ++v) {
        if (!vars[v].raw) {
            g_ptr_array_add(errors, g_strdup_printf("[Export] %s is not set", vars[v].key));
            continue;
        }
        GPtrArray *dirs = dirs_of(vars[v].key, vars[v].raw, errors);
        if (v == 0)
            need(vars[v].key, dirs, "2.10.0/engines", "librice.so", errors);
        else {
            need(vars[v].key, dirs, "", "librice-colors.so*", errors);
            need(vars[v].key, dirs, "", "librice-ini.so*", errors);
        }
        if (dirs->len) {
            g_ptr_array_add(dirs, NULL);
            char *joined = g_strjoinv(":", (char **)dirs->pdata);
            g_string_append_printf(out, "%s=%s\n", vars[v].key, joined);
            g_free(joined);
        }
        g_ptr_array_free(dirs, TRUE);
    }
    if (errors->len > before) {
        g_string_free(out, TRUE);
        return NULL;
    }
    return g_string_free(out, FALSE);
}
