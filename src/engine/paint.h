/* The GtkStyleClass draw functions. SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RICEGTK2_PAINT_H
#define RICEGTK2_PAINT_H

#include <gtk/gtk.h>

/* Installs every draw function; parent is what an unhandled call falls back to. */
void rg_paint_install(GtkStyleClass *klass, GtkStyleClass *parent);

#endif
