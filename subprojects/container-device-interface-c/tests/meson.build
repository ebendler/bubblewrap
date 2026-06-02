test_fqdn = executable(
  'test-fqdn',
  'test-fqdn.c',
  dependencies: cdi_dep,
)

if meson.version().version_compare('>=0.50.0')
  test('cdi-fqdn', test_fqdn, protocol: 'tap')
else
  test('cdi-fqdn', test_fqdn)
endif
