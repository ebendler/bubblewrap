# bwrap CDI Device Shortcut Design

## Summary

Add native CDI device consumption to `bwrap` through a repeatable
`--cdi-device FQDN` flag. The flag resolves standard CDI specs from
`/etc/cdi` and `/var/run/cdi`, merges the requested devices' `containerEdits`,
and expands the supported edits into existing `bwrap` setup operations.

The CDI parser, validator, registry, and edit-merging logic should live in a
standalone C library named `container-device-interface-c`. The library should be
installable for other C consumers and intentionally easy to vendor into this
Meson-based `bwrap` tree.

## Goals

- Let users request CDI devices with the standard CDI fully-qualified name
  shape, for example `nvidia.com/gpu=0`.
- Resolve specs from the standard CDI search paths only: `/etc/cdi` and
  `/var/run/cdi`.
- Keep `bwrap`'s CDI integration small by consuming typed, resolved edits from a
  library instead of embedding parser and registry internals in `bubblewrap.c`.
- Support both JSON and YAML CDI specs.
- Treat `bwrap` as a less capable abstraction than a full OCI runtime: apply
  edits it can represent, warn for unsupported edit classes, and continue.
- Make the standalone library usable as an installed dependency or a Meson
  subproject.

## Non-Goals

- Do not add a `--cdi-spec-dir` override in the initial design.
- Do not execute CDI hooks.
- Do not implement network-device movement, Intel RDT, cgroup/resource edits, or
  additional group setup in `bwrap`.
- Do not make `bwrap` a full OCI runtime or require an OCI spec as input.

## Architecture

The design has two layers.

`container-device-interface-c` owns CDI concerns: discovery, parsing,
validation, registry indexing, fully-qualified device name resolution,
`containerEdits` merging, and unsupported-field reporting. Its public API
returns typed structures and explicit errors. Public headers should avoid GLib
or other large framework types so small C projects can depend on it.

`bwrap` owns sandbox setup. It records requested CDI device names while parsing
arguments. After argument parsing, it asks the CDI library to resolve all
requested devices from the default registry. The resulting edits are appended to
the existing ordered `SetupOp` list. The rest of setup continues through the
same mount, env, bind, and exec paths already used by normal command-line
flags.

This boundary keeps YAML, JSON, schema, version, and registry details out of
`bwrap`.

## Standalone Library Shape

Suggested modules:

- `cdi_parse`: read `.json`, `.yaml`, and `.yml` files. Select format by file
  extension or leading `{`/`[`. Use `libyaml` for YAML and a small JSON parser
  dependency. Feed both formats into the same typed conversion path.
- `cdi_spec`: typed structs for `Spec`, `Device`, `ContainerEdits`,
  `DeviceNode`, `Mount`, `Hook`, `IntelRdt`, and `NetDevice`.
- `cdi_validate`: reject missing required fields, unknown fields, wrong types,
  invalid `kind`, invalid device names, invalid `NAME=VALUE` strings, invalid
  device permissions, empty mount paths, invalid hook names, duplicate net
  device names/interfaces, and invalid `intelRdt.closID`.
- `cdi_version`: enforce known CDI versions and version-gated fields, matching
  the existing Rust and TypeScript library behavior.
- `cdi_registry`: scan the standard directories, sort candidate spec files,
  follow readable symlinks, skip missing directories, collect parse errors, and
  index devices by fully-qualified name.
- `cdi_edits`: merge spec-level and device-level edits. Spec-level edits apply
  once per source spec; device-level edits preserve request order.

Example public API shape:

```c
CdiRegistry *cdi_registry_load_default (CdiErrorList **errors);
CdiResolvedEdits *cdi_registry_resolve_many (CdiRegistry  *registry,
                                             const char  **fqdns,
                                             size_t        n_fqdns,
                                             CdiError    **error);

const CdiEnv *cdi_resolved_edits_get_env (const CdiResolvedEdits *edits,
                                          size_t                 *n_env);
const CdiDeviceNode *cdi_resolved_edits_get_device_nodes (const CdiResolvedEdits *edits,
                                                          size_t                 *n_nodes);
const CdiMount *cdi_resolved_edits_get_mounts (const CdiResolvedEdits *edits,
                                               size_t                 *n_mounts);
CdiUnsupportedMask cdi_resolved_edits_get_unsupported (const CdiResolvedEdits *edits);

void cdi_registry_free (CdiRegistry *registry);
void cdi_resolved_edits_free (CdiResolvedEdits *edits);
void cdi_error_free (CdiError *error);
```

