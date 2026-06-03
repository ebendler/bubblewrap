#include "cdi-private.h"

#include <jansson.h>
#include <stdint.h>
#include <string.h>

typedef enum
{
  CDI_SPEC_VERSION_0_3_0 = 0,
  CDI_SPEC_VERSION_0_4_0,
  CDI_SPEC_VERSION_0_5_0,
  CDI_SPEC_VERSION_0_6_0,
  CDI_SPEC_VERSION_0_7_0,
  CDI_SPEC_VERSION_0_8_0,
  CDI_SPEC_VERSION_1_0_0,
  CDI_SPEC_VERSION_1_1_0,
  CDI_SPEC_VERSION_LAST,
} CdiSpecVersion;

static const char * const cdi_spec_version_strings[CDI_SPEC_VERSION_LAST] = {
  "0.3.0",
  "0.4.0",
  "0.5.0",
  "0.6.0",
  "0.7.0",
  "0.8.0",
  "1.0.0",
  "1.1.0",
};

static bool
has_suffix (const char *value,
            const char *suffix)
{
  size_t value_len = strlen (value);
  size_t suffix_len = strlen (suffix);

  if (value_len < suffix_len)
    return false;

  return strcmp (value + value_len - suffix_len, suffix) == 0;
}

static bool
has_allowed_key (const char *key,
                 const char * const *allowed)
{
  size_t i;

  for (i = 0; allowed[i] != NULL; i++)
    {
      if (strcmp (key, allowed[i]) == 0)
        return true;
    }

  return false;
}

static bool
validate_allowed_keys (json_t *object,
                       const char *where,
                       const char * const *allowed,
                       CdiError **error)
{
  const char *key;
  json_t *value;

  json_object_foreach (object, key, value)
    {
      if (!has_allowed_key (key, allowed))
        {
          cdi_set_error (error, "unknown field in %s: %s", where, key);
          return false;
        }
    }

  return true;
}

static const char *
cdi_spec_version_string (CdiSpecVersion version)
{
  return version < CDI_SPEC_VERSION_LAST ? cdi_spec_version_strings[version] : "unknown";
}

static bool
parse_cdi_version (const char     *declared,
                   CdiSpecVersion *out,
                   CdiError      **error)
{
  size_t i;

  for (i = 0; i < CDI_SPEC_VERSION_LAST; i++)
    {
      if (strcmp (declared, cdi_spec_version_strings[i]) == 0)
        {
          *out = (CdiSpecVersion) i;
          return true;
        }
    }

  cdi_set_error (error,
                 "unsupported cdiVersion %s; supported versions are 0.3.0, 0.4.0, 0.5.0, "
                 "0.6.0, 0.7.0, 0.8.0, 1.0.0, and 1.1.0",
                 declared);
  return false;
}

static bool
require_cdi_version (CdiSpecVersion  declared,
                     CdiSpecVersion  required,
                     const char     *field,
                     CdiError      **error)
{
  if (declared >= required)
    return true;

  cdi_set_error (error,
                 "%s requires cdiVersion %s or newer",
                 field,
                 cdi_spec_version_string (required));
  return false;
}

static json_t *
get_required_member (json_t *object,
                     const char *key,
                     const char *where,
                     CdiError **error)
{
  json_t *value = json_object_get (object, key);

  if (value == NULL)
    cdi_set_error (error, "%s requires field %s", where, key);

  return value;
}

static bool
get_required_string (json_t *object,
                     const char *key,
                     const char *where,
                     const char **out,
                     CdiError **error)
{
  json_t *value = get_required_member (object, key, where, error);

  if (value == NULL)
    return false;

  if (!json_is_string (value))
    {
      cdi_set_error (error, "%s field %s must be a string", where, key);
      return false;
    }

  *out = json_string_value (value);
  return true;
}

static bool
get_required_non_empty_string (json_t *object,
                               const char *key,
                               const char *where,
                               const char **out,
                               CdiError **error)
{
  if (!get_required_string (object, key, where, out, error))
    return false;

  if ((*out)[0] == '\0')
    {
      cdi_set_error (error, "%s field %s must be non-empty", where, key);
      return false;
    }

  return true;
}

static bool
validate_env_value (const char *env_value,
                    const char *where,
                    size_t      index,
                    CdiError  **error)
{
  const char *equals = strchr (env_value, '=');

  if (equals == NULL || equals == env_value)
    {
      cdi_set_error (error,
                     "%s environment value %zu must contain a non-empty name and '='",
                     where,
                     index);
      return false;
    }

  return true;
}

