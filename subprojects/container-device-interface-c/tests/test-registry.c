#include <cdi/cdi.h>

#include <stdio.h>
#include <string.h>

static unsigned int n = 0;
static int failures = 0;

static void
ok (int condition,
    const char *name)
{
  if (!condition)
    failures++;

  printf ("%s %u - %s\n", condition ? "ok" : "not ok", ++n, name);
}

int
main (int argc,
      char **argv)
{
  char etc_dir[4096];
  char run_dir[4096];
  char order_dir[4096];
  char missing_dir[4096];
  char formats_dir[4096];
  char conflict_dir[4096];
  const char *priority_dirs[2];
  const char *order_dirs[1];
  const char *skip_dirs[2];
  const char *formats_dirs[1];
  const char *conflict_dirs[1];
  CdiRegistry *registry;
  CdiResolvedEdits *edits = NULL;
  CdiErrorList *errors = NULL;
  CdiError *error = NULL;
  const CdiEnv *env;
  size_t count = 0;

  printf ("1..11\n");

  if (argc != 2)
    {
      ok (0, "fixture directory argument supplied");
      return 1;
    }

  snprintf (etc_dir, sizeof etc_dir, "%s/fixtures/registry/etc", argv[1]);
  snprintf (run_dir, sizeof run_dir, "%s/fixtures/registry/run", argv[1]);
  snprintf (order_dir, sizeof order_dir, "%s/fixtures/registry/order", argv[1]);
  snprintf (missing_dir, sizeof missing_dir, "%s/fixtures/registry/missing", argv[1]);
  snprintf (formats_dir, sizeof formats_dir, "%s/fixtures/registry/formats", argv[1]);
  snprintf (conflict_dir, sizeof conflict_dir, "%s/fixtures/registry/conflict-a", argv[1]);

  priority_dirs[0] = etc_dir;
  priority_dirs[1] = run_dir;
  order_dirs[0] = order_dir;
  skip_dirs[0] = missing_dir;
  skip_dirs[1] = etc_dir;
  formats_dirs[0] = formats_dir;
  conflict_dirs[0] = conflict_dir;

  registry = cdi_registry_load_dirs_for_tests (priority_dirs, 2, &errors);
  ok (registry != NULL, "registry loads fixture dirs");
  ok (cdi_registry_resolve_many (registry,
                                 (const char *[]) { "nvidia.com/gpu=0" },
                                 1,
                                 &edits,
                                 &error),
      "resolve priority device");
  env = cdi_resolved_edits_get_env (edits, &count);
  ok (count == 1 && strcmp (env[0].value, "FROM_RUN=1") == 0,
      "later dir has higher priority");
  cdi_resolved_edits_free (edits);
  edits = NULL;
  cdi_registry_free (registry);

  registry = cdi_registry_load_dirs_for_tests (order_dirs, 1, &errors);
  ok (registry != NULL, "registry loads order fixture dir");
  ok (cdi_registry_resolve_many (registry,
                                 (const char *[]) {
                                   "vendor.com/aa=0",
                                   "vendor.com/bb=0",
                                   "vendor.com/aa=1",
                                 },
                                 3,
                                 &edits,
                                 &error),
      "resolve devices across specs");
  env = cdi_resolved_edits_get_env (edits, &count);
  ok (count == 5 &&
      strcmp (env[0].value, "SPEC_A=1") == 0 &&
      strcmp (env[1].value, "A0=1") == 0 &&
      strcmp (env[2].value, "SPEC_B=1") == 0 &&
      strcmp (env[3].value, "B0=1") == 0 &&
      strcmp (env[4].value, "A1=1") == 0,
      "spec edits apply once and device edits keep request order");
  cdi_resolved_edits_free (edits);
  edits = NULL;
  cdi_registry_free (registry);

  registry = cdi_registry_load_dirs_for_tests (skip_dirs, 2, &errors);
  ok (registry != NULL && cdi_error_list_count (errors) == 0,
      "missing registry directories are skipped");
  cdi_registry_free (registry);

  registry = cdi_registry_load_dirs_for_tests (formats_dirs, 1, &errors);
  ok (registry != NULL, "registry loads JSON YAML and YML specs");
  ok (cdi_registry_resolve_many (registry,
                                 (const char *[]) {
                                   "vendor.com/yaml=0",
                                   "vendor.com/yml=0",
                                 },
                                 2,
                                 &edits,
                                 &error),
      "registry resolves YAML and YML specs");
  cdi_resolved_edits_free (edits);
  edits = NULL;
  cdi_registry_free (registry);

  registry = cdi_registry_load_dirs_for_tests (conflict_dirs, 1, &errors);
  ok (!cdi_registry_resolve_many (registry,
                                  (const char *[]) { "vendor.com/device=0" },
                                  1,
                                  &edits,
                                  &error),
      "same-priority conflict is unresolvable");
  ok (edits == NULL && strstr (cdi_error_message (error), "conflicting CDI device") != NULL,
      "conflict error message");
  cdi_error_free (error);
  cdi_registry_free (registry);
  cdi_error_list_free (errors);

  return failures == 0 ? 0 : 1;
}
