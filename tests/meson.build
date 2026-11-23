t = executable('test-theme', 'test-theme.c', dependencies: [core_dep])
test('theme', t)

r = executable('test-render', 'test-render.c', dependencies: [core_dep, gtk])
test('render', r, env: {'RICE_GTK2_ENGINE': engine.full_path()}, depends: engine)

d = executable('test-design', 'test-design.c', dependencies: [core_dep],
  c_args: ['-DSOFT_INI="' + meson.project_source_root() / 'data/designs/soft.ini"'])
test('design', d)
