# rice-gtk2

The GTK 2 theme engine: one compiled theme engine, `librice.so`,
plus `rice-gtk2-rc`, which writes the gtkrc that selects it. Both are built from one config
and one palette file. No external theme, no animations.

## Build

    make build
    make check          # format-check, test, lint (clang-tidy)
    make compdb         # compile_commands.json for clangd, via bear

Needs GTK 2.24, meson, and `rice-colors` and `rice-ini` installed (found with
pkg-config; set `PKG_CONFIG_PATH` if they are outside the default path). The render tests
need an X display and are skipped without one; set `RICE_RENDER_DIR=<dir>` to also write
PNGs. Everything lands in `.build/`.

## Install

    make install             # PREFIX defaults to ~/.local
    make install PREFIX=<dir>
    make uninstall

The engine goes to `PREFIX/lib/rice-gtk2/gtk/2.10.0/engines/librice.so`, the tools to
`PREFIX/bin`, samples to `PREFIX/share/rice-gtk2/`. Nothing is written to system
directories or to your config, and no sudo is needed.

## Use

GTK 2 finds engines at `<GTK_PATH>/2.10.0/engines/lib<name>.so`, and the gtkrc says `engine "rice"`:

    GTK_PATH=<prefix>/lib/rice-gtk2/gtk LD_LIBRARY_PATH=<prefix>/lib \
    GTK2_RC_FILES=<dir>/rice-gtk2.gtkrc <app>

`rice-gtk2-rc [--config FILE] [--out FILE|-]` writes the gtkrc (default:
`rice-gtk2.gtkrc` beside the config). The gtkrc sets the five-state colors, the style
properties (no scrollbar steppers, sizes from `[Shape]`), the font and icon theme, the link
colors, and named colors in `gtk-color-scheme` (`success_color`, `warning_color`,
`error_color` from the palette).

`rice-gtk2-rc --fallback` writes the same colors and style properties without
`engine "rice"` (`rice-gtk2-fallback.gtkrc`), for a machine where `librice.so` is not
installed: stock drawing, same colors.

## Environment file

List the directories in `gtk2.conf`, as absolute paths separated by `:`:

    [Export]
    GTK_PATH=<prefix>/lib/rice-gtk2/gtk
    LD_LIBRARY_PATH=<prefix>/lib

`rice-gtk2-env [--config FILE] [--out FILE|-]` checks that each directory exists and holds
`2.10.0/engines/librice.so` or the two libraries, and that `rice-gtk2.gtkrc` exists beside the
config. It then writes `rice-gtk2.env` atomically (or writes nothing and exits non-zero). It
adds `GTK2_RC_FILES` itself. The consumer (systemd, a session script) prepends the directories to
its existing values. An unknown key in `[Export]` is an error.

## Config

`$RICE_GTK2_CONFIG`, else `$XDG_CONFIG_HOME/rice/gtk2.conf`. Systemd-style INI; see
`data/gtk2.conf` (every value there is a built-in default). Set `RICE_GTK2_DEBUG=1` to print
config problems and unknown keys.

Colors come from a palette file: `[Source] Path=` (default `gtk2-palette.ini` beside the
config). `[Palette]` holds the thirteen palette roles; `[Control]` is optional and holds roles that
are already derived. `[Theme] Mode=` picks light or dark. `[Colors]` in the config overrides
key by key. A missing palette falls back to built-in defaults.

## State behaviour

`[State]`, `[Contrast]`, `[Focus]`, `[Selection]` and `[Motion]` in `gtk2.conf` (or in the palette
file; the config wins key by key) set the hover and pressed layers, the disabled amounts, the
contrast floors and whether a failing role is raised or only reported. `data/gtk2.conf` lists each
key with its default. `[Control.outline]`, `[Control.flat]` and `[Control.solid]` in the palette
file say what each emphasis paints per state.

The contrast guard raises a muted text, border, focus, accent or primary colour that falls under
its floor (`[Contrast] Enforce=false` only reports it). Each correction is printed to stderr by
`rice-gtk2-rc`.

The default disabled text and disabled fill now follow `DisabledContent=0.38` and
`DisabledContainer=0.12`, as in rice-gtk3 and rice-gtk4; before, they were fixed mixes. Hover (0.08)
and pressed (0.14) are the same as before.

