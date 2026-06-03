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
yaml_dep = dependency('yaml-0.1', required: true)
cdi_deps = [jansson_dep, yaml_dep]
cdi_sources = [
  'src/cdi-edits.c',
  'src/cdi-error.c',
  'src/cdi-fqdn.c',
  'src/cdi-parse.c',
  'src/cdi-registry.c',
  'src/cdi-yaml.c',
]
cdi_config_h = configuration_data()
cdi_config_h.set_quoted('CDI_VERSION_STRING', meson.project_version())
pkgconfig = import('pkgconfig')

configure_file(
  output: 'cdi-config.h',
  configuration: cdi_config_h,
)

if meson.is_subproject()
  libcdi = static_library(
    'container-device-interface-c',
    cdi_sources,
    include_directories: [cdi_includes, cdi_private_includes],
    dependencies: cdi_deps,
    install: false,
  )
else
  libcdi = library(
    'container-device-interface-c',
    cdi_sources,
    include_directories: [cdi_includes, cdi_private_includes],
    dependencies: cdi_deps,
    install: true,
  )
endif

cdi_dep = declare_dependency(
  include_directories: cdi_includes,
  link_with: libcdi,
  dependencies: cdi_deps,
)

if not meson.is_subproject()
  install_headers('include/cdi/cdi.h', subdir: 'cdi')
  pkgconfig.generate(
    libcdi,
    description: 'C library for Container Device Interface specs',
    filebase: 'container-device-interface-c',
    name: 'container-device-interface-c',
    requires_private: ['jansson', 'yaml-0.1'],
    version: meson.project_version(),
  )
endif

if not meson.is_subproject() and get_option('tests')
  libcdi_testing = static_library(
    'container-device-interface-c-testing',
    cdi_sources,
    include_directories: [cdi_includes, cdi_private_includes],
    dependencies: cdi_deps,
    c_args: ['-DCDI_TESTING'],
    install: false,
  )

  cdi_testing_dep = declare_dependency(
    include_directories: cdi_includes,
    link_with: libcdi_testing,
    dependencies: cdi_deps,
  )

  subdir('tests')
endif