Memory ownership must be explicit. Objects returned by the library are freed by
matching `cdi_*_free()` calls.

## Meson And Vendoring Contract

The library should be Meson-first and install a pkg-config file named
`container-device-interface-c.pc`. Its Meson subproject must export the same
dependency object that installed consumers use:

```meson
cdi_dep = declare_dependency(
  include_directories: cdi_includes,
  link_with: libcdi,
)
```

`bwrap` can then consume it with a standard fallback:

```meson
option('cdi', type: 'feature', value: 'auto')

cdi_dep = dependency(
  'container-device-interface-c',
  fallback: ['container-device-interface-c', 'cdi_dep'],
  required: get_option('cdi'),
)
```

If `-Dcdi=enabled` is used and the library is unavailable, configuration fails.
If `-Dcdi=auto` and the dependency is unavailable, `bwrap` builds without
`--cdi-device`. If `-Dcdi=disabled`, no CDI parser dependencies are required.

Vendoring should require only adding `subprojects/container-device-interface-c`
or a `.wrap` file. `bwrap` should not need local patches to the library build.

## bwrap CLI Behavior

`--cdi-device FQDN` is repeatable:

```sh
bwrap --cdi-device nvidia.com/gpu=0 --cdi-device nvidia.com/gpu=1 ...
```

Missing or invalid requested FQDNs fail before the sandbox command is launched.
Discovery errors from unrelated specs are collected by the library and emitted
as warnings when CDI is used, but they do not block a valid requested device.
If the requested device's own spec is invalid or the device is unavailable,
`bwrap` fails before launching the sandbox command.

Directory priority follows the upstream CDI convention: later directories in
the configured list have higher priority, so `/var/run/cdi` overrides
`/etc/cdi` for duplicate device FQDNs. If two specs at the same priority define
the same FQDN, the library records a conflict and makes that FQDN unresolvable.

Supported translations:

- `env`: split each string on the first `=` and apply it like
  `--setenv NAME VALUE`.
- `deviceNodes`: bind `hostPath` if present, otherwise `path`, to `path` using
  device access, equivalent to `--dev-bind SRC DEST`.
- `mounts`: bind `hostPath` to `containerPath`. Use readonly bind if
  `options` contains `ro`; otherwise use writable bind.

Unsupported translations warn and continue:

- `hooks`: not executed by `bwrap`.
- `netDevices`: not moved because `bwrap` has no network-device transfer model.
- `additionalGids`: not applied because `bwrap` is not a full OCI runtime user
  setup layer.
- `intelRdt`: not applied because `bwrap` has no RDT/cgroup configuration
  surface.

Warnings should name the unsupported CDI edit class and say that the edit was
ignored.

## Testing

Library tests:

- Parse equivalent JSON and YAML fixtures into the same typed structs.
- Reject unknown fields, missing required fields, invalid kinds, invalid device
  names, bad env strings, invalid permissions, and version-gated fields.
- Cover registry discovery for missing directories, broken files, duplicate
  FQDN conflicts, directory priority, sorted file ordering, and multi-device
  resolution.
- Prove merge behavior: spec-level edits apply once per spec and device-level
  edits preserve requested order.

`bwrap` tests:

- Help output includes `--cdi-device` only when CDI support is compiled in.
- A fixture CDI device expands into visible env vars, device binds, and readonly
  or writable mounts.
- Missing FQDNs and invalid requested specs fail before running the command.
- Unsupported fields emit warnings while supported edits still apply.
- `-Dcdi=disabled` builds without CDI parser dependencies.

## Future Work

Future versions can consider a spec-directory override, richer CDI diagnostics,
or partial support for additional CDI fields if `bwrap` gains a natural way to
represent them.