static bool
validate_env (json_t *env,
              const char *where,
              CdiError **error)
{
  size_t i;
  json_t *value;

  if (!json_is_array (env))
    {
      cdi_set_error (error, "%s env must be an array", where);
      return false;
    }

  json_array_foreach (env, i, value)
    {
      const char *env_value;

      if (!json_is_string (value))
        {
          cdi_set_error (error, "%s env value %zu must be a string", where, i);
          return false;
        }

      env_value = json_string_value (value);
      if (!validate_env_value (env_value, where, i, error))
        return false;
    }

  return true;
}

static bool
validate_optional_string (json_t      *object,
                          const char  *key,
                          const char  *where,
                          bool         non_empty,
                          const char **out,
                          CdiError   **error)
{
  json_t *value = json_object_get (object, key);
  const char *string_value;

  if (out != NULL)
    *out = NULL;

  if (value == NULL)
    return true;

  if (!json_is_string (value))
    {
      cdi_set_error (error, "%s field %s must be a string", where, key);
      return false;
    }

  string_value = json_string_value (value);
  if (non_empty && string_value[0] == '\0')
    {
      cdi_set_error (error, "%s field %s must be non-empty", where, key);
      return false;
    }

  if (out != NULL)
    *out = string_value;
  return true;
}

static bool
validate_optional_integer (json_t     *object,
                           const char *key,
                           const char *where,
                           bool        non_negative,
                           CdiError  **error)
{
  json_t *value = json_object_get (object, key);
  json_int_t integer;

  if (value == NULL)
    return true;

  if (!json_is_integer (value))
    {
      cdi_set_error (error, "%s field %s must be an integer", where, key);
      return false;
    }

  integer = json_integer_value (value);
  if (non_negative && integer < 0)
    {
      cdi_set_error (error, "%s field %s must be non-negative", where, key);
      return false;
    }

  return true;
}

static bool
validate_uint32_value (json_t     *value,
                       const char *where,
                       CdiError  **error)
{
  json_int_t integer;

  if (!json_is_integer (value))
    {
      cdi_set_error (error, "%s must be an integer", where);
      return false;
    }

  integer = json_integer_value (value);
  if (integer < 0 || integer > (json_int_t) UINT32_MAX)
    {
      cdi_set_error (error, "%s must be a uint32", where);
      return false;
    }

  return true;
}

static bool
validate_string_array (json_t     *array,
                       const char *where,
                       CdiError  **error)
{
  size_t i;
  json_t *value;

  if (!json_is_array (array))
    {
      cdi_set_error (error, "%s must be an array", where);
      return false;
    }

  json_array_foreach (array, i, value)
    {
      if (!json_is_string (value))
        {
          cdi_set_error (error, "%s value %zu must be a string", where, i);
          return false;
        }
    }

  return true;
}

static bool
validate_device_permissions (const char *permissions,
                             CdiError  **error)
{
  bool seen_read = false;
  bool seen_write = false;
  bool seen_mknod = false;
  size_t i;

  if (permissions[0] == '\0')
    {
      cdi_set_error (error, "deviceNode permissions must be non-empty");
      return false;
    }

  for (i = 0; permissions[i] != '\0'; i++)
    {
      bool *seen;

      switch (permissions[i])
        {
        case 'r':
          seen = &seen_read;
          break;

        case 'w':
          seen = &seen_write;
          break;

        case 'm':
          seen = &seen_mknod;
          break;

        default:
          cdi_set_error (error,
                         "deviceNode permissions contain invalid permission %c",
                         permissions[i]);
          return false;
        }

      if (*seen)
        {
          cdi_set_error (error,
                         "deviceNode permissions contain duplicate permission %c",
                         permissions[i]);
          return false;
        }
      *seen = true;
    }

  return true;
}

static bool
validate_device_type (const char *type,
                      const char *path,
                      CdiError  **error)
{
  if (type == NULL ||
      strcmp (type, "") == 0 ||
      strcmp (type, "b") == 0 ||
      strcmp (type, "c") == 0 ||
      strcmp (type, "u") == 0 ||
      strcmp (type, "p") == 0)
    return true;

  cdi_set_error (error, "deviceNode %s has invalid type %s", path, type);
  return false;
}

