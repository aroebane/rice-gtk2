/* Renders widgets offscreen with the engine and checks pixels the theme decides.
 * Needs an X display (GTK 2 has no headless backend); skips without one.
 * RICE_RENDER_DIR=<dir> also writes PNGs for a visual check.
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <glib/gstdio.h>
#include <gtk/gtk.h>
#include <string.h>
#include <unistd.h>

#include "../src/core/theme.h"

static rg_theme *g_t;

static GdkPixbuf *shot(GtkWidget *w, int width, int height, const char *name)
{
    GtkWidget *win = gtk_offscreen_window_new();
    gtk_widget_set_size_request(win, width, height);
    gtk_container_add(GTK_CONTAINER(win), w);
    gtk_widget_show_all(win);
    gtk_widget_set_size_request(w, width, height);
    while (gtk_events_pending())
        gtk_main_iteration();
    gtk_widget_queue_draw(win);
    while (gtk_events_pending())
        gtk_main_iteration();
    GdkPixbuf *pb = gtk_offscreen_window_get_pixbuf(GTK_OFFSCREEN_WINDOW(win));
    const char *dir = g_getenv("RICE_RENDER_DIR");
    if (dir && pb) {
        char *f = g_strdup_printf("%s/%s.png", dir, name);
        gdk_pixbuf_save(pb, f, "png", NULL, NULL);
        g_free(f);
    }
    return pb;
}

static guint32 px(GdkPixbuf *pb, int x, int y)
{
    const guchar *p = gdk_pixbuf_get_pixels(pb) + y * gdk_pixbuf_get_rowstride(pb) +
                      x * gdk_pixbuf_get_n_channels(pb);
    return ((guint32)p[0] << 16) | ((guint32)p[1] << 8) | p[2];
}

static guint32 packed(rg_color c)
{
    char h[8];
    rg_hex(c, h);
    return (guint32)strtoul(h + 1, NULL, 16);
}

static void test_button(void)
{
    GdkPixbuf *pb = shot(gtk_button_new_with_label("Hello"), 120, 32, "button");
    g_assert_nonnull(pb);
    g_assert_cmphex(px(pb, 8, 16), ==, packed(g_t->button));
}

static void test_check_on(void)
{
    GtkWidget *c = gtk_check_button_new();
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(c), TRUE);
    GdkPixbuf *pb = shot(c, 40, 24, "check");
    g_assert_nonnull(pb);
    /* The box position depends on the widget's padding: look for the fill along the middle row. */
    gboolean found = FALSE;
    for (int x = 0; x < 40 && !found; ++x)
        found = px(pb, x, 12) == packed(g_t->primary);
    g_assert_true(found);
}

/* Equal to within one level a channel: cairo and rg_hex round a mixed colour differently. */
static gboolean near_px(guint32 a, guint32 b)
{
    for (int sh = 0; sh < 24; sh += 8) {
        const int d = (int)((a >> sh) & 0xffU) - (int)((b >> sh) & 0xffU);
        if (d < -1 || d > 1)
            return FALSE;
    }
    return TRUE;
}

/* The scrollbar thumb is ScrollBarWidth/2 thick and the bar is no thicker, so no empty strip. */
static void test_scroll_thumb(void)
{
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_ALWAYS);
    GtkWidget *tall = gtk_label_new("x");
    gtk_widget_set_size_request(tall, 10, 2000);
    gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(sw), tall);
    GdkPixbuf *pb = shot(sw, 200, 200, "scroll-thumb");
    g_assert_nonnull(pb);
    int count = 0, last = -1;
    for (int x = 0; x < 200; ++x)
        if (near_px(px(pb, x, 20), packed(g_t->thumb))) {
            ++count;
            last = x;
        }
    g_assert_cmpint(count, ==, MAX(g_t->shape.scrollbar_width / 2, 2));
    g_assert_cmpint(last, >=, 200 - 3);
}

/* The bar paints only its thumb: a red parent shows through everywhere else. */
static void test_scroll_transparent(void)
{
    GtkWidget *eb = gtk_event_box_new();
    const GdkColor red = {0, 0xffff, 0, 0};
    gtk_widget_modify_bg(eb, GTK_STATE_NORMAL, &red);
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_ALWAYS);
    GtkWidget *tall = gtk_label_new("x");
    gtk_widget_set_size_request(tall, 10, 2000);
    gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(sw), tall);
    gtk_container_add(GTK_CONTAINER(eb), sw);
    GdkPixbuf *pb = shot(eb, 200, 200, "scroll-transparent");
    g_assert_nonnull(pb);
    /* The thumb is short and at the top; the bar below it is the trough. */
    g_assert_true(near_px(px(pb, 200 - 2, 20), packed(g_t->thumb)));
    g_assert_cmpuint(px(pb, 200 - 2, 190), ==, 0xff0000u);
}

