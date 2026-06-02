test_fqdn = executable(
  'test-fqdn',
  'test-fqdn.c',
  dependencies: cdi_dep,
)

test_edits = executable(
  'test-edits',
  'test-edits.c',
  dependencies: cdi_testing_dep,
  c_args: ['-DCDI_TESTING'],
)

cdi_fixture_dir = join_paths(meson.current_source_dir(), 'fixtures')

test_parse = executable(
  'test-parse',
  'test-parse.c',
  dependencies: cdi_testing_dep,
  c_args: ['-DCDI_TESTING'],
)

test_registry = executable(
  'test-registry',
  'test-registry.c',
  dependencies: cdi_testing_dep,
  c_args: ['-DCDI_TESTING'],
)

if meson.version().version_compare('>=0.50.0')
  test('cdi-fqdn', test_fqdn, protocol: 'tap')
  test('cdi-edits', test_edits, protocol: 'tap')
  test('cdi-parse', test_parse, args: [cdi_fixture_dir], protocol: 'tap')
  test('cdi-registry', test_registry, args: [meson.current_source_dir()], protocol: 'tap')
else
  test('cdi-fqdn', test_fqdn)
  test('cdi-edits', test_edits)
  test('cdi-parse', test_parse, args: [cdi_fixture_dir])
  test('cdi-registry', test_registry, args: [meson.current_source_dir()])
endif