static bool
validate_annotations (json_t         *annotations,
                      const char     *where,
                      CdiSpecVersion  version,
                      CdiError      **error)
{
  const char *key;
  json_t *value;

  if (!require_cdi_version (version, CDI_SPEC_VERSION_0_6_0, "annotations", error))
    return false;

  if (!json_is_object (annotations))
    {
      cdi_set_error (error, "%s annotations must be an object", where);
      return false;
    }

  json_object_foreach (annotations, key, value)
    {
      if (!json_is_string (value))
        {
          cdi_set_error (error, "%s annotations value for %s must be a string", where, key);
          return false;
        }
    }

  return true;
}

static bool
kind_class_name_has_dot (const char *kind)
{
  const char *slash = strchr (kind, '/');

  return slash != NULL && strchr (slash + 1, '.') != NULL;
}

static bool
validate_hook_name (const char *hook_name)
{
  static const char * const known_hook_names[] = {
    "prestart",
    "createRuntime",
    "createContainer",
    "startContainer",
    "poststart",
    "poststop",
    NULL,
  };
  size_t i;

  for (i = 0; known_hook_names[i] != NULL; i++)
    {
      if (strcmp (hook_name, known_hook_names[i]) == 0)
        return true;
    }

  return false;
}

static bool
validate_hook (json_t     *hook,
               size_t      index,
               const char *where,
               CdiError  **error)
{
  static const char * const allowed[] = {
    "hookName",
    "path",
    "args",
    "env",
    "timeout",
    NULL,
  };
  const char *hook_name;
  const char *path;
  json_t *args;
  json_t *env;
  json_t *timeout;

  if (!json_is_object (hook))
    {
      cdi_set_error (error, "%s hooks value %zu must be an object", where, index);
      return false;
    }

  if (!validate_allowed_keys (hook, "hook", allowed, error))
    return false;

  if (!get_required_non_empty_string (hook, "hookName", "hook", &hook_name, error) ||
      !get_required_non_empty_string (hook, "path", "hook", &path, error))
    return false;

  if (!validate_hook_name (hook_name))
    {
      cdi_set_error (error, "hook field hookName has unknown CDI hook name: %s", hook_name);
      return false;
    }

  if (path[0] != '/')
    {
      cdi_set_error (error, "hook field path must be absolute");
      return false;
    }

  args = json_object_get (hook, "args");
  if (args != NULL && !validate_string_array (args, "hook args", error))
    return false;

  env = json_object_get (hook, "env");
  if (env != NULL && !validate_env (env, "hook", error))
    return false;

  timeout = json_object_get (hook, "timeout");
  if (timeout != NULL)
    {
      if (!validate_uint32_value (timeout, "hook field timeout", error))
        return false;

      if (json_integer_value (timeout) <= 0)
        {
          cdi_set_error (error, "hook field timeout must be greater than zero");
          return false;
        }
    }

  return true;
}

static bool
validate_hooks (json_t     *hooks,
                const char *where,
                CdiError  **error)
{
  size_t i;
  json_t *hook;

  if (!json_is_array (hooks))
    {
      cdi_set_error (error, "%s hooks must be an array", where);
      return false;
    }

  json_array_foreach (hooks, i, hook)
    {
      if (!validate_hook (hook, i, where, error))
        return false;
    }

  return true;
}

static bool
validate_additional_gids (json_t     *gids,
                          const char *where,
                          CdiError  **error)
{
  size_t i;
  json_t *gid;

  if (!json_is_array (gids))
    {
      cdi_set_error (error, "%s additionalGids must be an array", where);
      return false;
    }

  json_array_foreach (gids, i, gid)
    {
      if (!validate_uint32_value (gid, "additionalGids value", error))
        return false;
    }

  return true;
}

static bool
validate_intel_rdt_clos_id (const char *clos_id,
                            CdiError  **error)
{
  if (strcmp (clos_id, "") == 0 || strcmp (clos_id, "/") == 0)
    return true;

  if (strlen (clos_id) >= 4096 ||
      strcmp (clos_id, ".") == 0 ||
      strcmp (clos_id, "..") == 0 ||
      strpbrk (clos_id, "/\n") != NULL)
    {
      cdi_set_error (error, "invalid ClosID");
      return false;
    }

  return true;
}

