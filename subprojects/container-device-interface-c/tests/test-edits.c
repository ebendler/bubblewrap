#include <cdi/cdi.h>
#include <stdio.h>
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

int
main (void)
{
  CdiResolvedEdits *edits;
  const CdiEnv *env;
  const CdiDeviceNode *nodes;
  const CdiMount *mounts;
  CdiUnsupportedMask unsupported;
  char env_value[] = "NVIDIA_VISIBLE_DEVICES=0";
  size_t count = 123;

  printf ("1..12\n");

  env = cdi_resolved_edits_get_env (NULL, &count);
  ok (env == NULL && count == 0, 1, "NULL env accessor is empty");
  count = 123;
  nodes = cdi_resolved_edits_get_device_nodes (NULL, &count);
  ok (nodes == NULL && count == 0, 2, "NULL device node accessor is empty");
  count = 123;
  mounts = cdi_resolved_edits_get_mounts (NULL, &count);
  ok (mounts == NULL && count == 0, 3, "NULL mount accessor is empty");
  ok (cdi_resolved_edits_get_unsupported (NULL) == CDI_UNSUPPORTED_NONE,
      4,
      "NULL unsupported accessor is empty");

  edits = cdi_resolved_edits_new_for_tests ();
  ok (edits != NULL, 5, "resolved edits allocate");
  if (edits == NULL)
    return 1;

  ok (cdi_resolved_edits_add_env_for_tests (edits, env_value),
      6,
      "add environment value");
  env_value[0] = 'X';
  ok (cdi_resolved_edits_add_device_node_for_tests (edits, "/dev/nvidia0", NULL),
      7,
      "add device node");
  ok (cdi_resolved_edits_add_mount_for_tests (edits,
                                              "/host/libcuda.so",
                                              "/usr/lib/libcuda.so",
                                              true),
      8,
      "add read-only mount");

  env = cdi_resolved_edits_get_env (edits, &count);
  ok (env != NULL &&
      count == 1 &&
      strcmp (env[0].value, "NVIDIA_VISIBLE_DEVICES=0") == 0,
      9,
      "environment accessor returns copied value");

  nodes = cdi_resolved_edits_get_device_nodes (edits, &count);
  ok (nodes != NULL &&
      count == 1 &&
      strcmp (nodes[0].path, "/dev/nvidia0") == 0 &&
      nodes[0].host_path == NULL,
      10,
      "device node accessor returns path and optional host path");

  mounts = cdi_resolved_edits_get_mounts (edits, &count);
  ok (mounts != NULL &&
      count == 1 &&
      strcmp (mounts[0].host_path, "/host/libcuda.so") == 0 &&
      strcmp (mounts[0].container_path, "/usr/lib/libcuda.so") == 0 &&
      mounts[0].readonly,
      11,
      "mount accessor returns host path, container path, and readonly flag");

  cdi_resolved_edits_add_unsupported_for_tests (
    edits, CDI_UNSUPPORTED_HOOKS | CDI_UNSUPPORTED_INTEL_RDT);
  unsupported = cdi_resolved_edits_get_unsupported (edits);
  ok ((unsupported & CDI_UNSUPPORTED_HOOKS) != 0 &&
      (unsupported & CDI_UNSUPPORTED_INTEL_RDT) != 0 &&
      (unsupported & CDI_UNSUPPORTED_NET_DEVICES) == 0 &&
      (unsupported & CDI_UNSUPPORTED_ADDITIONAL_GIDS) == 0,
      12,
      "unsupported accessor returns accumulated mask");

  cdi_resolved_edits_free (edits);
  cdi_resolved_edits_free (NULL);

  return failures == 0 ? 0 : 1;
}
