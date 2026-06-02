# bwrap CDI Device Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a repeatable `bwrap --cdi-device FQDN` shortcut backed by a vendorable standalone C CDI parser and registry library.

**Architecture:** Build `container-device-interface-c` as a Meson subproject under `subprojects/`, with an installed-library shape and a `cdi_dep` dependency object for vendoring. `bwrap` depends only on the typed resolved-edit API and translates supported CDI edits into existing setup operations.

**Tech Stack:** C, Meson, TAP-style tests, `jansson` for JSON, `libyaml` via `yaml-0.1` for YAML, existing `bwrap` setup operations.

---

## File Structure

Create the vendorable library under `subprojects/container-device-interface-c/`:

- `subprojects/container-device-interface-c/meson.build`: standalone and subproject build, exports `cdi_dep`.
- `subprojects/container-device-interface-c/meson_options.txt`: defines no options initially and keeps room for future project options.
- `subprojects/container-device-interface-c/include/cdi/cdi.h`: public API with opaque ownership and typed read-only accessors.
- `subprojects/container-device-interface-c/src/cdi-private.h`: internal structs, ownership helpers, parser helpers.
- `subprojects/container-device-interface-c/src/cdi-error.c`: error and error-list helpers.
- `subprojects/container-device-interface-c/src/cdi-fqdn.c`: kind, device name, and FQDN parsing.
- `subprojects/container-device-interface-c/src/cdi-edits.c`: typed edit storage, merge behavior, unsupported mask.
- `subprojects/container-device-interface-c/src/cdi-parse.c`: format selection, `json_t` to typed structs, validation.
- `subprojects/container-device-interface-c/src/cdi-yaml.c`: YAML to `json_t` conversion.
- `subprojects/container-device-interface-c/src/cdi-registry.c`: default directory discovery, priority/conflict handling, resolve-many.
- `subprojects/container-device-interface-c/tests/meson.build`: library tests.
- `subprojects/container-device-interface-c/tests/test-fqdn.c`: FQDN tests.
- `subprojects/container-device-interface-c/tests/test-edits.c`: merge and accessor tests.
- `subprojects/container-device-interface-c/tests/test-parse.c`: JSON/YAML parse and validation tests.
- `subprojects/container-device-interface-c/tests/test-registry.c`: discovery, priority, conflict, resolve-many tests.
- `subprojects/container-device-interface-c/tests/fixtures/`: CDI spec fixtures.

Modify `bwrap`:

- `meson_options.txt`: add `cdi` feature option.
- `meson.build`: discover installed or vendored CDI library, define `HAVE_CDI`, and link `bwrap`.
- `bubblewrap.c`: parse `--cdi-device`, resolve devices after argument parsing, append setup operations, warn/drop unsupported edits.
- `bwrap.xml`: document `--cdi-device`.
- `tests/meson.build`: add CDI integration test when CDI is enabled.
- `tests/test-cdi.sh`: exercise `--cdi-device` through standard CDI paths using an outer `bwrap` namespace.
- `tests/fixtures/cdi/`: bwrap integration fixtures.

### Task 1: Add CDI Subproject Build Skeleton

**Files:**
- Create: `subprojects/container-device-interface-c/meson.build`
- Create: `subprojects/container-device-interface-c/meson_options.txt`
- Create: `subprojects/container-device-interface-c/include/cdi/cdi.h`
- Create: `subprojects/container-device-interface-c/src/cdi-private.h`
- Create: `subprojects/container-device-interface-c/src/cdi-error.c`
- Create: `subprojects/container-device-interface-c/tests/meson.build`
- Create: `subprojects/container-device-interface-c/tests/test-fqdn.c`

- [ ] **Step 1: Write the failing public-header smoke test**

Create `subprojects/container-device-interface-c/tests/test-fqdn.c`:

```c
#include <cdi/cdi.h>
#include <stdio.h>

int
main (void)
{
  printf ("1..2\n");
  printf ("%s - version string is present\n",
          cdi_version_string ()[0] != '\0' ? "ok 1" : "not ok 1");
  printf ("%s - malformed FQDN is rejected\n",
          !cdi_is_qualified_name ("not-a-device") ? "ok 2" : "not ok 2");
  return 0;
}
```

- [ ] **Step 2: Run the test to verify it fails before the skeleton exists**

Run:

```sh
meson setup _build-cdi-plan -Dtests=false
meson test -C _build-cdi-plan cdi-fqdn --verbose
```

Expected: configure or compile fails because the subproject and `cdi_is_qualified_name()` do not exist.

- [ ] **Step 3: Add the minimal library skeleton**

Create `subprojects/container-device-interface-c/include/cdi/cdi.h`:

```c
#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

const char *cdi_version_string (void);
bool cdi_is_qualified_name (const char *value);

typedef struct CdiRegistry CdiRegistry;
typedef struct CdiResolvedEdits CdiResolvedEdits;
typedef struct CdiError CdiError;
typedef struct CdiErrorList CdiErrorList;

#ifdef __cplusplus
}
#endif
```

Create `subprojects/container-device-interface-c/src/cdi-private.h`:

```c
#pragma once

#include <cdi/cdi.h>

#define CDI_VERSION_STRING "0.1.0"
```

Create `subprojects/container-device-interface-c/src/cdi-error.c`:

```c
#include "cdi-private.h"

const char *
cdi_version_string (void)
{
  return CDI_VERSION_STRING;
}

bool
cdi_is_qualified_name (const char *value)
{
  const char *eq = value != NULL ? strchr (value, '=') : NULL;
  return value != NULL && value[0] != '\0' && value[0] != '/' &&
         eq != NULL && eq != value && eq[1] != '\0';
}
```

Create `subprojects/container-device-interface-c/meson.build`:

```meson
project(
  'container-device-interface-c',
  'c',
  version: '0.1.0',
  meson_version: '>=0.49.0',
  default_options: ['warning_level=2'],
)

cdi_includes = include_directories('include')
cdi_sources = [
  'src/cdi-error.c',
]

libcdi = library(
  'container-device-interface-c',
  cdi_sources,
  include_directories: cdi_includes,
  install: true,
)

cdi_dep = declare_dependency(
  include_directories: cdi_includes,
  link_with: libcdi,
)

install_headers('include/cdi/cdi.h', subdir: 'cdi')

if not meson.is_subproject()
  subdir('tests')
endif
```

Create `subprojects/container-device-interface-c/meson_options.txt`:

```meson
option('tests', type: 'boolean', value: true, description: 'build CDI library tests')
```

Create `subprojects/container-device-interface-c/tests/meson.build`:

```meson
test_fqdn = executable(
  'test-fqdn',
  'test-fqdn.c',
  dependencies: cdi_dep,
)

test('cdi-fqdn', test_fqdn, protocol: 'tap')
```

- [ ] **Step 4: Run the test to verify it passes**

Run:

```sh
meson setup _build-cdi-plan subprojects/container-device-interface-c
meson test -C _build-cdi-plan cdi-fqdn --verbose
```

Expected: `2/2` TAP assertions pass.

- [ ] **Step 5: Commit**

```sh
git add subprojects/container-device-interface-c
git commit -m "build: add CDI C subproject skeleton"
```

### Task 2: Implement FQDN Parsing And Errors