static bool
validate_intel_rdt (json_t         *intel_rdt,
                    const char     *where,
                    CdiSpecVersion  version,
                    CdiError      **error)
{
  static const char * const allowed[] = {
    "closID",
    "l3CacheSchema",
    "memBwSchema",
    "schemata",
    "enableMonitoring",
    NULL,
  };
  const char *clos_id;
  json_t *schemata;
  json_t *enable_monitoring;

  if (!json_is_object (intel_rdt))
    {
      cdi_set_error (error, "%s intelRdt must be an object", where);
      return false;
    }

  if (!validate_allowed_keys (intel_rdt, "intelRdt", allowed, error))
    return false;

  if (!validate_optional_string (intel_rdt, "closID", "intelRdt", false, &clos_id, error) ||
      !validate_optional_string (intel_rdt, "l3CacheSchema", "intelRdt", false, NULL, error) ||
      !validate_optional_string (intel_rdt, "memBwSchema", "intelRdt", false, NULL, error))
    return false;

  if (clos_id != NULL && !validate_intel_rdt_clos_id (clos_id, error))
    return false;

  schemata = json_object_get (intel_rdt, "schemata");
  if (schemata != NULL)
    {
      if (!require_cdi_version (version, CDI_SPEC_VERSION_1_1_0, "intelRdt.schemata", error))
        return false;

      if (!validate_string_array (schemata, "intelRdt schemata", error))
        return false;
    }

  enable_monitoring = json_object_get (intel_rdt, "enableMonitoring");
  if (enable_monitoring != NULL)
    {
      if (!require_cdi_version (version,
                                CDI_SPEC_VERSION_1_1_0,
                                "intelRdt.enableMonitoring",
                                error))
        return false;

      if (!json_is_boolean (enable_monitoring))
        {
          cdi_set_error (error, "intelRdt field enableMonitoring must be a boolean");
          return false;
        }
    }

  return true;
}

static bool
validate_net_device (json_t     *net_device,
                     size_t      index,
                     const char *where,
                     const char **host_interface_name,
                     const char **name,
                     CdiError  **error)
{
  static const char * const allowed[] = {
    "hostInterfaceName",
    "name",
    NULL,
  };

  if (!json_is_object (net_device))
    {
      cdi_set_error (error, "%s netDevices value %zu must be an object", where, index);
      return false;
    }

  if (!validate_allowed_keys (net_device, "netDevice", allowed, error))
    return false;

  return get_required_non_empty_string (net_device,
                                        "hostInterfaceName",
                                        "netDevice",
                                        host_interface_name,
                                        error) &&
         get_required_non_empty_string (net_device, "name", "netDevice", name, error);
}

static bool
validate_net_devices (json_t     *net_devices,
                      const char *where,
                      CdiError  **error)
{
  size_t i;
  json_t *net_device;

  if (!json_is_array (net_devices))
    {
      cdi_set_error (error, "%s netDevices must be an array", where);
      return false;
    }

  json_array_foreach (net_devices, i, net_device)
    {
      const char *host_interface_name;
      const char *name;
      size_t j;

      if (!validate_net_device (net_device,
                                i,
                                where,
                                &host_interface_name,
                                &name,
                                error))
        return false;

      for (j = 0; j < i; j++)
        {
          json_t *other = json_array_get (net_devices, j);
          const char *other_host_interface_name = json_string_value (
            json_object_get (other, "hostInterfaceName"));
          const char *other_name = json_string_value (json_object_get (other, "name"));

          if (strcmp (host_interface_name, other_host_interface_name) == 0)
            {
              cdi_set_error (error,
                             "duplicate CDI netDevice hostInterfaceName: %s",
                             host_interface_name);
              return false;
            }

          if (strcmp (name, other_name) == 0)
            {
              cdi_set_error (error, "duplicate CDI netDevice name: %s", name);
              return false;
            }
        }
    }

  return true;
}