`[Emphasis]` sets how a family rests: `Button`, `Input`, `Tab`, `Row`, `MenuItem`, each `outline`,
`flat`, `solid` or `default`.

## Element hooks

`[Element.<id>]` overrides one element. An id is one of those in `data/element-hooks.yaml` (191 of them); an
unknown id or key is reported, never ignored. `Fill`, `Text`, `Border`, `Radius`, `BorderWidth`
and `Emphasis` are drawn. An element is found by the `gtk_paint_*` call it makes (function, detail,
widget class), listed in `data/element-hooks.yaml`; the deepest widget class wins. An id that no
paint call names is accepted and reported as having nothing to change.

## Shapes

Every shape follows the design's family for the element it belongs to (`[Element.*] Radius`
first), as in rice-gtk3 and rice-gtk4:

- The scrollbar bar is exactly as thick as its thumb: `ScrollBarWidth / 2` (at least 2), with the
  corners of a button, so there is no empty strip beside it. Nothing else is painted: the trough is
  transparent, so the window colour shows wherever the thumb is not. GTK 2 lays a scrollbar beside
  its content and has no overlay scrolling, so nothing of the content lies behind the bar. The thumb colours are rice-gtk3's and rice-gtk4's (35% text over the window, 50% on
  hover, 65% pressed). Its minimum length is `3 * ScrollBarWidth`. A scrolled window adds no
  spacing of its own (`scrollbar-spacing = 0`).
- The scale trough is square and `IndicatorSize / 4` thick. The scale knob and the progress bar
  and its trough take the `slider` and `progress` corners; where the design leaves those a pill
  (a circle on so small a box), they take the `indicator` corners instead. A radius set below a
  pill is kept. The radio button takes the `radio` corners.
- A focus ring is drawn round the element, not its label: the whole check or radio button, the
  expander arrow and label, the tab. It takes that element's corners (`check`, `row`, `tab`); only
  a ring with no element of its own reads the `focus` family.
- The selected tab is painted the size of the others (GTK 2 gives it the frame thickness on the
  side away from the page), so it never stands taller or overlaps its surroundings. It is marked
  by its fill and an accent line (`max(BorderWidth, 2)` thick) along its outer edge, inside the
  tab and clipped to its corners. The page frame is drawn whole, with no gap under the selected
  tab, so the tab stops at the frame line instead of running over it. The grip and handle dots
  are square.
- An entry that shares an edge with a button (a spin button's arrows, a combo box entry's arrow) and
  that button are square on the shared side, so the focus ring never rounds into the seam.
- A focused scale rings its knob, with the knob's corners, not the whole trough.
- A tab takes the `tab` corners except on the side that joins the page, which stays square so it
  never rounds into the page frame; its focus ring is drawn inside the tab, off the page frame.

## Designs

`[Design] Name=` or `[Design] Path=` picks a design file (`data/designs/`: `soft`, `sharp`,
`industrial`); `RICE_GTK2_DESIGN` (a name), `RICE_GTK2_DESIGN_PATH` (a file) and
`RICE_GTK2_DESIGN_DIR` (a `:` list of folders) take precedence. `rice-gtk2-rc --dump-design` prints
what the design file resolved to.

## What was dropped

`rice-gtk2-rc --fidelity` (or `RICE_GTK2_DEBUG=1` for the engine) prints what the config asked for
and GTK 2 does not draw, and every contrast correction; with nothing to say it prints that nothing
is dropped or corrected.

## Limits

An app that sets its own colors (a text tag, a pixmap, `gdk_color_parse`) keeps them: GTK 2
has no way for a theme to override those. The status colors have no GTK 2 widget that reads
them; they are exported as named colors for rc files and apps.

Asked for in the config and not drawn, so reported: `[Motion] Enabled=true` (paint calls are
one-shot draws), `[State] StatusTint` (no status-filled widget), `[Focus] Visible=always` (no
keyboard/pointer focus distinction), `[Focus] Mode=outer` (a paint is clipped to the widget's box,
so the ring is drawn inside it), and `PaddingX`, `PaddingY` and `MinHeight` of an `[Element.*]` (a
GTK 2 theme sets thickness for a whole widget class, not per element).