/* The focus ring of a check button goes round the whole button, not round its label. */
static void test_check_focus(void)
{
    GtkWidget *box = gtk_vbox_new(FALSE, 4);
    GtkWidget *c = gtk_check_button_new_with_label("Label text");
    GtkWidget *r = gtk_radio_button_new_with_label(NULL, "Radio");
    gtk_box_pack_start(GTK_BOX(box), c, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), r, FALSE, FALSE, 0);
    gtk_widget_set_can_focus(c, TRUE);
    GtkWidget *win = gtk_offscreen_window_new();
    gtk_container_add(GTK_CONTAINER(win), box);
    gtk_widget_show_all(win);
    gtk_widget_grab_focus(c);
    /* An offscreen window is never the active one: tell it so, or no widget has focus. */
    GdkEvent *fe = gdk_event_new(GDK_FOCUS_CHANGE);
    fe->focus_change.window = g_object_ref(gtk_widget_get_window(win));
    fe->focus_change.send_event = TRUE;
    fe->focus_change.in = TRUE;
    gtk_widget_event(win, fe);
    gdk_event_free(fe);
    gtk_widget_set_size_request(win, 200, 80);
    while (gtk_events_pending())
        gtk_main_iteration();
    GdkPixbuf *pb = gtk_offscreen_window_get_pixbuf(GTK_OFFSCREEN_WINDOW(win));
    const char *dir = g_getenv("RICE_RENDER_DIR");
    if (dir && pb) {
        char *f = g_strdup_printf("%s/check-focus.png", dir);
        gdk_pixbuf_save(pb, f, "png", NULL, NULL);
        g_free(f);
    }
    g_assert_true(gtk_widget_has_focus(c));
    g_assert_nonnull(pb);
    /* The ring touches the left edge of the button, where there is no label text. */
    const int ax = c->allocation.x, ay = c->allocation.y + c->allocation.height / 2;
    g_assert_true(near_px(px(pb, ax, ay), packed(g_t->focus)));
}

/* Scales and a progress bar, the first scale focused: a visual check of their corners. */
static void test_sliders(void)
{
    GtkWidget *box = gtk_vbox_new(FALSE, 10);
    GtkWidget *hs = gtk_hscale_new_with_range(0, 100, 1);
    gtk_range_set_value(GTK_RANGE(hs), 40);
    gtk_scale_set_draw_value(GTK_SCALE(hs), FALSE);
    GtkWidget *hs2 = gtk_hscale_new_with_range(0, 100, 1);
    gtk_range_set_value(GTK_RANGE(hs2), 70);
    gtk_scale_set_draw_value(GTK_SCALE(hs2), FALSE);
    GtkWidget *pg = gtk_progress_bar_new();
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(pg), 0.6);
    gtk_box_pack_start(GTK_BOX(box), hs, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), hs2, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), pg, FALSE, FALSE, 0);
    GtkWidget *win = gtk_offscreen_window_new();
    gtk_container_add(GTK_CONTAINER(win), box);
    gtk_widget_show_all(win);
    gtk_widget_grab_focus(hs);
    GdkEvent *fe = gdk_event_new(GDK_FOCUS_CHANGE);
    fe->focus_change.window = g_object_ref(gtk_widget_get_window(win));
    fe->focus_change.send_event = TRUE;
    fe->focus_change.in = TRUE;
    gtk_widget_event(win, fe);
    gdk_event_free(fe);
    gtk_widget_set_size_request(win, 240, 120);
    while (gtk_events_pending())
        gtk_main_iteration();
    GdkPixbuf *pb = gtk_offscreen_window_get_pixbuf(GTK_OFFSCREEN_WINDOW(win));
    const char *dir = g_getenv("RICE_RENDER_DIR");
    if (dir && pb) {
        char *f = g_strdup_printf("%s/sliders.png", dir);
        gdk_pixbuf_save(pb, f, "png", NULL, NULL);
        g_free(f);
    }
    g_assert_nonnull(pb);
}