**Files:**
- Modify: `subprojects/container-device-interface-c/include/cdi/cdi.h`
- Create: `subprojects/container-device-interface-c/src/cdi-fqdn.c`
- Modify: `subprojects/container-device-interface-c/src/cdi-error.c`
- Modify: `subprojects/container-device-interface-c/src/cdi-private.h`
- Modify: `subprojects/container-device-interface-c/meson.build`
- Modify: `subprojects/container-device-interface-c/tests/test-fqdn.c`

- [ ] **Step 1: Expand the failing FQDN and error tests**

Replace `test-fqdn.c` with:

```c
#include <cdi/cdi.h>
#include <stdio.h>
#include <string.h>

static unsigned int n = 0;

static void
ok (int condition, const char *name)
{
  printf ("%s %u - %s\n", condition ? "ok" : "not ok", ++n, name);
}

int
main (void)
{
  CdiQualifiedName parsed = {0};
  CdiError *error = NULL;

  printf ("1..8\n");
  ok (cdi_is_qualified_name ("nvidia.com/gpu=0"), "valid FQDN");
  ok (!cdi_is_qualified_name ("plain"), "plain string rejected");
  ok (!cdi_is_qualified_name ("/dev/null"), "path rejected");
  ok (!cdi_is_qualified_name ("nvidia.com/gpu="), "empty device rejected");
  ok (cdi_parse_qualified_name ("nvidia.com/gpu=0", &parsed, &error), "parse valid FQDN");
  ok (strcmp (parsed.kind, "nvidia.com/gpu") == 0, "kind parsed");
  ok (strcmp (parsed.name, "0") == 0, "device name parsed");
  cdi_qualified_name_clear (&parsed);
  ok (!cdi_parse_qualified_name ("bad", &parsed, &error) &&
      error != NULL &&
      strstr (cdi_error_message (error), "invalid CDI device name") != NULL,
      "invalid parse returns error");
  cdi_error_free (error);
  return 0;
}
```

- [ ] **Step 2: Run the test to verify it fails**

Run:

```sh
meson test -C _build-cdi-plan cdi-fqdn --verbose
```

Expected: compile fails because `CdiQualifiedName`, `cdi_parse_qualified_name()`, `cdi_qualified_name_clear()`, and `cdi_error_message()` are undefined.

- [ ] **Step 3: Add public error and FQDN APIs**

Append to `include/cdi/cdi.h`:

```c
typedef struct
{
  char *kind;
  char *name;
} CdiQualifiedName;

bool cdi_parse_qualified_name (const char       *value,
                               CdiQualifiedName *out,
                               CdiError        **error);
void cdi_qualified_name_clear (CdiQualifiedName *name);

const char *cdi_error_message (const CdiError *error);
void cdi_error_free (CdiError *error);
```

Replace `src/cdi-private.h` with:

```c
#pragma once

#include <cdi/cdi.h>
#include <stdarg.h>
#include <stdlib.h>

#define CDI_VERSION_STRING "0.1.0"

struct CdiError
{
  char *message;
};

char *cdi_strdup (const char *value);
char *cdi_strndup (const char *value, size_t len);
void cdi_set_error (CdiError **error, const char *format, ...)
  __attribute__((format (printf, 2, 3)));
```

Replace `src/cdi-error.c` with:

```c
#include "cdi-private.h"

#include <stdio.h>
#include <string.h>

const char *
cdi_version_string (void)
{
  return CDI_VERSION_STRING;
}

char *
cdi_strdup (const char *value)
{
  size_t len = strlen (value) + 1;
  char *copy = malloc (len);
  if (copy != NULL)
    memcpy (copy, value, len);
  return copy;
}

char *
cdi_strndup (const char *value, size_t len)
{
  char *copy = malloc (len + 1);
  if (copy != NULL)
    {
      memcpy (copy, value, len);
      copy[len] = '\0';
    }
  return copy;
}

void
cdi_set_error (CdiError **error, const char *format, ...)
{
  va_list ap;
  char *message = NULL;

  if (error == NULL)
    return;

  va_start (ap, format);
  if (vasprintf (&message, format, ap) < 0)
    message = NULL;
  va_end (ap);

  *error = malloc (sizeof **error);
  if (*error == NULL)
    {
      free (message);
      return;
    }
  (*error)->message = message != NULL ? message : cdi_strdup ("out of memory");
}

const char *
cdi_error_message (const CdiError *error)
{
  return error != NULL && error->message != NULL ? error->message : "";
}

void
cdi_error_free (CdiError *error)
{
  if (error != NULL)
    {
      free (error->message);
      free (error);
    }
}
```

Create `src/cdi-fqdn.c`:

```c
#include "cdi-private.h"

#include <ctype.h>
#include <stdbool.h>
#include <string.h>

static bool
is_alpha_num (char c)
{
  return isalnum ((unsigned char) c) != 0;
}

static bool
is_letter (char c)
{
  return isalpha ((unsigned char) c) != 0;
}

static bool
is_valid_vendor_or_class (const char *name, size_t len)
{
  size_t i;

  if (len < 2 || !is_letter (name[0]) || !is_alpha_num (name[len - 1]))
    return false;

  for (i = 1; i + 1 < len; i++)
    if (!is_alpha_num (name[i]) && name[i] != '_' && name[i] != '-' && name[i] != '.')
      return false;

  return true;
}

static bool
is_valid_device_name (const char *name)
{
  size_t i;
  size_t len = strlen (name);

  if (len == 0 || !is_alpha_num (name[0]))
    return false;
  if (len == 1)
    return true;

  for (i = 1; i + 1 < len; i++)
    if (!is_alpha_num (name[i]) && name[i] != '_' && name[i] != '-' &&
        name[i] != '.' && name[i] != ':')
      return false;

  return is_alpha_num (name[len - 1]);
}

static bool
is_valid_kind (const char *kind, size_t len)
{
  const char *slash = memchr (kind, '/', len);
  size_t vendor_len;
  size_t class_len;

  if (slash == NULL || memchr (slash + 1, '/', len - (size_t)(slash - kind) - 1) != NULL)
    return false;

  vendor_len = (size_t)(slash - kind);
  class_len = len - vendor_len - 1;
  return is_valid_vendor_or_class (kind, vendor_len) &&
         is_valid_vendor_or_class (slash + 1, class_len);
}

bool
cdi_parse_qualified_name (const char *value, CdiQualifiedName *out, CdiError **error)
{
  const char *eq;
  size_t kind_len;

  if (out != NULL)
    out->kind = out->name = NULL;

  if (value == NULL || value[0] == '\0' || value[0] == '/')
    {
      cdi_set_error (error, "invalid CDI device name %s", value != NULL ? value : "(null)");
      return false;
    }

  eq = strchr (value, '=');
  if (eq == NULL || eq == value || eq[1] == '\0')
    {
      cdi_set_error (error, "invalid CDI device name %s", value);
      return false;
    }

  kind_len = (size_t)(eq - value);
  if (!is_valid_kind (value, kind_len) || !is_valid_device_name (eq + 1))
    {
      cdi_set_error (error, "invalid CDI device name %s", value);
      return false;
    }

  out->kind = cdi_strndup (value, kind_len);
  out->name = cdi_strdup (eq + 1);
  return out->kind != NULL && out->name != NULL;
}

bool
cdi_is_qualified_name (const char *value)
{
  CdiQualifiedName parsed = {0};
  bool ok = cdi_parse_qualified_name (value, &parsed, NULL);
  cdi_qualified_name_clear (&parsed);
  return ok;
}

void
cdi_qualified_name_clear (CdiQualifiedName *name)
{
  if (name != NULL)
    {
      free (name->kind);
      free (name->name);
      name->kind = NULL;
      name->name = NULL;
    }
}
```

