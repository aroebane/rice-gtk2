project('rice-gtk2', ['c'],
  version: '0.1.0',
  license: 'GPL-3.0-or-later',
  meson_version: '>=1.0',
  default_options: ['c_std=gnu11', 'warning_level=2'])

gtk = dependency('gtk+-2.0', version: '>=2.24')
gmodule = dependency('gmodule-2.0')
colors = dependency('rice-colors')
ini = dependency('rice-ini')
des = dependency('rice-design')
m = meson.get_compiler('c').find_library('m')

# Pure data and color logic: no GTK widget code, so tests link only this.
elements = custom_target('rice-elements-table',
  input: 'data/element-hooks.yaml', output: 'elements-table.c',
  command: [find_program('python3'), files('src/core/elements.py'), '@INPUT@', '@OUTPUT@'])

core = static_library('rice-gtk2-core', 'src/core/theme.c', 'src/core/exportenv.c', elements,
  dependencies: [colors, ini, des, dependency('glib-2.0'), m], pic: true,
  include_directories: include_directories('src/core'),
  c_args: ['-DRG_DESIGN_DIR="' + get_option('prefix') / get_option('datadir') / 'rice-gtk2' / 'designs"'])
core_dep = declare_dependency(link_with: core, include_directories: include_directories('src/core'),
  dependencies: [colors, ini, des, dependency('glib-2.0'), m])

# GTK 2 finds engines at <GTK_PATH>/2.10.0/engines/lib<name>.so; the rc says engine "rice".
engine = shared_module('rice', 'src/engine/engine.c', 'src/engine/draw.c', 'src/engine/paint.c',
  dependencies: [core_dep, gtk, gmodule, m], name_prefix: 'lib',
  install: true, install_dir: get_option('libdir') / 'rice-gtk2/gtk/2.10.0/engines')

executable('rice-gtk2-env', 'src/tools/rice-gtk2-env.c', dependencies: [core_dep], install: true)
executable('rice-gtk2-rc', 'src/tools/rice-gtk2-rc.c', dependencies: [core_dep], install: true)

install_data('data/designs/sharp.ini', 'data/designs/soft.ini', 'data/designs/industrial.ini',
  install_dir: get_option('datadir') / 'rice-gtk2' / 'designs')
install_data('data/gtk2.conf', 'data/gtk2-palette.ini', install_dir: get_option('datadir') / 'rice-gtk2')

if get_option('tests')
  subdir('tests')
endif
