project(
  'container-device-interface-c',
  'c',
  version: '0.1.0',
  meson_version: '>=0.49.0',
  default_options: ['warning_level=2'],
)

cdi_includes = include_directories('include')
cdi_private_includes = include_directories('.')
jansson_dep = dependency('jansson', required: true)
cdi_sources = [
  'src/cdi-edits.c',
  'src/cdi-error.c',
  'src/cdi-fqdn.c',
  'src/cdi-parse.c',
]
cdi_config_h = configuration_data()
cdi_config_h.set_quoted('CDI_VERSION_STRING', meson.project_version())

configure_file(
  output: 'cdi-config.h',
  configuration: cdi_config_h,
)

libcdi = library(
  'container-device-interface-c',
  cdi_sources,
  include_directories: [cdi_includes, cdi_private_includes],
  dependencies: [jansson_dep],
  install: not meson.is_subproject(),
)

cdi_dep = declare_dependency(
  include_directories: cdi_includes,
  link_with: libcdi,
  dependencies: [jansson_dep],
)

if not meson.is_subproject()
  install_headers('include/cdi/cdi.h', subdir: 'cdi')
endif

if not meson.is_subproject() and get_option('tests')
  libcdi_testing = static_library(
    'container-device-interface-c-testing',
    cdi_sources,
    include_directories: [cdi_includes, cdi_private_includes],
    dependencies: [jansson_dep],
    c_args: ['-DCDI_TESTING'],
    install: false,
  )

  cdi_testing_dep = declare_dependency(
    include_directories: cdi_includes,
    link_with: libcdi_testing,
    dependencies: [jansson_dep],
  )

  subdir('tests')
endif