Add `src/cdi-fqdn.c` to `cdi_sources` in `subprojects/container-device-interface-c/meson.build`.

- [ ] **Step 4: Run the test to verify it passes**

Run:

```sh
meson test -C _build-cdi-plan cdi-fqdn --verbose
```

Expected: `8/8` TAP assertions pass.

- [ ] **Step 5: Commit**

```sh
git add subprojects/container-device-interface-c
git commit -m "feat(cdi): parse qualified device names"
```

### Task 3: Add ContainerEdits Model And Merge

**Files:**
- Modify: `subprojects/container-device-interface-c/include/cdi/cdi.h`
- Modify: `subprojects/container-device-interface-c/src/cdi-private.h`
- Create: `subprojects/container-device-interface-c/src/cdi-edits.c`
- Modify: `subprojects/container-device-interface-c/meson.build`
- Create: `subprojects/container-device-interface-c/tests/test-edits.c`
- Modify: `subprojects/container-device-interface-c/tests/meson.build`

- [ ] **Step 1: Write failing merge/accessor tests**

Create `tests/test-edits.c`:

```c
#include <cdi/cdi.h>
#include <stdio.h>
#include <string.h>

static unsigned int n;

static void
ok (int condition, const char *name)
{
  printf ("%s %u - %s\n", condition ? "ok" : "not ok", ++n, name);
}

int
main (void)
{
  CdiResolvedEdits *edits = cdi_resolved_edits_new_for_tests ();
  size_t count = 0;
  const CdiEnv *env;
  const CdiDeviceNode *nodes;
  const CdiMount *mounts;

  printf ("1..7\n");
  ok (cdi_resolved_edits_add_env_for_tests (edits, "NVIDIA_VISIBLE_DEVICES=0"), "add env");
  ok (cdi_resolved_edits_add_device_node_for_tests (edits, "/dev/nvidia0", NULL), "add device node");
  ok (cdi_resolved_edits_add_mount_for_tests (edits, "/host/libcuda.so", "/usr/lib/libcuda.so", true), "add ro mount");

  env = cdi_resolved_edits_get_env (edits, &count);
  ok (count == 1 && strcmp (env[0].value, "NVIDIA_VISIBLE_DEVICES=0") == 0, "env accessor");
  nodes = cdi_resolved_edits_get_device_nodes (edits, &count);
  ok (count == 1 && strcmp (nodes[0].path, "/dev/nvidia0") == 0 &&
      nodes[0].host_path == NULL, "device node accessor");
  mounts = cdi_resolved_edits_get_mounts (edits, &count);
  ok (count == 1 && mounts[0].readonly && strcmp (mounts[0].container_path, "/usr/lib/libcuda.so") == 0, "mount accessor");
  ok (cdi_resolved_edits_get_unsupported (edits) == CDI_UNSUPPORTED_NONE, "unsupported mask empty");

  cdi_resolved_edits_free (edits);
  return 0;
}
```

- [ ] **Step 2: Run the test to verify it fails**

Run:

```sh
meson test -C _build-cdi-plan cdi-edits --verbose
```

Expected: compile fails because the edit structs and test constructors do not exist.

- [ ] **Step 3: Add typed edit structs and ownership**

Add to `include/cdi/cdi.h`:

```c
typedef enum
{
  CDI_UNSUPPORTED_NONE = 0,
  CDI_UNSUPPORTED_HOOKS = 1 << 0,
  CDI_UNSUPPORTED_NET_DEVICES = 1 << 1,
  CDI_UNSUPPORTED_ADDITIONAL_GIDS = 1 << 2,
  CDI_UNSUPPORTED_INTEL_RDT = 1 << 3,
} CdiUnsupportedMask;

typedef struct { char *value; } CdiEnv;
typedef struct { char *path; char *host_path; } CdiDeviceNode;
typedef struct { char *host_path; char *container_path; bool readonly; } CdiMount;

const CdiEnv *cdi_resolved_edits_get_env (const CdiResolvedEdits *edits, size_t *n_env);
const CdiDeviceNode *cdi_resolved_edits_get_device_nodes (const CdiResolvedEdits *edits, size_t *n_nodes);
const CdiMount *cdi_resolved_edits_get_mounts (const CdiResolvedEdits *edits, size_t *n_mounts);
CdiUnsupportedMask cdi_resolved_edits_get_unsupported (const CdiResolvedEdits *edits);
void cdi_resolved_edits_free (CdiResolvedEdits *edits);

#ifdef CDI_TESTING
CdiResolvedEdits *cdi_resolved_edits_new_for_tests (void);
bool cdi_resolved_edits_add_env_for_tests (CdiResolvedEdits *edits, const char *value);
bool cdi_resolved_edits_add_device_node_for_tests (CdiResolvedEdits *edits, const char *path, const char *host_path);
bool cdi_resolved_edits_add_mount_for_tests (CdiResolvedEdits *edits, const char *host_path, const char *container_path, bool readonly);
#endif
```

Add to `src/cdi-private.h`:

```c
struct CdiResolvedEdits
{
  CdiEnv *env;
  size_t n_env;
  CdiDeviceNode *device_nodes;
  size_t n_device_nodes;
  CdiMount *mounts;
  size_t n_mounts;
  CdiUnsupportedMask unsupported;
};
```

Create `src/cdi-edits.c` with append helpers that use `realloc()`, duplicate incoming strings, and free every owned string in `cdi_resolved_edits_free()`.

- [ ] **Step 4: Register the edit test**

Add `src/cdi-edits.c` to `cdi_sources`.

Append to `tests/meson.build`:

```meson
test_edits = executable(
  'test-edits',
  'test-edits.c',
  dependencies: cdi_dep,
  c_args: ['-DCDI_TESTING'],
)

test('cdi-edits', test_edits, protocol: 'tap')
```

- [ ] **Step 5: Run the test to verify it passes**

Run:

```sh
meson test -C _build-cdi-plan cdi-edits --verbose
```

Expected: `7/7` TAP assertions pass.

- [ ] **Step 6: Commit**

```sh
git add subprojects/container-device-interface-c
git commit -m "feat(cdi): add resolved edit model"
```

### Task 4: Parse And Validate JSON CDI Specs

**Files:**
- Modify: `subprojects/container-device-interface-c/meson.build`
- Create: `subprojects/container-device-interface-c/src/cdi-parse.c`
- Modify: `subprojects/container-device-interface-c/src/cdi-private.h`
- Create: `subprojects/container-device-interface-c/tests/test-parse.c`
- Create: `subprojects/container-device-interface-c/tests/fixtures/good.json`
- Create: `subprojects/container-device-interface-c/tests/fixtures/unknown-field.json`
- Create: `subprojects/container-device-interface-c/tests/fixtures/bad-env.json`
- Modify: `subprojects/container-device-interface-c/tests/meson.build`

- [ ] **Step 1: Write JSON fixtures**

Create `tests/fixtures/good.json`:

