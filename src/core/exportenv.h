/* The environment a consumer sets so GTK 2 finds the engine. SPDX-License-Identifier:
 * GPL-3.0-or-later */
#ifndef RICEGTK2_EXPORTENV_H
#define RICEGTK2_EXPORTENV_H

#include "theme.h"

/* Checks [Export] of the loaded config and returns the KEY=VALUE lines (newline separated),
 * or NULL with one message per problem appended to errors. */
char *rg_build_export_env(const rg_theme *t, GPtrArray *errors);

/* rice-gtk2.env beside the config. */
char *rg_export_env_path(const rg_theme *t);

#endif