static bool
validate_device_node (json_t *node,
                      size_t index,
                      const char *where,
                      CdiSpecVersion version,
                      CdiError **error)
{
  static const char * const allowed[] = {
    "path",
    "hostPath",
    "type",
    "major",
    "minor",
    "fileMode",
    "permissions",
    "uid",
    "gid",
    NULL,
  };
  json_t *host_path;
  const char *permissions;
  const char *path;
  const char *type;

  if (!json_is_object (node))
    {
      cdi_set_error (error, "%s deviceNodes value %zu must be an object", where, index);
      return false;
    }

  if (!validate_allowed_keys (node, "deviceNode", allowed, error))
    return false;

  if (!get_required_non_empty_string (node, "path", "deviceNode", &path, error))
    return false;

  host_path = json_object_get (node, "hostPath");
  if (host_path != NULL)
    {
      if (!require_cdi_version (version, CDI_SPEC_VERSION_0_5_0, "deviceNode.hostPath", error))
        return false;

      if (!json_is_null (host_path) && !json_is_string (host_path))
        {
          cdi_set_error (error, "deviceNode field hostPath must be a string or null");
          return false;
        }
    }

  if (!validate_optional_string (node, "type", "deviceNode", false, &type, error) ||
      !validate_optional_integer (node, "major", "deviceNode", false, error) ||
      !validate_optional_integer (node, "minor", "deviceNode", false, error) ||
      !validate_optional_integer (node, "fileMode", "deviceNode", true, error))
    return false;

  if (!validate_device_type (type, path, error))
    return false;

  if (json_object_get (node, "uid") != NULL &&
      !validate_uint32_value (json_object_get (node, "uid"), "deviceNode field uid", error))
    return false;

  if (json_object_get (node, "gid") != NULL &&
      !validate_uint32_value (json_object_get (node, "gid"), "deviceNode field gid", error))
    return false;

  if (!validate_optional_string (node, "permissions", "deviceNode", false, &permissions, error))
    return false;

  if (permissions != NULL && !validate_device_permissions (permissions, error))
    return false;

  return true;
}

static bool
validate_device_nodes (json_t *nodes,
                       const char *where,
                       CdiSpecVersion version,
                       CdiError **error)
{
  size_t i;
  json_t *node;

  if (!json_is_array (nodes))
    {
      cdi_set_error (error, "%s deviceNodes must be an array", where);
      return false;
    }

  json_array_foreach (nodes, i, node)
    {
      if (!validate_device_node (node, i, where, version, error))
        return false;
    }

  return true;
}

static bool
validate_mount_options (json_t *options,
                        const char *where,
                        CdiError **error)
{
  size_t i;
  json_t *option;

  if (!json_is_array (options))
    {
      cdi_set_error (error, "%s mount options must be an array", where);
      return false;
    }

  json_array_foreach (options, i, option)
    {
      if (!json_is_string (option))
        {
          cdi_set_error (error, "%s mount option %zu must be a string", where, i);
          return false;
        }
    }

  return true;
}

static bool
validate_mount (json_t *mount,
                size_t index,
                const char *where,
                CdiSpecVersion version,
                CdiError **error)
{
  static const char * const allowed[] = {
    "hostPath",
    "containerPath",
    "type",
    "options",
    NULL,
  };
  const char *host_path;
  const char *container_path;
  json_t *options;

  if (!json_is_object (mount))
    {
      cdi_set_error (error, "%s mounts value %zu must be an object", where, index);
      return false;
    }

  if (!validate_allowed_keys (mount, "mount", allowed, error))
    return false;

  if (!get_required_non_empty_string (mount, "hostPath", "mount", &host_path, error) ||
      !get_required_non_empty_string (mount, "containerPath", "mount", &container_path, error))
    return false;

  if (json_object_get (mount, "type") != NULL)
    {
      if (!require_cdi_version (version, CDI_SPEC_VERSION_0_4_0, "mount.type", error))
        return false;

      if (!validate_optional_string (mount, "type", "mount", false, NULL, error))
        return false;
    }

  options = json_object_get (mount, "options");
  if (options != NULL && !validate_mount_options (options, "mount", error))
    return false;

  return true;
}

static bool
validate_mounts (json_t *mounts,
                 const char *where,
                 CdiSpecVersion version,
                 CdiError **error)
{
  size_t i;
  json_t *mount;

  if (!json_is_array (mounts))
    {
      cdi_set_error (error, "%s mounts must be an array", where);
      return false;
    }

  json_array_foreach (mounts, i, mount)
    {
      if (!validate_mount (mount, i, where, version, error))
        return false;
    }

  return true;
}

