# Credits

rice-gtk2 is distributed under GPL-3.0-or-later (see `LICENSE`, `NOTICE`).

The engine and the rc generator are written for this project. The projects below were read as
references for how a GTK 2 theme engine is loaded and how it paints; they are credited here with
thanks to their authors. The licence of each is listed so that a reader can see what it is; none of
those licences applies to rice-gtk2.

Each entry gives the upstream repository, the commit that was read and the licence as stated in
that commit.

## Main inspiration

### GTK 2
- Upstream: https://gitlab.gnome.org/GNOME/gtk (branch `gtk-2-24`, commit `6863194`, 2020-12-20,
  tag `2.24.33`).
- Licence: LGPL-2.0-or-later, as the source file headers state it (`gtk/gtkrc.c` read). `COPYING`
  holds the Library GPL 2 text.
- Inspired: the engine module interface (`theme_init`, `theme_create_rc_style`), the rc parser's
  `engine` block, the `GtkStyleClass` paint functions and their detail strings, which are what each
  `[Element.<id>]` is matched on.

## Also studied

These were read for the engine API and the way existing engines draw. The licence line is what the
commit states.

| Project | Upstream | Commit | Licence |
|---|---|---|---|
| gtk-engines | https://gitlab.gnome.org/Archive/gtk-engines | `6cca0d1` | LGPL 2.1 text in `COPYING`; the source file read states LGPL 2.1 or later |
| Murrine | https://gitlab.gnome.org/Archive/murrine | `f96e446` | LGPL 3 text in `COPYING`, LGPL 2.1 text in `COPYING.2.1`; the source file read states Library GPL 2 or later |
| QtCurve | https://github.com/KDE/qtcurve | `4d8fc76` | LGPL 2.1 text in `COPYING`; the source file read states LGPL 2.1 or later |

## Shared with rice-gtk3 and rice-gtk4

The state model, the `[Control]` paint tables, the contrast rules and the `[Element.<id>]`
override scheme of rice-gtk2 are those of rice-gtk3 and rice-gtk4. The references listed in the
`CREDITS.md` of those projects inspired them. They are not repeated here: the commit and the
licence of each are recorded there, where they were checked.

## Dependencies

Linked, not bundled; see `NOTICE`: rice-colors (GPL-3.0-or-later), rice-ini (GPL-3.0-or-later),
rice-design (GPL-3.0-or-later), GTK 2 (LGPL-2.0-or-later).
