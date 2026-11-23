/* Writes the gtkrc for the engine, or writes nothing.
 * rice-gtk2-rc [--config FILE] [--fallback] [--out FILE|-] [--fidelity] [--dump-design]   (default
 * out: rice-gtk2.gtkrc beside the config) SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "../core/theme.h"

static int usage(void)
{
    fputs("Usage: rice-gtk2-rc [--config FILE] [--fallback] [--out FILE|-] [--fidelity] "
          "[--dump-design]\n"
          "  --config  Config file (default: $RICE_GTK2_CONFIG or ~/.config/rice/gtk2.conf).\n"
          "  --fallback  Write the rc without the engine (colors and properties only), as "
          "rice-gtk2-fallback.gtkrc.\n"
          "  --out     gtkrc to write (default: rice-gtk2.gtkrc beside the config; - for stdout).\n"
          "  --fidelity  Print what the file asks and GTK 2 cannot draw, and the contrast "
          "corrections; write nothing.\n"
          "  --dump-design  Print the design profile in use; write nothing.\n",
          stderr);
    return 2;
}

int main(int argc, char **argv)
{
    const char *config = NULL, *out = NULL;
    gboolean fallback = FALSE, fidelity = FALSE, dump = FALSE;
    for (int i = 1; i < argc; ++i) {
        if ((!strcmp(argv[i], "--config") || !strcmp(argv[i], "-c")) && i + 1 < argc)
            config = argv[++i];
        else if ((!strcmp(argv[i], "--out") || !strcmp(argv[i], "-o")) && i + 1 < argc)
            out = argv[++i];
        else if (!strcmp(argv[i], "--fallback"))
            fallback = TRUE;
        else if (!strcmp(argv[i], "--fidelity"))
            fidelity = TRUE;
        else if (!strcmp(argv[i], "--dump-design"))
            dump = TRUE;
        else
            return usage();
    }
    rg_theme *t = rg_theme_load(config);
    if (g_getenv("RICE_GTK2_DEBUG") || t->problems->len) {
        for (guint i = 0; i < t->problems->len; ++i)
            fprintf(stderr,
                    "rice-gtk2-rc: %s: %s\n",
                    t->config_path,
                    (char *)g_ptr_array_index(t->problems, i));
        for (guint i = 0; i < t->unknown->len; ++i)
            fprintf(stderr,
                    "rice-gtk2-rc: %s: unknown key %s\n",
                    t->config_path,
                    (char *)g_ptr_array_index(t->unknown, i));
    }
    /* The contrast guard is never silent: each raised or failing role is printed. */
    for (guint i = 0; i < t->corrections->len; ++i)
        fprintf(
            stderr, "rice-gtk2-rc: contrast: %s\n", (char *)g_ptr_array_index(t->corrections, i));
    if (dump) {
        for (size_t i = 0; t->des && i < ricedes_dump_count(t->des); ++i)
            puts(ricedes_dump_at(t->des, i));
        rg_theme_free(t);
        return 0;
    }
    if (fidelity) {
        printf("design: %s\n",
               t->des && ricedes_name(t->des) ? ricedes_name(t->des)
                                              : "(none: legacy [Shape] Radius)");
        for (guint i = 0; i < t->downgrades->len; ++i)
            printf("not drawn: %s\n", (char *)g_ptr_array_index(t->downgrades, i));
        for (guint i = 0; i < t->corrections->len; ++i)
            printf("contrast: %s\n", (char *)g_ptr_array_index(t->corrections, i));
        if (!t->downgrades->len && !t->corrections->len)
            puts("nothing is dropped or corrected");
        rg_theme_free(t);
        return 0;
    }
    char *rc = rg_build_gtkrc_ex(t, !fallback);
    int status = 0;
    if (out && !strcmp(out, "-")) {
        fputs(rc, stdout);
    } else {
        char *dest =
            out ? g_strdup(out)
                : g_build_filename(g_path_get_dirname(t->config_path),
                                   fallback ? "rice-gtk2-fallback.gtkrc" : "rice-gtk2.gtkrc",
                                   NULL);
        char *tmp = g_strconcat(dest, ".tmp", NULL);
        GError *err = NULL;
        if (!g_file_set_contents(tmp, rc, -1, &err)) {
            fprintf(stderr, "rice-gtk2-rc: cannot write %s: %s\n", dest, err->message);
            g_error_free(err);
            status = 1;
        } else if (rename(tmp, dest) != 0) {
            fprintf(stderr, "rice-gtk2-rc: cannot write %s\n", dest);
            unlink(tmp);
            status = 1;
        }
        g_free(tmp);
        g_free(dest);
    }
    g_free(rc);
    rg_theme_free(t);
    return status;
}
