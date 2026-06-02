#include "cdi-private.h"

#include <stdint.h>

static bool
can_grow (size_t count,
          size_t element_size)
{
  return count < SIZE_MAX / element_size;
}

CdiResolvedEdits *
cdi_resolved_edits_new (void)
{
  return calloc (1, sizeof (CdiResolvedEdits));
}

bool
cdi_resolved_edits_add_env (CdiResolvedEdits *edits,
                            const char       *value)
{
  CdiEnv *env;
  char *value_copy;

  if (edits == NULL || value == NULL || !can_grow (edits->n_env, sizeof (*env)))
    return false;

  value_copy = cdi_strdup (value);
  if (value_copy == NULL)
    return false;

  env = realloc (edits->env, (edits->n_env + 1) * sizeof (*env));
  if (env == NULL)
    {
      free (value_copy);
      return false;
    }

  edits->env = env;
  edits->env[edits->n_env].value = value_copy;
  edits->n_env++;
  return true;
}

bool
cdi_resolved_edits_add_device_node (CdiResolvedEdits *edits,
                                    const char       *path,
                                    const char       *host_path)
{
  CdiDeviceNode *device_nodes;
  char *path_copy;
  char *host_path_copy = NULL;

  if (edits == NULL ||
      path == NULL ||
      !can_grow (edits->n_device_nodes, sizeof (*device_nodes)))
    return false;

  path_copy = cdi_strdup (path);
  if (path_copy == NULL)
    return false;

  if (host_path != NULL)
    {
      host_path_copy = cdi_strdup (host_path);
      if (host_path_copy == NULL)
        {
          free (path_copy);
          return false;
        }
    }

  device_nodes = realloc (edits->device_nodes,
                          (edits->n_device_nodes + 1) * sizeof (*device_nodes));
  if (device_nodes == NULL)
    {
      free (path_copy);
      free (host_path_copy);
      return false;
    }

  edits->device_nodes = device_nodes;
  edits->device_nodes[edits->n_device_nodes].path = path_copy;
  edits->device_nodes[edits->n_device_nodes].host_path = host_path_copy;
  edits->n_device_nodes++;
  return true;
}

bool
cdi_resolved_edits_add_mount (CdiResolvedEdits *edits,
                              const char       *host_path,
                              const char       *container_path,
                              bool              readonly)
{
  CdiMount *mounts;
  char *host_path_copy;
  char *container_path_copy;

  if (edits == NULL ||
      host_path == NULL ||
      container_path == NULL ||
      !can_grow (edits->n_mounts, sizeof (*mounts)))
    return false;

  host_path_copy = cdi_strdup (host_path);
  if (host_path_copy == NULL)
    return false;

  container_path_copy = cdi_strdup (container_path);
  if (container_path_copy == NULL)
    {
      free (host_path_copy);
      return false;
    }

  mounts = realloc (edits->mounts, (edits->n_mounts + 1) * sizeof (*mounts));
  if (mounts == NULL)
    {
      free (host_path_copy);
      free (container_path_copy);
      return false;
    }

  edits->mounts = mounts;
  edits->mounts[edits->n_mounts].host_path = host_path_copy;
  edits->mounts[edits->n_mounts].container_path = container_path_copy;
  edits->mounts[edits->n_mounts].readonly = readonly;
  edits->n_mounts++;
  return true;
}

void
cdi_resolved_edits_add_unsupported (CdiResolvedEdits    *edits,
                                    CdiUnsupportedMask   unsupported)
{
  if (edits == NULL)
    return;

  edits->unsupported |= unsupported;
}

const CdiEnv *
cdi_resolved_edits_get_env (const CdiResolvedEdits *edits,
                            size_t                 *n_env)
{
  if (n_env != NULL)
    *n_env = edits != NULL ? edits->n_env : 0;

  return edits != NULL ? edits->env : NULL;
}

const CdiDeviceNode *
cdi_resolved_edits_get_device_nodes (const CdiResolvedEdits *edits,
                                     size_t                 *n_nodes)
{
  if (n_nodes != NULL)
    *n_nodes = edits != NULL ? edits->n_device_nodes : 0;

  return edits != NULL ? edits->device_nodes : NULL;
}

const CdiMount *
cdi_resolved_edits_get_mounts (const CdiResolvedEdits *edits,
                               size_t                 *n_mounts)
{
  if (n_mounts != NULL)
    *n_mounts = edits != NULL ? edits->n_mounts : 0;

  return edits != NULL ? edits->mounts : NULL;
}

CdiUnsupportedMask
cdi_resolved_edits_get_unsupported (const CdiResolvedEdits *edits)
{
  return edits != NULL ? edits->unsupported : CDI_UNSUPPORTED_NONE;
}

void
cdi_resolved_edits_free (CdiResolvedEdits *edits)
{
  size_t i;

  if (edits == NULL)
    return;

  for (i = 0; i < edits->n_env; i++)
    free ((char *) edits->env[i].value);
  free (edits->env);

  for (i = 0; i < edits->n_device_nodes; i++)
    {
      free ((char *) edits->device_nodes[i].path);
      free ((char *) edits->device_nodes[i].host_path);
    }
  free (edits->device_nodes);

  for (i = 0; i < edits->n_mounts; i++)
    {
      free ((char *) edits->mounts[i].host_path);
      free ((char *) edits->mounts[i].container_path);
    }
  free (edits->mounts);

  free (edits);
}

#ifdef CDI_TESTING
CdiResolvedEdits *
cdi_resolved_edits_new_for_tests (void)
{
  return cdi_resolved_edits_new ();
}

bool
cdi_resolved_edits_add_env_for_tests (CdiResolvedEdits *edits,
                                      const char       *value)
{
  return cdi_resolved_edits_add_env (edits, value);
}

bool
cdi_resolved_edits_add_device_node_for_tests (CdiResolvedEdits *edits,
                                              const char       *path,
                                              const char       *host_path)
{
  return cdi_resolved_edits_add_device_node (edits, path, host_path);
}

bool
cdi_resolved_edits_add_mount_for_tests (CdiResolvedEdits *edits,
                                        const char       *host_path,
                                        const char       *container_path,
                                        bool              readonly)
{
  return cdi_resolved_edits_add_mount (edits, host_path, container_path, readonly);
}

void
cdi_resolved_edits_add_unsupported_for_tests (CdiResolvedEdits    *edits,
                                              CdiUnsupportedMask   unsupported)
{
  cdi_resolved_edits_add_unsupported (edits, unsupported);
}
#endif
