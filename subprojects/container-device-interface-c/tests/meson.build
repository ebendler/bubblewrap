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

if meson.version().version_compare('>=0.50.0')
  test('cdi-fqdn', test_fqdn, protocol: 'tap')
  test('cdi-edits', test_edits, protocol: 'tap')
else
  test('cdi-fqdn', test_fqdn)
  test('cdi-edits', test_edits)
endif