static bool
validate_container_edits (json_t *edits,
                          const char *where,
                          CdiSpecVersion version,
                          CdiError **error)
{
  static const char * const allowed[] = {
    "env",
    "deviceNodes",
    "mounts",
    "hooks",
    "additionalGids",
    "intelRdt",
    "netDevices",
    NULL,
  };
  json_t *env;
  json_t *device_nodes;
  json_t *mounts;
  json_t *hooks;
  json_t *additional_gids;
  json_t *intel_rdt;
  json_t *net_devices;

  if (!json_is_object (edits))
    {
      cdi_set_error (error, "%s containerEdits must be an object", where);
      return false;
    }

  if (!validate_allowed_keys (edits, "containerEdits", allowed, error))
    return false;

  env = json_object_get (edits, "env");
  if (env != NULL && !validate_env (env, where, error))
    return false;

  device_nodes = json_object_get (edits, "deviceNodes");
  if (device_nodes != NULL && !validate_device_nodes (device_nodes, where, version, error))
    return false;

  mounts = json_object_get (edits, "mounts");
  if (mounts != NULL && !validate_mounts (mounts, where, version, error))
    return false;

  hooks = json_object_get (edits, "hooks");
  if (hooks != NULL && !validate_hooks (hooks, where, error))
    return false;

  additional_gids = json_object_get (edits, "additionalGids");
  if (additional_gids != NULL)
    {
      if (!require_cdi_version (version, CDI_SPEC_VERSION_0_7_0, "additionalGids", error))
        return false;

      if (!validate_additional_gids (additional_gids, where, error))
        return false;
    }

  intel_rdt = json_object_get (edits, "intelRdt");
  if (intel_rdt != NULL)
    {
      if (!require_cdi_version (version, CDI_SPEC_VERSION_0_7_0, "intelRdt", error))
        return false;

      if (!validate_intel_rdt (intel_rdt, where, version, error))
        return false;
    }

  net_devices = json_object_get (edits, "netDevices");
  if (net_devices != NULL)
    {
      if (!require_cdi_version (version, CDI_SPEC_VERSION_1_1_0, "netDevices", error))
        return false;

      if (!validate_net_devices (net_devices, where, error))
        return false;
    }

  return true;
}

static bool
validate_device (json_t *device,
                 size_t index,
                 CdiSpecVersion version,
                 CdiError **error)
{
  static const char * const allowed[] = {
    "name",
    "containerEdits",
    "annotations",
    NULL,
  };
  const char *name;
  json_t *annotations;
  json_t *edits;

  if (!json_is_object (device))
    {
      cdi_set_error (error, "devices value %zu must be an object", index);
      return false;
    }

  if (!validate_allowed_keys (device, "device", allowed, error))
    return false;

  if (!get_required_non_empty_string (device, "name", "device", &name, error))
    return false;

  if (!cdi_is_valid_device_name (name))
    {
      cdi_set_error (error, "invalid CDI device name: %s", name);
      return false;
    }

  annotations = json_object_get (device, "annotations");
  if (annotations != NULL && !validate_annotations (annotations, "device", version, error))
    return false;

  edits = get_required_member (device, "containerEdits", "device", error);
  if (edits == NULL)
    return false;

  return validate_container_edits (edits, "device", version, error);
}

static bool
validate_devices (json_t *devices,
                  CdiSpecVersion version,
                  CdiError **error)
{
  size_t i;
  json_t *device;

  if (!json_is_array (devices))
    {
      cdi_set_error (error, "CDI spec devices must be an array");
      return false;
    }

  json_array_foreach (devices, i, device)
    {
      size_t j;
      json_t *other;
      const char *name;

      if (!validate_device (device, i, version, error))
        return false;

      name = json_string_value (json_object_get (device, "name"));
      json_array_foreach (devices, j, other)
        {
          const char *other_name;

          if (j <= i)
            continue;

          if (!json_is_object (other))
            continue;

          other_name = json_string_value (json_object_get (other, "name"));
          if (other_name != NULL && strcmp (name, other_name) == 0)
            {
              cdi_set_error (error, "duplicate CDI device: %s", name);
              return false;
            }
        }
    }

  return true;
}

static bool
validate_spec (json_t *spec,
               CdiError **error)
{
  static const char * const allowed[] = {
    "cdiVersion",
    "kind",
    "annotations",
    "containerEdits",
    "devices",
    NULL,
  };
  const char *cdi_version;
  const char *kind;
  CdiSpecVersion version;
  json_t *annotations;
  json_t *container_edits;
  json_t *devices;

  if (!json_is_object (spec))
    {
      cdi_set_error (error, "CDI spec must be an object");
      return false;
    }

  if (!validate_allowed_keys (spec, "CDI spec", allowed, error))
    return false;

  if (!get_required_string (spec, "cdiVersion", "CDI spec", &cdi_version, error) ||
      !get_required_string (spec, "kind", "CDI spec", &kind, error))
    return false;

  if (!parse_cdi_version (cdi_version, &version, error))
    return false;

  if (!cdi_is_valid_kind (kind))
    {
      cdi_set_error (error, "invalid CDI kind: %s", kind);
      return false;
    }

  if (kind_class_name_has_dot (kind) &&
      !require_cdi_version (version,
                            CDI_SPEC_VERSION_0_6_0,
                            "kind class names containing '.'",
                            error))
    return false;

  annotations = json_object_get (spec, "annotations");
  if (annotations != NULL && !validate_annotations (annotations, "CDI spec", version, error))
    return false;

  container_edits = json_object_get (spec, "containerEdits");
  if (container_edits != NULL &&
      !validate_container_edits (container_edits, "CDI spec", version, error))
    return false;

  devices = get_required_member (spec, "devices", "CDI spec", error);
  if (devices == NULL)
    return false;

  return validate_devices (devices, version, error);
}

