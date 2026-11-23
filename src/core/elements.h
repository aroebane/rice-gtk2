/* rice-gtk2 core: the element manifest (data/element-hooks.yaml) as a table, for [Element.<id>].
 * SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RICEGTK2_ELEMENTS_H
#define RICEGTK2_ELEMENTS_H

#include <stddef.h>

/* One gtk_paint_<fn> call: the detail string it passes and the GType name of the widget class
 * that makes it (derived widgets match too). A NULL fn ends a list. */
typedef struct {
    const char *fn, *detail, *widget;
} rg_hook;

typedef struct {
    const char *id;
    const rg_hook *hooks; /* terminated by an entry with a NULL fn */
} rg_element_def;

extern const rg_element_def rg_element_defs[];
extern const unsigned rg_element_def_count;

/* The manifest entry named id, or NULL. */
const rg_element_def *rg_element_find(const char *id);

#endif