```json
{
  "cdiVersion": "1.1.0",
  "kind": "nvidia.com/gpu",
  "containerEdits": {
    "env": ["NVIDIA_VISIBLE_DEVICES=all"],
    "mounts": [
      {"hostPath": "/host/libcuda.so", "containerPath": "/usr/lib/libcuda.so", "options": ["ro"]}
    ]
  },
  "devices": [
    {
      "name": "0",
      "containerEdits": {
        "env": ["NVIDIA_VISIBLE_DEVICES=0"],
        "deviceNodes": [{"path": "/dev/nvidia0"}]
      }
    }
  ]
}
```

Create `tests/fixtures/unknown-field.json`:

```json
{
  "cdiVersion": "1.1.0",
  "kind": "nvidia.com/gpu",
  "unexpected": true,
  "devices": [
    {"name": "0", "containerEdits": {}}
  ]
}
```

Create `tests/fixtures/bad-env.json`:

```json
{
  "cdiVersion": "1.1.0",
  "kind": "nvidia.com/gpu",
  "devices": [
    {"name": "0", "containerEdits": {"env": ["NOVALUE"]}}
  ]
}
```

- [ ] **Step 2: Write failing parser tests**

Create `tests/test-parse.c`:

```c
#include <cdi/cdi.h>
#include <stdio.h>
#include <string.h>

static unsigned int n;

static void
ok (int condition, const char *name)
{
  printf ("%s %u - %s\n", condition ? "ok" : "not ok", ++n, name);
}

int
main (int argc, char **argv)
{
  CdiResolvedEdits *edits = NULL;
  CdiError *error = NULL;
  const CdiEnv *env;
  const CdiDeviceNode *nodes;
  size_t count = 0;
  char good[4096];
  char unknown[4096];
  char bad_env[4096];

  snprintf (good, sizeof good, "%s/fixtures/good.json", argv[1]);
  snprintf (unknown, sizeof unknown, "%s/fixtures/unknown-field.json", argv[1]);
  snprintf (bad_env, sizeof bad_env, "%s/fixtures/bad-env.json", argv[1]);

  printf ("1..6\n");
  ok (cdi_resolve_devices_from_file_for_tests (good, (const char *[]){"nvidia.com/gpu=0"}, 1, &edits, &error), "resolve JSON fixture");
  env = cdi_resolved_edits_get_env (edits, &count);
  ok (count == 2 && strcmp (env[0].value, "NVIDIA_VISIBLE_DEVICES=all") == 0 &&
      strcmp (env[1].value, "NVIDIA_VISIBLE_DEVICES=0") == 0, "spec and device env merged");
  nodes = cdi_resolved_edits_get_device_nodes (edits, &count);
  ok (count == 1 && strcmp (nodes[0].path, "/dev/nvidia0") == 0, "device node parsed");
  cdi_resolved_edits_free (edits);
  ok (!cdi_resolve_devices_from_file_for_tests (unknown, (const char *[]){"nvidia.com/gpu=0"}, 1, &edits, &error) &&
      strstr (cdi_error_message (error), "unknown field unexpected") != NULL, "unknown field rejected");
  cdi_error_free (error);
  error = NULL;
  ok (!cdi_resolve_devices_from_file_for_tests (bad_env, (const char *[]){"nvidia.com/gpu=0"}, 1, &edits, &error) &&
      strstr (cdi_error_message (error), "invalid environment variable") != NULL, "bad env rejected");
  cdi_error_free (error);
  error = NULL;
  ok (!cdi_resolve_devices_from_file_for_tests (good, (const char *[]){"nvidia.com/gpu=9"}, 1, &edits, &error) &&
      strstr (cdi_error_message (error), "unresolvable CDI device") != NULL, "missing device rejected");
  cdi_error_free (error);
  return 0;
}
```

- [ ] **Step 3: Run the parser test to verify it fails**

Run:

```sh
meson test -C _build-cdi-plan cdi-parse --verbose
```

Expected: compile fails because `cdi_resolve_devices_from_file_for_tests()` is undefined and `jansson` is not wired into the build.

- [ ] **Step 4: Add JSON dependency and typed conversion**

In `subprojects/container-device-interface-c/meson.build`, add:

```meson
jansson_dep = dependency('jansson', required: true)

cdi_deps = [jansson_dep]
```

Add `dependencies: cdi_deps` to the `library()` call and to every CDI test executable, then update `cdi_dep`:

```meson
cdi_dep = declare_dependency(
  include_directories: cdi_includes,
  link_with: libcdi,
  dependencies: cdi_deps,
)
```

Add a test-only declaration to `include/cdi/cdi.h` inside `#ifdef CDI_TESTING`:

```c
bool cdi_resolve_devices_from_file_for_tests (const char  *path,
                                              const char **fqdns,
                                              size_t       n_fqdns,
                                              CdiResolvedEdits **out,
                                              CdiError   **error);
```

Implement `src/cdi-parse.c` with these concrete behaviors:

```c
/* Required top-level fields: cdiVersion string, kind string, devices array. */
/* Unknown object keys are hard validation errors. */
/* Device containerEdits is required and must be an object. */
/* Env strings must contain '=' with a non-empty name. */
/* deviceNodes path must be non-empty when present. */
/* mounts hostPath and containerPath must be non-empty when present. */
/* options containing "ro" sets CdiMount.readonly = true. */
/* spec-level edits are appended once, then requested device edits in request order. */
```

Use `json_load_file()`, `json_object_get()`, `json_is_string()`, `json_is_array()`, and `json_array_foreach()` from Jansson. Keep helper names concrete:

```c
static bool parse_container_edits (json_t *object, CdiResolvedEdits *edits, CdiError **error);
static bool append_spec_edits_once (json_t *spec, CdiResolvedEdits *edits, CdiError **error);
static json_t *find_device (json_t *devices, const char *name);
```

- [ ] **Step 5: Register and run the parser test**

Append to `tests/meson.build`:

```meson
test_parse = executable(
  'test-parse',
  'test-parse.c',
  dependencies: cdi_dep,
  c_args: ['-DCDI_TESTING'],
)

test(
  'cdi-parse',
  test_parse,
  args: [meson.current_source_dir()],
  protocol: 'tap',
)
```

Run:

```sh
meson setup --reconfigure _build-cdi-plan
meson test -C _build-cdi-plan cdi-parse --verbose
```

Expected: `6/6` TAP assertions pass when `jansson` development files are installed.

- [ ] **Step 6: Commit**

```sh
git add subprojects/container-device-interface-c
git commit -m "feat(cdi): parse JSON specs"
```

### Task 5: Add YAML Parsing With JSON Parity

**Files:**
- Modify: `subprojects/container-device-interface-c/meson.build`
- Create: `subprojects/container-device-interface-c/src/cdi-yaml.c`
- Modify: `subprojects/container-device-interface-c/src/cdi-private.h`
- Create: `subprojects/container-device-interface-c/tests/fixtures/good.yaml`
- Modify: `subprojects/container-device-interface-c/tests/test-parse.c`

- [ ] **Step 1: Add a YAML fixture matching `good.json`**

Create `tests/fixtures/good.yaml`:

```yaml
cdiVersion: "1.1.0"
kind: nvidia.com/gpu
containerEdits:
  env:
    - NVIDIA_VISIBLE_DEVICES=all
  mounts:
    - hostPath: /host/libcuda.so
      containerPath: /usr/lib/libcuda.so
      options:
        - ro
devices:
  - name: "0"
    containerEdits:
      env:
        - NVIDIA_VISIBLE_DEVICES=0
      deviceNodes:
        - path: /dev/nvidia0
```

