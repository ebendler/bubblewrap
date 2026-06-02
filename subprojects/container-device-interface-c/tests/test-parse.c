#include <cdi/cdi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

static void
ok (int condition,
    int number,
    const char *description)
{
  if (!condition)
    failures++;

  printf ("%s %d - %s\n", condition ? "ok" : "not ok", number, description);
}

static char *
fixture_path (const char *fixture_dir,
              const char *name)
{
  size_t dir_len = strlen (fixture_dir);
  size_t name_len = strlen (name);
  int needs_slash = dir_len > 0 && fixture_dir[dir_len - 1] != '/';
  char *path = malloc (dir_len + (size_t) needs_slash + name_len + 1);

  if (path == NULL)
    return NULL;

  memcpy (path, fixture_dir, dir_len);
  if (needs_slash)
    path[dir_len++] = '/';
  memcpy (path + dir_len, name, name_len + 1);
  return path;
}

static int
message_has (const CdiError *error,
             const char *needle)
{
  return strstr (cdi_error_message (error), needle) != NULL;
}

int
main (int argc,
      char **argv)
{
  CdiResolvedEdits *edits = NULL;
  CdiError *error = NULL;
  const CdiEnv *env;
  const CdiDeviceNode *nodes;
  const CdiMount *mounts;
  const char *good_fqdns[] = { "nvidia.com/gpu=0" };
  const char *missing_fqdns[] = { "nvidia.com/gpu=1" };
  char *good_path;
  char *unknown_path;
  char *bad_env_path;
  char *duplicate_path;
  size_t count = 123;
  size_t node_count = 123;
  size_t mount_count = 123;

  printf ("1..19\n");

  if (argc != 2)
    {
      ok (0, 1, "fixture directory argument supplied");
      return 1;
    }

  good_path = fixture_path (argv[1], "good.json");
  unknown_path = fixture_path (argv[1], "unknown-field.json");
  bad_env_path = fixture_path (argv[1], "bad-env.json");
  duplicate_path = fixture_path (argv[1], "duplicate-device.json");
  if (good_path == NULL ||
      unknown_path == NULL ||
      bad_env_path == NULL ||
      duplicate_path == NULL)
    {
      ok (0, 1, "fixture paths allocate");
      free (good_path);
      free (unknown_path);
      free (bad_env_path);
      free (duplicate_path);
      return 1;
    }
  ok (1, 1, "fixture paths allocate");

  ok (cdi_resolve_devices_from_file_for_tests (good_path,
                                               good_fqdns,
                                               1,
                                               &edits,
                                               &error),
      2,
      "good fixture resolves requested device");
  ok (edits != NULL && error == NULL, 3, "successful resolve returns edits without error");

  env = cdi_resolved_edits_get_env (edits, &count);
  ok (env != NULL &&
      count == 2 &&
      strcmp (env[0].value, "SPEC_ENV=1") == 0 &&
      strcmp (env[1].value, "DEVICE_ENV=0") == 0,
      4,
      "spec and device env merge in order");

  nodes = cdi_resolved_edits_get_device_nodes (edits, &count);
  ok (nodes != NULL &&
      count == 1 &&
      strcmp (nodes[0].path, "/dev/nvidia0") == 0 &&
      nodes[0].host_path != NULL &&
      strcmp (nodes[0].host_path, "/dev/nvidia0") == 0,
      5,
      "device node parsed");

  mounts = cdi_resolved_edits_get_mounts (edits, &count);
  ok (mounts != NULL &&
      count == 1 &&
      strcmp (mounts[0].host_path, "/host/libcuda.so") == 0 &&
      strcmp (mounts[0].container_path, "/usr/lib/libcuda.so") == 0 &&
      mounts[0].readonly,
      6,
      "spec mount parsed as readonly");
  cdi_resolved_edits_free (edits);
  edits = NULL;

  ok (cdi_resolve_devices_from_file_for_tests (good_path,
                                               NULL,
                                               0,
                                               &edits,
                                               &error),
      7,
      "zero-device resolve succeeds");
  ok (edits != NULL && error == NULL, 8, "zero-device resolve returns edits without error");
  env = cdi_resolved_edits_get_env (edits, &count);
  ok (env == NULL && count == 0, 9, "zero-device resolve returns no env");
  nodes = cdi_resolved_edits_get_device_nodes (edits, &node_count);
  mounts = cdi_resolved_edits_get_mounts (edits, &mount_count);
  ok (nodes == NULL && node_count == 0 && mounts == NULL && mount_count == 0,
      10,
      "zero-device resolve returns no nodes or mounts");
  cdi_resolved_edits_free (edits);
  edits = NULL;

  ok (!cdi_resolve_devices_from_file_for_tests (unknown_path,
                                                good_fqdns,
                                                1,
                                                &edits,
                                                &error),
      11,
      "unknown top-level field is rejected");
  ok (edits == NULL && message_has (error, "unknown field"),
      12,
      "unknown field has useful error");
  cdi_error_free (error);
  error = NULL;

  ok (!cdi_resolve_devices_from_file_for_tests (bad_env_path,
                                                good_fqdns,
                                                1,
                                                &edits,
                                                &error),
      13,
      "bad env value is rejected");
  ok (edits == NULL && message_has (error, "environment"), 14, "bad env has useful error");

  ok (cdi_resolve_devices_from_file_for_tests (good_path,
                                               good_fqdns,
                                               1,
                                               &edits,
                                               &error),
      15,
      "resolve succeeds after failed resolve with same outputs");
  ok (edits != NULL && error == NULL, 16, "successful resolve clears stale error");
  cdi_resolved_edits_free (edits);
  edits = NULL;

  ok (!cdi_resolve_devices_from_file_for_tests (good_path,
                                                missing_fqdns,
                                                1,
                                                &edits,
                                                &error),
      17,
      "missing requested device is rejected");
  ok (edits == NULL && message_has (error, "unresolvable CDI device"),
      18,
      "missing requested device has useful error");
  cdi_error_free (error);
  error = NULL;

  ok (!cdi_resolve_devices_from_file_for_tests (duplicate_path,
                                                good_fqdns,
                                                1,
                                                &edits,
                                                &error) &&
      edits == NULL &&
      message_has (error, "duplicate CDI device"),
      19,
      "duplicate device names are rejected");
  cdi_error_free (error);

  free (good_path);
  free (unknown_path);
  free (bad_env_path);
  free (duplicate_path);

  return failures == 0 ? 0 : 1;
}