static bool
append_env (CdiResolvedEdits *resolved,
            json_t *env,
            CdiError **error)
{
  size_t i;
  json_t *value;

  if (env == NULL)
    return true;

  json_array_foreach (env, i, value)
    {
      if (!cdi_resolved_edits_add_env (resolved, json_string_value (value)))
        {
          cdi_set_error (error, "out of memory adding CDI environment edit");
          return false;
        }
    }

  return true;
}

static const char *
optional_string_or_null (json_t *object,
                         const char *key)
{
  json_t *value = json_object_get (object, key);

  if (value == NULL || json_is_null (value))
    return NULL;

  return json_string_value (value);
}

static bool
append_device_nodes (CdiResolvedEdits *resolved,
                     json_t *nodes,
                     CdiError **error)
{
  size_t i;
  json_t *node;

  if (nodes == NULL)
    return true;

  json_array_foreach (nodes, i, node)
    {
      if (!cdi_resolved_edits_add_device_node (
            resolved,
            json_string_value (json_object_get (node, "path")),
            optional_string_or_null (node, "hostPath")))
        {
          cdi_set_error (error, "out of memory adding CDI device node edit");
          return false;
        }
    }

  return true;
}

static bool
mount_options_readonly (json_t *options)
{
  size_t i;
  json_t *option;

  if (options == NULL)
    return false;

  json_array_foreach (options, i, option)
    {
      if (strcmp (json_string_value (option), "ro") == 0)
        return true;
    }

  return false;
}

static bool
append_mounts (CdiResolvedEdits *resolved,
               json_t *mounts,
               CdiError **error)
{
  size_t i;
  json_t *mount;

  if (mounts == NULL)
    return true;

  json_array_foreach (mounts, i, mount)
    {
      if (!cdi_resolved_edits_add_mount (
            resolved,
            json_string_value (json_object_get (mount, "hostPath")),
            json_string_value (json_object_get (mount, "containerPath")),
            mount_options_readonly (json_object_get (mount, "options"))))
        {
          cdi_set_error (error, "out of memory adding CDI mount edit");
          return false;
        }
    }

  return true;
}

static bool
append_container_edits (CdiResolvedEdits *resolved,
                        json_t *edits,
                        CdiError **error)
{
  if (edits == NULL)
    return true;

  if (json_object_get (edits, "hooks") != NULL)
    cdi_resolved_edits_add_unsupported (resolved, CDI_UNSUPPORTED_HOOKS);

  if (json_object_get (edits, "netDevices") != NULL)
    cdi_resolved_edits_add_unsupported (resolved, CDI_UNSUPPORTED_NET_DEVICES);

  if (json_object_get (edits, "additionalGids") != NULL)
    cdi_resolved_edits_add_unsupported (resolved, CDI_UNSUPPORTED_ADDITIONAL_GIDS);

  if (json_object_get (edits, "intelRdt") != NULL)
    cdi_resolved_edits_add_unsupported (resolved, CDI_UNSUPPORTED_INTEL_RDT);

  return append_env (resolved, json_object_get (edits, "env"), error) &&
         append_device_nodes (resolved, json_object_get (edits, "deviceNodes"), error) &&
         append_mounts (resolved, json_object_get (edits, "mounts"), error);
}

static json_t *
find_device (json_t *devices,
             const char *name)
{
  size_t i;
  json_t *device;

  json_array_foreach (devices, i, device)
    {
      json_t *device_name = json_object_get (device, "name");

      if (strcmp (json_string_value (device_name), name) == 0)
        return device;
    }

  return NULL;
}