- [ ] **Step 2: Add failing YAML parity assertions**

Append these assertions to `test-parse.c` and change the TAP plan from `1..6` to `1..8`:

```c
char good_yaml[4096];
snprintf (good_yaml, sizeof good_yaml, "%s/fixtures/good.yaml", argv[1]);

ok (cdi_resolve_devices_from_file_for_tests (good_yaml, (const char *[]){"nvidia.com/gpu=0"}, 1, &edits, &error), "resolve YAML fixture");
nodes = cdi_resolved_edits_get_device_nodes (edits, &count);
ok (count == 1 && strcmp (nodes[0].path, "/dev/nvidia0") == 0, "YAML device node parsed");
cdi_resolved_edits_free (edits);
```

- [ ] **Step 3: Run the parser test to verify it fails**

Run:

```sh
meson test -C _build-cdi-plan cdi-parse --verbose
```

Expected: the YAML fixture fails because only JSON parsing exists.

- [ ] **Step 4: Add libyaml conversion**

In `meson.build`, add:

```meson
yaml_dep = dependency('yaml-0.1', required: true)
cdi_deps = [jansson_dep, yaml_dep]
```

Add `src/cdi-yaml.c` to `cdi_sources`.

Add to `src/cdi-private.h`:

```c
json_t *cdi_yaml_load_file (const char *path, CdiError **error);
```

Implement `src/cdi-yaml.c` as a YAML event parser that supports the CDI data types: mappings with string keys, sequences, strings, booleans, integers, and null. Convert scalars into `json_string`, `json_integer`, `json_boolean`, or `json_null` and return a `json_t *` tree owned by the caller. Treat duplicate mapping keys as an error because CDI specs should not rely on parser-specific duplicate-key behavior.

In `cdi-parse.c`, choose parser by extension:

```c
if (has_suffix (path, ".yaml") || has_suffix (path, ".yml"))
  root = cdi_yaml_load_file (path, error);
else
  root = json_load_file (path, 0, &json_error);
```

- [ ] **Step 5: Run the parser test to verify it passes**

Run:

```sh
meson setup --reconfigure _build-cdi-plan
meson test -C _build-cdi-plan cdi-parse --verbose
```

Expected: `8/8` TAP assertions pass when both `jansson` and `yaml-0.1` development files are installed.

- [ ] **Step 6: Commit**

```sh
git add subprojects/container-device-interface-c
git commit -m "feat(cdi): parse YAML specs"
```

### Task 6: Complete Semantic And Version Validation

**Files:**
- Modify: `subprojects/container-device-interface-c/src/cdi-parse.c`
- Modify: `subprojects/container-device-interface-c/src/cdi-edits.c`
- Create: `subprojects/container-device-interface-c/tests/fixtures/version-too-low.json`
- Create: `subprojects/container-device-interface-c/tests/fixtures/unsupported-fields.json`
- Modify: `subprojects/container-device-interface-c/tests/test-parse.c`

- [ ] **Step 1: Add validation fixtures**

Create `tests/fixtures/version-too-low.json`:

```json
{
  "cdiVersion": "1.0.0",
  "kind": "nvidia.com/gpu",
  "devices": [
    {
      "name": "0",
      "containerEdits": {
        "netDevices": [{"hostInterfaceName": "eth0", "name": "eth0"}]
      }
    }
  ]
}
```

Create `tests/fixtures/unsupported-fields.json`:

```json
{
  "cdiVersion": "1.1.0",
  "kind": "nvidia.com/gpu",
  "devices": [
    {
      "name": "0",
      "containerEdits": {
        "hooks": [{"hookName": "prestart", "path": "/bin/true"}],
        "additionalGids": [44],
        "intelRdt": {"closID": "sandbox"},
        "netDevices": [{"hostInterfaceName": "eth0", "name": "eth0"}]
      }
    }
  ]
}
```

- [ ] **Step 2: Add failing validation assertions**

Append assertions to `test-parse.c` and increase the TAP plan by 3:

```c
char version_low[4096];
char unsupported[4096];
CdiUnsupportedMask mask;

snprintf (version_low, sizeof version_low, "%s/fixtures/version-too-low.json", argv[1]);
snprintf (unsupported, sizeof unsupported, "%s/fixtures/unsupported-fields.json", argv[1]);

ok (!cdi_resolve_devices_from_file_for_tests (version_low, (const char *[]){"nvidia.com/gpu=0"}, 1, &edits, &error) &&
    strstr (cdi_error_message (error), "requires cdiVersion 1.1.0") != NULL,
    "version-gated field rejected");
cdi_error_free (error);
error = NULL;

ok (cdi_resolve_devices_from_file_for_tests (unsupported, (const char *[]){"nvidia.com/gpu=0"}, 1, &edits, &error),
    "unsupported fields resolve");
mask = cdi_resolved_edits_get_unsupported (edits);
ok ((mask & CDI_UNSUPPORTED_HOOKS) &&
    (mask & CDI_UNSUPPORTED_NET_DEVICES) &&
    (mask & CDI_UNSUPPORTED_ADDITIONAL_GIDS) &&
    (mask & CDI_UNSUPPORTED_INTEL_RDT),
    "unsupported mask records dropped classes");
cdi_resolved_edits_free (edits);
```

- [ ] **Step 3: Run the parser test to verify it fails**

Run:

```sh
meson test -C _build-cdi-plan cdi-parse --verbose
```

Expected: version-gated validation and unsupported masks are not implemented yet.

- [ ] **Step 4: Implement semantic and version validation**

Add validators in `cdi-parse.c`:

```c
static bool validate_cdi_version (const char *declared, json_t *spec, CdiError **error);
static bool validate_device_permissions (const char *permissions);
static bool validate_env_value (const char *value);
static bool validate_hook_name (const char *hook_name);
static bool validate_intel_rdt_clos_id (const char *clos_id);
static bool validate_net_devices (json_t *net_devices, CdiError **error);
```

Use these version rules:

```c
/* Supported known versions: 0.3.0, 0.4.0, 0.5.0, 0.6.0, 0.7.0, 0.8.0, 1.0.0, 1.1.0. */
/* hostPath on deviceNodes requires 0.5.0. */
/* mount type requires 0.4.0. */
/* annotations or class names containing '.' require 0.6.0. */
/* intelRdt or additionalGids require 0.7.0. */
/* netDevices, intelRdt.schemata, or intelRdt.enableMonitoring require 1.1.0. */
```

When parsing unsupported fields, set the corresponding `CdiUnsupportedMask` bit and keep resolving supported edits.

- [ ] **Step 5: Run the parser test to verify it passes**

Run:

```sh
meson test -C _build-cdi-plan cdi-parse --verbose
```

Expected: every TAP assertion in `cdi-parse` passes.

- [ ] **Step 6: Commit**

```sh
git add subprojects/container-device-interface-c
git commit -m "feat(cdi): validate spec semantics"
```

### Task 7: Implement Registry Discovery And Resolve-Many