/* A mixed window for a visual check: RICE_RENDER_DIR=<dir> writes gallery.png. */
static void test_gallery(void)
{
    GtkWidget *box = gtk_vbox_new(FALSE, 6);
    GtkWidget *combo = gtk_combo_box_new_text();
    gtk_combo_box_append_text(GTK_COMBO_BOX(combo), "eDP-1");
    gtk_combo_box_append_text(GTK_COMBO_BOX(combo), "HDMI-A-1");
    gtk_combo_box_set_active(GTK_COMBO_BOX(combo), 0);
    GtkWidget *centry = gtk_combo_box_entry_new_text();
    gtk_combo_box_append_text(GTK_COMBO_BOX(centry), "eDP-1");
    GtkWidget *nb = gtk_notebook_new();
    for (int i = 0; i < 3; ++i) {
        char *l = g_strdup_printf("Tab %d", i + 1);
        gtk_notebook_append_page(GTK_NOTEBOOK(nb), gtk_label_new("page"), gtk_label_new(l));
        g_free(l);
    }
    GtkWidget *frame = gtk_frame_new("Frame");
    gtk_container_add(GTK_CONTAINER(frame), gtk_label_new("inside"));
    GtkWidget *spin = gtk_spin_button_new_with_range(0, 10, 1);
    gtk_box_pack_start(GTK_BOX(box), combo, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), centry, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), spin, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), frame, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), nb, TRUE, TRUE, 0);
    g_assert_nonnull(shot(box, 320, 360, "gallery"));
}

/* Notebooks with the tabs on each side, the first one focused: a visual check of tab geometry. */
static void test_tabs(void)
{
    GtkWidget *grid = gtk_table_new(2, 2, TRUE);
    const GtkPositionType pos[4] = {GTK_POS_TOP, GTK_POS_BOTTOM, GTK_POS_LEFT, GTK_POS_RIGHT};
    GtkWidget *first = NULL;
    for (int k = 0; k < 4; ++k) {
        GtkWidget *nb = gtk_notebook_new();
        gtk_notebook_set_tab_pos(GTK_NOTEBOOK(nb), pos[k]);
        for (int i = 0; i < 3; ++i) {
            char *l = g_strdup_printf("Tab %d", i + 1);
            gtk_notebook_append_page(GTK_NOTEBOOK(nb), gtk_label_new("page"), gtk_label_new(l));
            g_free(l);
        }
        gtk_table_attach_defaults(GTK_TABLE(grid), nb, k % 2, k % 2 + 1, k / 2, k / 2 + 1);
        first = first ? first : nb;
    }
    GtkWidget *win = gtk_offscreen_window_new();
    gtk_container_add(GTK_CONTAINER(win), grid);
    gtk_widget_set_size_request(win, 420, 300);
    gtk_widget_show_all(win);
    gtk_widget_grab_focus(first);
    GdkEvent *fe = gdk_event_new(GDK_FOCUS_CHANGE);
    fe->focus_change.window = g_object_ref(gtk_widget_get_window(win));
    fe->focus_change.send_event = TRUE;
    fe->focus_change.in = TRUE;
    gtk_widget_event(win, fe);
    gdk_event_free(fe);
    while (gtk_events_pending())
        gtk_main_iteration();
    GdkPixbuf *pb = gtk_offscreen_window_get_pixbuf(GTK_OFFSCREEN_WINDOW(win));
    const char *dir = g_getenv("RICE_RENDER_DIR");
    if (dir && pb) {
        char *f = g_strdup_printf("%s/tabs.png", dir);
        gdk_pixbuf_save(pb, f, "png", NULL, NULL);
        g_free(f);
    }
    g_assert_nonnull(pb);
}