json_t *
cdi_load_spec_from_file (const char *path,
                         CdiError  **error)
{
  json_error_t json_error = { 0 };
  json_t *spec;

  if (path == NULL)
    {
      cdi_set_error (error, "CDI spec path is NULL");
      return NULL;
    }

  if (has_suffix (path, ".yaml") || has_suffix (path, ".yml"))
    {
      spec = cdi_yaml_load_file (path, error);
      if (spec == NULL)
        return NULL;
    }
  else
    {
      spec = json_load_file (path, 0, &json_error);
      if (spec == NULL)
        {
          cdi_set_error (error,
                         "failed to parse CDI spec %s: %s",
                         path,
                         json_error.text[0] != '\0' ? json_error.text : "unknown JSON error");
          return NULL;
        }
    }

  if (!validate_spec (spec, error))
    {
      json_decref (spec);
      return NULL;
    }

  return spec;
}

bool
cdi_resolved_edits_append_spec (CdiResolvedEdits *resolved,
                                json_t           *spec,
                                CdiError        **error)
{
  if (resolved == NULL || spec == NULL)
    {
      cdi_set_error (error, "CDI resolved edits or spec is NULL");
      return false;
    }

  return append_container_edits (resolved, json_object_get (spec, "containerEdits"), error);
}

bool
cdi_resolved_edits_append_device (CdiResolvedEdits *resolved,
                                  json_t           *spec,
                                  const char       *fqdn,
                                  CdiError        **error)
{
  CdiQualifiedName requested = { 0 };
  json_t *devices;
  json_t *device;
  const char *kind;

  if (resolved == NULL || spec == NULL)
    {
      cdi_set_error (error, "CDI resolved edits or spec is NULL");
      return false;
    }

  if (!cdi_parse_qualified_name (fqdn, &requested, error))
    return false;

  kind = json_string_value (json_object_get (spec, "kind"));
  if (strcmp (requested.kind, kind) != 0)
    {
      cdi_set_error (error,
                     "unresolvable CDI device %s: spec kind is %s",
                     fqdn,
                     kind);
      cdi_qualified_name_clear (&requested);
      return false;
    }

  devices = json_object_get (spec, "devices");
  device = find_device (devices, requested.name);
  if (device == NULL)
    {
      cdi_set_error (error, "unresolvable CDI device %s: device not found", fqdn);
      cdi_qualified_name_clear (&requested);
      return false;
    }

  if (!append_container_edits (resolved, json_object_get (device, "containerEdits"), error))
    {
      cdi_qualified_name_clear (&requested);
      return false;
    }

  cdi_qualified_name_clear (&requested);
  return true;
}

bool
cdi_resolve_devices_from_file (const char        *path,
                               const char       **fqdns,
                               size_t             n_fqdns,
                               CdiResolvedEdits **out,
                               CdiError         **error)
{
  json_t *spec = NULL;
  CdiResolvedEdits *resolved = NULL;
  size_t i;

  if (error != NULL)
    {
      cdi_error_free (*error);
      *error = NULL;
    }

  if (out == NULL)
    {
      cdi_set_error (error, "CDI resolver output parameter is NULL");
      return false;
    }

  cdi_resolved_edits_free (*out);
  *out = NULL;

  if (fqdns == NULL && n_fqdns > 0)
    {
      cdi_set_error (error, "CDI device request list is NULL");
      return false;
    }

  spec = cdi_load_spec_from_file (path, error);
  if (spec == NULL)
    return false;

  resolved = cdi_resolved_edits_new ();
  if (resolved == NULL)
    {
      cdi_set_error (error, "out of memory resolving CDI devices");
      goto fail;
    }

  if (n_fqdns == 0)
    {
      *out = resolved;
      json_decref (spec);
      return true;
    }

  if (!cdi_resolved_edits_append_spec (resolved, spec, error))
    goto fail;

  for (i = 0; i < n_fqdns; i++)
    {
      if (!cdi_resolved_edits_append_device (resolved, spec, fqdns[i], error))
        goto fail;
    }

  *out = resolved;
  json_decref (spec);
  return true;

fail:
  cdi_resolved_edits_free (resolved);
  json_decref (spec);
  *out = NULL;
  return false;
}

#ifdef CDI_TESTING
bool
cdi_resolve_devices_from_file_for_tests (const char        *path,
                                         const char       **fqdns,
                                         size_t             n_fqdns,
                                         CdiResolvedEdits **out,
                                         CdiError         **error)
{
  return cdi_resolve_devices_from_file (path, fqdns, n_fqdns, out, error);
}
#endif