**Files:**
- Modify: `subprojects/container-device-interface-c/include/cdi/cdi.h`
- Modify: `subprojects/container-device-interface-c/src/cdi-private.h`
- Create: `subprojects/container-device-interface-c/src/cdi-registry.c`
- Modify: `subprojects/container-device-interface-c/meson.build`
- Create: `subprojects/container-device-interface-c/tests/test-registry.c`
- Create: `subprojects/container-device-interface-c/tests/fixtures/registry/etc/nvidia.json`
- Create: `subprojects/container-device-interface-c/tests/fixtures/registry/run/nvidia.json`
- Create: `subprojects/container-device-interface-c/tests/fixtures/registry/conflict-a/a.json`
- Create: `subprojects/container-device-interface-c/tests/fixtures/registry/conflict-a/b.json`
- Modify: `subprojects/container-device-interface-c/tests/meson.build`

- [ ] **Step 1: Write registry fixtures**

`fixtures/registry/etc/nvidia.json` defines `nvidia.com/gpu=0` with `env: ["FROM_ETC=1"]`.

`fixtures/registry/run/nvidia.json` defines the same `nvidia.com/gpu=0` with `env: ["FROM_RUN=1"]`.

`fixtures/registry/conflict-a/a.json` and `fixtures/registry/conflict-a/b.json` both define `vendor.com/device=0` at the same priority.

- [ ] **Step 2: Write failing registry tests**

Create `tests/test-registry.c`:

```c
#include <cdi/cdi.h>
#include <stdio.h>
#include <string.h>

static unsigned int n;

static void
ok (int condition, const char *name)
{
  printf ("%s %u - %s\n", condition ? "ok" : "not ok", ++n, name);
}

int
main (int argc, char **argv)
{
  char etc_dir[4096];
  char run_dir[4096];
  char conflict_dir[4096];
  const char *priority_dirs[2];
  const char *conflict_dirs[1];
  CdiRegistry *registry;
  CdiResolvedEdits *edits = NULL;
  CdiErrorList *errors = NULL;
  CdiError *error = NULL;
  const CdiEnv *env;
  size_t count = 0;

  snprintf (etc_dir, sizeof etc_dir, "%s/fixtures/registry/etc", argv[1]);
  snprintf (run_dir, sizeof run_dir, "%s/fixtures/registry/run", argv[1]);
  snprintf (conflict_dir, sizeof conflict_dir, "%s/fixtures/registry/conflict-a", argv[1]);
  priority_dirs[0] = etc_dir;
  priority_dirs[1] = run_dir;
  conflict_dirs[0] = conflict_dir;

  printf ("1..5\n");
  registry = cdi_registry_load_dirs_for_tests (priority_dirs, 2, &errors);
  ok (registry != NULL, "registry loads fixture dirs");
  ok (cdi_registry_resolve_many (registry, (const char *[]){"nvidia.com/gpu=0"}, 1, &edits, &error), "resolve priority device");
  env = cdi_resolved_edits_get_env (edits, &count);
  ok (count == 1 && strcmp (env[0].value, "FROM_RUN=1") == 0, "later dir has higher priority");
  cdi_resolved_edits_free (edits);
  cdi_registry_free (registry);

  registry = cdi_registry_load_dirs_for_tests (conflict_dirs, 1, &errors);
  ok (!cdi_registry_resolve_many (registry, (const char *[]){"vendor.com/device=0"}, 1, &edits, &error), "same-priority conflict is unresolvable");
  ok (strstr (cdi_error_message (error), "conflicting CDI device") != NULL, "conflict error message");
  cdi_error_free (error);
  cdi_registry_free (registry);
  cdi_error_list_free (errors);
  return 0;
}
```

- [ ] **Step 3: Run registry tests to verify failure**

Run:

```sh
meson test -C _build-cdi-plan cdi-registry --verbose
```

Expected: compile fails because registry APIs are undefined.

- [ ] **Step 4: Add registry APIs**

Add to `include/cdi/cdi.h`:

```c
CdiRegistry *cdi_registry_load_default (CdiErrorList **errors);
#ifdef CDI_TESTING
CdiRegistry *cdi_registry_load_dirs_for_tests (const char * const *dirs,
                                               size_t              n_dirs,
                                               CdiErrorList      **errors);
#endif
bool cdi_registry_resolve_many (CdiRegistry       *registry,
                                const char * const *fqdns,
                                size_t             n_fqdns,
                                CdiResolvedEdits **out,
                                CdiError         **error);
void cdi_registry_free (CdiRegistry *registry);
void cdi_error_list_free (CdiErrorList *errors);
```

Implement `src/cdi-registry.c`:

```c
/* cdi_registry_load_default() calls cdi_registry_load_dirs_internal() with /etc/cdi then /var/run/cdi. */
/* Missing directories are skipped. */
/* Candidate files have extensions .json, .yaml, or .yml and are sorted lexicographically within a directory. */
/* Directory index is priority; higher index wins. */
/* Duplicate FQDN at the same priority records a conflict and removes that FQDN from the resolvable map. */
/* cdi_registry_resolve_many() appends spec-level edits once per spec file and device edits in request order. */
```

Add `src/cdi-registry.c` to `cdi_sources`.

- [ ] **Step 5: Register and run registry tests**

Append to `tests/meson.build`:

```meson
test_registry = executable(
  'test-registry',
  'test-registry.c',
  dependencies: cdi_dep,
  c_args: ['-DCDI_TESTING'],
)

test(
  'cdi-registry',
  test_registry,
  args: [meson.current_source_dir()],
  protocol: 'tap',
)
```

Run:

```sh
meson test -C _build-cdi-plan cdi-registry --verbose
```

Expected: `5/5` TAP assertions pass.

- [ ] **Step 6: Commit**

```sh
git add subprojects/container-device-interface-c
git commit -m "feat(cdi): resolve registry devices"
```

### Task 8: Add bwrap Meson Feature Gate

**Files:**
- Modify: `meson_options.txt`
- Modify: `meson.build`
- Modify: `bubblewrap.c`
- Modify: `tests/meson.build`

- [ ] **Step 1: Write failing configure expectations**

Run:

```sh
meson setup _build-cdi-disabled -Dcdi=disabled
meson compile -C _build-cdi-disabled
_build-cdi-disabled/bwrap --help | grep -- --cdi-device
```

Expected: the first two commands pass after the option exists; the `grep` command fails because disabled builds omit the flag.

- [ ] **Step 2: Add the Meson option**

Append to `meson_options.txt`:

```meson
option(
  'cdi',
  type : 'feature',
  description : 'enable CDI device shortcut support',
  value : 'auto',
)
```

- [ ] **Step 3: Add dependency detection without breaking auto builds**

In root `meson.build`, add the CDI dependency detection before the existing
`configure_file(output : 'config.h', ...)` call so `HAVE_CDI` is written into
`config.h`:

```meson
cdi_opt = get_option('cdi')
cdi_dep = dependency('container-device-interface-c', required : false)

if not cdi_dep.found() and not cdi_opt.disabled()
  jansson_for_cdi = dependency('jansson', required : false)
  yaml_for_cdi = dependency('yaml-0.1', required : false)
  if jansson_for_cdi.found() and yaml_for_cdi.found()
    cdi_dep = dependency(
      'container-device-interface-c',
      fallback : ['container-device-interface-c', 'cdi_dep'],
      required : cdi_opt,
    )
  elif cdi_opt.enabled()
    error('CDI support requires container-device-interface-c, or jansson and yaml-0.1 for the vendored fallback')
  endif
endif

have_cdi = cdi_dep.found()
if have_cdi
  cdata.set('HAVE_CDI', 1)
endif
```