/* A focused list and a text view in scrolled windows: a visual check of the scrollbar and rings. */
static void test_scrolled(void)
{
    GtkWidget *box = gtk_hbox_new(TRUE, 8);
    GtkListStore *st = gtk_list_store_new(1, G_TYPE_STRING);
    for (int i = 0; i < 30; ++i) {
        GtkTreeIter it;
        gtk_list_store_append(st, &it);
        gtk_list_store_set(st, &it, 0, "eDP-1 1920x1080", -1);
    }
    GtkWidget *tv = gtk_tree_view_new_with_model(GTK_TREE_MODEL(st));
    gtk_tree_view_append_column(GTK_TREE_VIEW(tv),
                                gtk_tree_view_column_new_with_attributes(
                                    "Display", gtk_cell_renderer_text_new(), "text", 0, NULL));
    GtkWidget *sw1 = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sw1), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sw1), tv);
    GtkWidget *txt = gtk_text_view_new();
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(txt)),
                             "a\nb\nc\nd\ne\nf\ng\nh\ni\nj\nk\nl\nm\nn\no\np\nq\nr\ns\nt\nu",
                             -1);
    GtkWidget *sw2 = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sw2), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sw2), txt);
    gtk_box_pack_start(GTK_BOX(box), sw1, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), sw2, TRUE, TRUE, 0);
    GtkWidget *win = gtk_offscreen_window_new();
    gtk_container_add(GTK_CONTAINER(win), box);
    gtk_widget_set_size_request(win, 360, 160);
    gtk_widget_show_all(win);
    gtk_widget_grab_focus(tv);
    GdkEvent *fe = gdk_event_new(GDK_FOCUS_CHANGE);
    fe->focus_change.window = g_object_ref(gtk_widget_get_window(win));
    fe->focus_change.send_event = TRUE;
    fe->focus_change.in = TRUE;
    gtk_widget_event(win, fe);
    gdk_event_free(fe);
    while (gtk_events_pending())
        gtk_main_iteration();
    GdkPixbuf *pb = gtk_offscreen_window_get_pixbuf(GTK_OFFSCREEN_WINDOW(win));
    const char *dir = g_getenv("RICE_RENDER_DIR");
    if (dir && pb) {
        char *f = g_strdup_printf("%s/scrolled.png", dir);
        gdk_pixbuf_save(pb, f, "png", NULL, NULL);
        g_free(f);
    }
    g_assert_nonnull(pb);
}

static void test_entry(void)
{
    GdkPixbuf *pb = shot(gtk_entry_new(), 120, 28, "entry");
    g_assert_nonnull(pb);
    /* [Element.entry] Fill=#ff0000 of the test config reaches the pixels through the paint triple
     * flat_box:entry_bg:GtkEntry. */
    g_assert_cmphex(px(pb, 60, 14), ==, 0xff0000);
}

static void test_element_scope(void)
{
    /* The override names the entry only: a button next to it keeps the theme's own fill. */
    GdkPixbuf *pb = shot(gtk_button_new_with_label("Hello"), 120, 32, "button-scope");
    g_assert_nonnull(pb);
    g_assert_cmphex(px(pb, 8, 16), ==, packed(g_t->button));
}

int main(int argc, char **argv)
{
    /* The engine is found through GTK_PATH/2.10.0/engines/librice.so. */
    const char *so = g_getenv("RICE_GTK2_ENGINE");
    if (!so || !gtk_init_check(&argc, &argv))
        return 77; /* meson: skipped */
    char *tmp = g_dir_make_tmp("rice-gtk2-test-XXXXXX", NULL);
    char *eng = g_build_filename(tmp, "2.10.0", "engines", NULL);
    g_mkdir_with_parents(eng, 0700);
    char *link = g_build_filename(eng, "librice.so", NULL);
    if (symlink(so, link) != 0)
        return 1;
    g_setenv("GTK_PATH", tmp, TRUE);
    char *conf = g_build_filename(tmp, "gtk2.conf", NULL);
    g_file_set_contents(conf, "[Element.entry]\nFill=#ff0000\n", -1, NULL);
    g_setenv("RICE_GTK2_CONFIG", conf, TRUE);
    g_t = rg_theme_load(NULL);
    char *rc = rg_build_gtkrc(g_t);
    gtk_rc_parse_string(rc);
    g_free(rc);
    g_test_init(&argc, &argv, NULL);
    g_test_add_func("/render/button", test_button);
    g_test_add_func("/render/check-on", test_check_on);
    g_test_add_func("/render/entry", test_entry);
    g_test_add_func("/render/gallery", test_gallery);
    g_test_add_func("/render/tabs", test_tabs);
    g_test_add_func("/render/scrolled", test_scrolled);
    g_test_add_func("/render/sliders", test_sliders);
    g_test_add_func("/render/check-focus", test_check_focus);
    g_test_add_func("/render/scroll-thumb", test_scroll_thumb);
    g_test_add_func("/render/scroll-transparent", test_scroll_transparent);
    g_test_add_func("/render/element-scope", test_element_scope);
    int r = g_test_run();
    unlink(link);
    g_remove(eng);
    return r;
}