Before the `bwrap = executable(...)` call, add `cdi_dep` to the dependencies
array only when found:

```meson
bwrap_deps = [selinux_dep, libcap_dep]
if have_cdi
  bwrap_deps += cdi_dep
endif
```

Use `dependencies : bwrap_deps` in the `bwrap` executable.

- [ ] **Step 4: Gate the help entry**

In `bubblewrap.c`, add a help line inside `#ifdef HAVE_CDI`:

```c
#ifdef HAVE_CDI
           "    --cdi-device FQDN           Add a CDI device from /etc/cdi or /var/run/cdi\n"
#endif
```

- [ ] **Step 5: Verify disabled build behavior**

Run:

```sh
meson setup --wipe _build-cdi-disabled -Dcdi=disabled
meson compile -C _build-cdi-disabled
! _build-cdi-disabled/bwrap --help | grep -- --cdi-device
```

Expected: compile succeeds and `--cdi-device` is absent.

- [ ] **Step 6: Verify enabled build behavior**

Run:

```sh
meson setup --wipe _build-cdi-enabled -Dcdi=enabled
meson compile -C _build-cdi-enabled
_build-cdi-enabled/bwrap --help | grep -- --cdi-device
```

Expected: if `jansson` and `yaml-0.1` development files are installed, compile succeeds and help includes `--cdi-device`. If they are missing, configure fails with the explicit CDI dependency error.

- [ ] **Step 7: Commit**

```sh
git add meson_options.txt meson.build bubblewrap.c tests/meson.build
git commit -m "build: add optional CDI support"
```

### Task 9: Parse `--cdi-device` And Append Setup Ops

**Files:**
- Modify: `bubblewrap.c`
- Modify: `bwrap.xml`

- [ ] **Step 1: Write expected manual smoke command**

After Task 10 adds fixtures, this command must print `0`:

```sh
_build-cdi-enabled/bwrap --bind / / --tmpfs /tmp --cdi-device nvidia.com/gpu=0 -- sh -c 'printf "%s\n" "$NVIDIA_VISIBLE_DEVICES"'
```

Expected before implementation: `bwrap: Unknown option --cdi-device`.

- [ ] **Step 2: Add CDI request storage**

Under `#ifdef HAVE_CDI`, include the library:

```c
#ifdef HAVE_CDI
#include <cdi/cdi.h>
#endif
```

Add a linked list:

```c
#ifdef HAVE_CDI
typedef struct _CdiDeviceRequest CdiDeviceRequest;
struct _CdiDeviceRequest
{
  const char *fqdn;
  CdiDeviceRequest *next;
};
DEFINE_LINKED_LIST (CdiDeviceRequest, cdi_device_request)
#endif
```

- [ ] **Step 3: Parse `--cdi-device`**

In `parse_args_recurse()`:

```c
#ifdef HAVE_CDI
      else if (strcmp (arg, "--cdi-device") == 0)
        {
          CdiDeviceRequest *request;

          if (argc < 2)
            die ("--cdi-device takes one argument");

          if (!cdi_is_qualified_name (argv[1]))
            die ("Invalid CDI device name: %s", argv[1]);

          request = _cdi_device_request_append_new ();
          request->fqdn = argv[1];

          argv += 1;
          argc -= 1;
        }
#endif
```

When CDI is not compiled in, leave `--cdi-device` unknown so disabled builds fail consistently with other unavailable options.

- [ ] **Step 4: Add CDI edit translation helpers**

Add helpers in `bubblewrap.c`:

```c
#ifdef HAVE_CDI
static void
append_cdi_setenv (const CdiEnv *env)
{
  const char *eq = strchr (env->value, '=');
  cleanup_free char *name = NULL;

  if (eq == NULL || eq == env->value)
    die ("Invalid CDI environment variable: %s", env->value);

  name = cdi_strndup_for_bwrap (env->value, (size_t)(eq - env->value));
  xsetenv (name, eq + 1, 1);
}

static void
append_cdi_bind_ops (const CdiResolvedEdits *edits)
{
  size_t i, n;
  const CdiDeviceNode *nodes = cdi_resolved_edits_get_device_nodes (edits, &n);
  for (i = 0; i < n; i++)
    {
      SetupOp *op = setup_op_new (SETUP_DEV_BIND_MOUNT);
      op->source = nodes[i].host_path != NULL ? nodes[i].host_path : nodes[i].path;
      op->dest = nodes[i].path;
    }

  const CdiMount *mounts = cdi_resolved_edits_get_mounts (edits, &n);
  for (i = 0; i < n; i++)
    {
      SetupOp *op = setup_op_new (mounts[i].readonly ? SETUP_RO_BIND_MOUNT : SETUP_BIND_MOUNT);
      op->source = mounts[i].host_path;
      op->dest = mounts[i].container_path;
    }
}
#endif
```

If the CDI library does not expose a string duplication helper, add a local static helper in `bubblewrap.c`:

```c
#ifdef HAVE_CDI
static char *
cdi_strndup_for_bwrap (const char *value, size_t len)
{
  char *copy = xmalloc (len + 1);
  memcpy (copy, value, len);
  copy[len] = '\0';
  return copy;
}
#endif
```

- [ ] **Step 5: Resolve requests after parsing**

After `parse_args (&argc, (const char ***) &argv);` in `main()`, add:

```c
#ifdef HAVE_CDI
  if (cdi_device_requests != NULL)
    {
      CdiRegistry *registry;
      CdiResolvedEdits *edits = NULL;
      CdiErrorList *errors = NULL;
      CdiError *error = NULL;
      const char **fqdns;
      size_t n_fqdns = 0;
      size_t i = 0;
      CdiDeviceRequest *request;

      for (request = cdi_device_requests; request != NULL; request = request->next)
        n_fqdns++;

      fqdns = xcalloc (n_fqdns, sizeof *fqdns);
      for (request = cdi_device_requests; request != NULL; request = request->next)
        fqdns[i++] = request->fqdn;

      registry = cdi_registry_load_default (&errors);
      warn_cdi_discovery_errors (errors);
      if (registry == NULL)
        die ("Can't load CDI registry");

      if (!cdi_registry_resolve_many (registry, fqdns, n_fqdns, &edits, &error))
        die ("Can't resolve CDI device: %s", cdi_error_message (error));

      warn_cdi_unsupported (cdi_resolved_edits_get_unsupported (edits));
      append_cdi_env (edits);
      append_cdi_bind_ops (edits);

      cdi_error_free (error);
      cdi_error_list_free (errors);
      cdi_resolved_edits_free (edits);
      cdi_registry_free (registry);
      free (fqdns);
    }
#endif
```

Implement `warn_cdi_discovery_errors()`, `warn_cdi_unsupported()`, and `append_cdi_env()` immediately above `main()`. Each unsupported class should warn once with messages matching:

```c
warn ("CDI hooks are not executed by bwrap; ignoring hook edits");
warn ("CDI netDevices are not supported by bwrap; ignoring network device edits");
warn ("CDI additionalGids are not supported by bwrap; ignoring additional group edits");
warn ("CDI intelRdt is not supported by bwrap; ignoring Intel RDT edits");
```

- [ ] **Step 6: Document the option**

Add to `bwrap.xml` near other filesystem/device options:

```xml
<varlistentry>
  <term><option>--cdi-device <arg choice="plain">FQDN</arg></option></term>
  <listitem>
    <para>
      Add a CDI device by fully-qualified device name, resolving specs from
      <filename>/etc/cdi</filename> and <filename>/var/run/cdi</filename>.
      Supported CDI edits are translated into environment variables, device
      bind mounts, and regular bind mounts. CDI hooks, network devices,
      additional groups, and Intel RDT edits are ignored with warnings.
    </para>
  </listitem>
</varlistentry>
```

- [ ] **Step 7: Build**

Run:

```sh
meson compile -C _build-cdi-enabled
```

Expected: compile succeeds when CDI dependencies are installed.

- [ ] **Step 8: Commit**

```sh
git add bubblewrap.c bwrap.xml
git commit -m "feat: add CDI device option"
```

### Task 10: Add bwrap CDI Integration Tests

**Files:**
- Create: `tests/test-cdi.sh`
- Create: `tests/fixtures/cdi/etc/nvidia.json`
- Create: `tests/fixtures/cdi/run/nvidia.json`
- Create: `tests/fixtures/cdi/unsupported/nvidia.json`
- Modify: `tests/meson.build`

- [ ] **Step 1: Add integration fixtures**

Create `tests/fixtures/cdi/etc/nvidia.json`:

```json
{
  "cdiVersion": "1.1.0",
  "kind": "nvidia.com/gpu",
  "containerEdits": {
    "env": ["CDI_SPEC_LEVEL=etc"]
  },
  "devices": [
    {
      "name": "0",
      "containerEdits": {
        "env": ["NVIDIA_VISIBLE_DEVICES=0"],
        "mounts": [
          {"hostPath": "/tmp/cdi-host-ro", "containerPath": "/tmp/cdi-container-ro", "options": ["ro"]},
          {"hostPath": "/tmp/cdi-host-rw", "containerPath": "/tmp/cdi-container-rw"}
        ]
      }
    }
  ]
}
```

Create `tests/fixtures/cdi/run/nvidia.json`:

```json
{
  "cdiVersion": "1.1.0",
  "kind": "nvidia.com/gpu",
  "containerEdits": {
    "env": ["CDI_SPEC_LEVEL=run"]
  },
  "devices": [
    {
      "name": "0",
      "containerEdits": {
        "env": ["NVIDIA_VISIBLE_DEVICES=0"]
      }
    }
  ]
}
```

Create `tests/fixtures/cdi/unsupported/nvidia.json`:

```json
{
  "cdiVersion": "1.1.0",
  "kind": "nvidia.com/gpu",
  "devices": [
    {
      "name": "unsupported",
      "containerEdits": {
        "env": ["SUPPORTED_EDIT=1"],
        "hooks": [{"hookName": "prestart", "path": "/bin/true"}],
        "additionalGids": [44],
        "intelRdt": {"closID": "sandbox"},
        "netDevices": [{"hostInterfaceName": "eth0", "name": "eth0"}]
      }
    }
  ]
}
```

- [ ] **Step 2: Write the integration test**

Create `tests/test-cdi.sh`:

```bash
#!/usr/bin/env bash

set -euo pipefail

srcd=$(cd "$(dirname "$0")" && pwd)
. "${srcd}/libtest.sh"

bn=$(basename "$0")
test_count=0
ok () {
    test_count=$((test_count + 1))
    echo ok "$test_count" "$@"
}
done_testing () {
    echo "1..$test_count"
}

if ! "${BWRAP}" --help | grep -q -- '--cdi-device'; then
    echo "1..0 # SKIP CDI support not compiled in"
    exit 0
fi

mkdir -p /tmp/cdi-host-ro /tmp/cdi-host-rw
echo ro > /tmp/cdi-host-ro/value
echo rw > /tmp/cdi-host-rw/value

outer="${BWRAP} --bind / / --bind ${srcd}/fixtures/cdi/etc /etc/cdi --bind ${srcd}/fixtures/cdi/run /var/run/cdi"

${outer} -- "${BWRAP}" --bind / / --tmpfs /tmp --cdi-device nvidia.com/gpu=0 -- \
    sh -c 'test "$CDI_SPEC_LEVEL" = run && test "$NVIDIA_VISIBLE_DEVICES" = 0'
ok "resolves CDI device from standard paths with /var/run priority"

${outer} -- "${BWRAP}" --bind / / --tmpfs /tmp --cdi-device nvidia.com/gpu=9 -- true 2>err.txt && {
    echo "expected missing CDI device to fail" >&2
    exit 1
}
assert_file_has_content err.txt "unresolvable CDI device"
ok "missing CDI device fails before command"

outer_unsupported="${BWRAP} --bind / / --bind ${srcd}/fixtures/cdi/unsupported /etc/cdi --tmpfs /var/run/cdi"
${outer_unsupported} -- "${BWRAP}" --bind / / --tmpfs /tmp --cdi-device nvidia.com/gpu=unsupported -- \
    sh -c 'test "$SUPPORTED_EDIT" = 1' 2>unsupported-err.txt
assert_file_has_content unsupported-err.txt "CDI hooks are not executed by bwrap"
assert_file_has_content unsupported-err.txt "CDI netDevices are not supported by bwrap"
assert_file_has_content unsupported-err.txt "CDI additionalGids are not supported by bwrap"
assert_file_has_content unsupported-err.txt "CDI intelRdt is not supported by bwrap"
ok "unsupported CDI edits warn and supported edits apply"

done_testing
```

Make it executable:

```sh
chmod +x tests/test-cdi.sh
```

- [ ] **Step 3: Register the integration test only when CDI is compiled in**

In `tests/meson.build`, append conditionally:

```meson
if have_cdi
  test_scripts += ['test-cdi.sh']
endif
```

Place this before the loop that registers `test_scripts`.

- [ ] **Step 4: Run the integration test**

Run:

```sh
meson setup --reconfigure _build-cdi-enabled
meson test -C _build-cdi-enabled test-cdi.sh --verbose
```

Expected: the test passes when nested `bwrap` works in the test environment, or emits a TAP skip only when CDI support is not compiled in.

- [ ] **Step 5: Run the full relevant suite**

Run:

```sh
meson test -C _build-cdi-enabled --verbose
meson setup --wipe _build-cdi-disabled -Dcdi=disabled
meson compile -C _build-cdi-disabled
! _build-cdi-disabled/bwrap --help | grep -- --cdi-device
```

Expected: enabled tests pass, disabled build compiles, disabled help omits `--cdi-device`.

- [ ] **Step 6: Commit**

```sh
git add tests/test-cdi.sh tests/fixtures/cdi tests/meson.build
git commit -m "test: cover CDI device shortcut"
```

## Self-Review Checklist

- Spec coverage: Tasks 1-7 build the standalone C CDI library with JSON/YAML parsing, validation, registry discovery, priority, conflict handling, and edit merging. Tasks 8-10 implement `bwrap --cdi-device`, build gating, documentation, and integration tests.
- Placeholder scan: This plan contains no deferred implementation markers.
- Type consistency: Public names use `CdiRegistry`, `CdiResolvedEdits`, `CdiError`, `CdiErrorList`, `CdiEnv`, `CdiDeviceNode`, `CdiMount`, `CdiUnsupportedMask`, and `CdiQualifiedName` consistently across tasks.
- Testability: Every feature task starts with a failing test or concrete failing command and ends with a verification command and commit.
