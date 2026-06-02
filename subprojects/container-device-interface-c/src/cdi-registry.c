#include "cdi-private.h"

#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct
{
  char *path;
  json_t *spec;
  size_t priority;
} CdiRegistrySpec;

typedef struct
{
  char *fqdn;
  size_t spec_index;
  size_t priority;
  bool conflict;
} CdiRegistryEntry;

struct CdiRegistry
{
  CdiRegistrySpec *specs;
  size_t n_specs;
  CdiRegistryEntry *entries;
  size_t n_entries;
};

struct CdiErrorList
{
  char **messages;
  size_t n_messages;
};

typedef struct
{
  char **paths;
  size_t n_paths;
} CdiPathList;

static bool
can_grow (size_t count,
          size_t element_size)
{
  return count < SIZE_MAX / element_size;
}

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
is_candidate_file (const char *name)
{
  return has_suffix (name, ".json") || has_suffix (name, ".yaml") || has_suffix (name, ".yml");
}

static int
compare_paths (const void *a,
               const void *b)
{
  const char * const *left = a;
  const char * const *right = b;

  return strcmp (*left, *right);
}

static char *
join_path (const char *dir,
           const char *name)
{
  size_t dir_len = strlen (dir);
  size_t name_len = strlen (name);
  size_t needs_slash = dir_len > 0 && dir[dir_len - 1] != '/' ? 1 : 0;
  char *path;

  if (dir_len > SIZE_MAX - needs_slash ||
      dir_len + needs_slash > SIZE_MAX - name_len ||
      dir_len + needs_slash + name_len > SIZE_MAX - 1)
    return NULL;

  path = malloc (dir_len + needs_slash + name_len + 1);
  if (path == NULL)
    return NULL;

  memcpy (path, dir, dir_len);
  if (needs_slash != 0)
    path[dir_len++] = '/';
  memcpy (path + dir_len, name, name_len + 1);
  return path;
}

static bool
path_list_add (CdiPathList *list,
               char        *path)
{
  char **paths;

  if (!can_grow (list->n_paths, sizeof (*paths)))
    return false;

  paths = realloc (list->paths, (list->n_paths + 1) * sizeof (*paths));
  if (paths == NULL)
    return false;

  list->paths = paths;
  list->paths[list->n_paths++] = path;
  return true;
}

static void
path_list_clear (CdiPathList *list)
{
  size_t i;

  for (i = 0; i < list->n_paths; i++)
    free (list->paths[i]);
  free (list->paths);
  list->paths = NULL;
  list->n_paths = 0;
}

static bool
error_list_add (CdiErrorList **errors,
                const char    *path,
                const CdiError *error)
{
  CdiErrorList *list;
  char **messages;
  const char *message = cdi_error_message (error);
  char *stored;
  size_t path_len = path != NULL ? strlen (path) : 0;
  size_t message_len = strlen (message);
  size_t extra = path != NULL ? 2 : 0;

  if (errors == NULL)
    return true;

  if (path_len > SIZE_MAX - extra ||
      path_len + extra > SIZE_MAX - message_len ||
      path_len + extra + message_len > SIZE_MAX - 1)
    return false;

  if (*errors == NULL)
    {
      *errors = calloc (1, sizeof (**errors));
      if (*errors == NULL)
        return false;
    }
  list = *errors;

  if (!can_grow (list->n_messages, sizeof (*messages)))
    return false;

  stored = malloc (path_len + extra + message_len + 1);
  if (stored == NULL)
    return false;

  if (path != NULL)
    snprintf (stored, path_len + extra + message_len + 1, "%s: %s", path, message);
  else
    memcpy (stored, message, message_len + 1);

  messages = realloc (list->messages, (list->n_messages + 1) * sizeof (*messages));
  if (messages == NULL)
    {
      free (stored);
      return false;
    }

  list->messages = messages;
  list->messages[list->n_messages++] = stored;
  return true;
}

static bool
error_list_add_message (CdiErrorList **errors,
                        const char    *path,
                        const char    *message)
{
  CdiError *error = NULL;
  bool ret;

  cdi_set_error (&error, "%s", message);
  ret = error_list_add (errors, path, error);
  cdi_error_free (error);
  return ret;
}

static bool
collect_candidate_files (const char   *dir,
                         CdiPathList  *paths,
                         CdiErrorList **errors)
{
  DIR *dirp;
  struct dirent *entry;

  dirp = opendir (dir);
  if (dirp == NULL)
    {
      int saved_errno = errno;

      if (errno == ENOENT || errno == ENOTDIR)
        return true;

      return error_list_add_message (errors, dir, strerror (saved_errno));
    }

  errno = 0;
  while ((entry = readdir (dirp)) != NULL)
    {
      char *path;

      if (!is_candidate_file (entry->d_name))
        continue;

      path = join_path (dir, entry->d_name);
      if (path == NULL)
        {
          closedir (dirp);
          return false;
        }

      if (!path_list_add (paths, path))
        {
          free (path);
          closedir (dirp);
          return false;
        }
    }

  if (errno != 0)
    {
      int saved_errno = errno;
      closedir (dirp);
      return error_list_add_message (errors, dir, strerror (saved_errno));
    }

  closedir (dirp);
  qsort (paths->paths, paths->n_paths, sizeof (paths->paths[0]), compare_paths);
  return true;
}

static bool
registry_add_spec (CdiRegistry *registry,
                   const char  *path,
                   json_t      *spec,
                   size_t       priority,
                   size_t      *index_out)
{
  CdiRegistrySpec *specs;
  char *path_copy;

  if (!can_grow (registry->n_specs, sizeof (*specs)))
    return false;

  path_copy = cdi_strdup (path);
  if (path_copy == NULL)
    return false;

  specs = realloc (registry->specs, (registry->n_specs + 1) * sizeof (*specs));
  if (specs == NULL)
    {
      free (path_copy);
      return false;
    }

  registry->specs = specs;
  registry->specs[registry->n_specs].path = path_copy;
  registry->specs[registry->n_specs].spec = spec;
  registry->specs[registry->n_specs].priority = priority;

  *index_out = registry->n_specs++;
  return true;
}

static char *
make_fqdn (const char *kind,
           const char *name)
{
  size_t kind_len = strlen (kind);
  size_t name_len = strlen (name);
  char *fqdn;

  if (kind_len > SIZE_MAX - 1 ||
      kind_len + 1 > SIZE_MAX - name_len ||
      kind_len + 1 + name_len > SIZE_MAX - 1)
    return NULL;

  fqdn = malloc (kind_len + 1 + name_len + 1);
  if (fqdn == NULL)
    return NULL;

  memcpy (fqdn, kind, kind_len);
  fqdn[kind_len] = '=';
  memcpy (fqdn + kind_len + 1, name, name_len + 1);
  return fqdn;
}

static CdiRegistryEntry *
registry_find_entry (CdiRegistry *registry,
                     const char  *fqdn)
{
  size_t i;

  for (i = 0; i < registry->n_entries; i++)
    {
      if (strcmp (registry->entries[i].fqdn, fqdn) == 0)
        return &registry->entries[i];
    }

  return NULL;
}

static bool
registry_add_entry (CdiRegistry *registry,
                    char        *fqdn,
                    size_t       spec_index,
                    size_t       priority)
{
  CdiRegistryEntry *existing = registry_find_entry (registry, fqdn);
  CdiRegistryEntry *entries;

  if (existing != NULL)
    {
      if (priority > existing->priority)
        {
          free (existing->fqdn);
          existing->fqdn = fqdn;
          existing->spec_index = spec_index;
          existing->priority = priority;
          existing->conflict = false;
          return true;
        }

      if (priority == existing->priority)
        existing->conflict = true;

      free (fqdn);
      return true;
    }

  if (!can_grow (registry->n_entries, sizeof (*entries)))
    {
      free (fqdn);
      return false;
    }

  entries = realloc (registry->entries, (registry->n_entries + 1) * sizeof (*entries));
  if (entries == NULL)
    {
      free (fqdn);
      return false;
    }

  registry->entries = entries;
  registry->entries[registry->n_entries].fqdn = fqdn;
  registry->entries[registry->n_entries].spec_index = spec_index;
  registry->entries[registry->n_entries].priority = priority;
  registry->entries[registry->n_entries].conflict = false;
  registry->n_entries++;
  return true;
}

static bool
registry_index_spec (CdiRegistry *registry,
                     size_t       spec_index)
{
  json_t *spec = registry->specs[spec_index].spec;
  const char *kind = json_string_value (json_object_get (spec, "kind"));
  json_t *devices = json_object_get (spec, "devices");
  size_t priority = registry->specs[spec_index].priority;
  size_t i;
  json_t *device;

  json_array_foreach (devices, i, device)
    {
      const char *name = json_string_value (json_object_get (device, "name"));
      char *fqdn = make_fqdn (kind, name);

      if (fqdn == NULL)
        return false;

      if (!registry_add_entry (registry, fqdn, spec_index, priority))
        return false;
    }

  return true;
}

static bool
registry_load_file (CdiRegistry    *registry,
                    const char     *path,
                    size_t          priority,
                    CdiErrorList  **errors)
{
  CdiError *error = NULL;
  json_t *spec;
  size_t spec_index;

  spec = cdi_load_spec_from_file (path, &error);
  if (spec == NULL)
    {
      bool ret = error_list_add (errors, path, error);
      cdi_error_free (error);
      return ret;
    }

  if (!registry_add_spec (registry, path, spec, priority, &spec_index))
    {
      json_decref (spec);
      return false;
    }

  if (!registry_index_spec (registry, spec_index))
    return false;

  return true;
}

static CdiRegistry *
cdi_registry_load_dirs_internal (const char     * const *dirs,
                                 size_t                 n_dirs,
                                 CdiErrorList         **errors)
{
  CdiRegistry *registry = calloc (1, sizeof (*registry));
  size_t i;

  if (errors != NULL)
    *errors = NULL;

  if (registry == NULL)
    return NULL;

  for (i = 0; i < n_dirs; i++)
    {
      CdiPathList paths = { 0 };
      size_t j;

      if (dirs[i] == NULL)
        continue;

      if (!collect_candidate_files (dirs[i], &paths, errors))
        {
          path_list_clear (&paths);
          cdi_registry_free (registry);
          return NULL;
        }

      for (j = 0; j < paths.n_paths; j++)
        {
          if (!registry_load_file (registry, paths.paths[j], i, errors))
            {
              path_list_clear (&paths);
              cdi_registry_free (registry);
              return NULL;
            }
        }

      path_list_clear (&paths);
    }

  return registry;
}

CdiRegistry *
cdi_registry_load_default (CdiErrorList **errors)
{
  static const char * const dirs[] = {
    "/etc/cdi",
    "/var/run/cdi",
  };

  return cdi_registry_load_dirs_internal (dirs, 2, errors);
}

bool
cdi_registry_resolve_many (CdiRegistry        *registry,
                           const char * const *fqdns,
                           size_t              n_fqdns,
                           CdiResolvedEdits  **out,
                           CdiError          **error)
{
  CdiResolvedEdits *resolved = NULL;
  bool *spec_applied = NULL;
  size_t i;

  if (error != NULL)
    *error = NULL;

  if (out == NULL)
    {
      cdi_set_error (error, "CDI registry resolver output parameter is NULL");
      return false;
    }

  *out = NULL;

  if (registry == NULL)
    {
      cdi_set_error (error, "CDI registry is NULL");
      return false;
    }

  if (fqdns == NULL && n_fqdns > 0)
    {
      cdi_set_error (error, "CDI device request list is NULL");
      return false;
    }

  resolved = cdi_resolved_edits_new ();
  if (resolved == NULL)
    {
      cdi_set_error (error, "out of memory resolving CDI registry devices");
      return false;
    }

  if (registry->n_specs > 0)
    {
      spec_applied = calloc (registry->n_specs, sizeof (*spec_applied));
      if (spec_applied == NULL)
        {
          cdi_set_error (error, "out of memory resolving CDI registry devices");
          goto fail;
        }
    }

  for (i = 0; i < n_fqdns; i++)
    {
      CdiQualifiedName parsed = { 0 };
      CdiRegistryEntry *entry;
      json_t *spec;

      if (!cdi_parse_qualified_name (fqdns[i], &parsed, error))
        goto fail;
      cdi_qualified_name_clear (&parsed);

      entry = registry_find_entry (registry, fqdns[i]);
      if (entry == NULL)
        {
          cdi_set_error (error, "unresolvable CDI device %s: device not found", fqdns[i]);
          goto fail;
        }

      if (entry->conflict)
        {
          cdi_set_error (error, "conflicting CDI device %s", fqdns[i]);
          goto fail;
        }

      spec = registry->specs[entry->spec_index].spec;
      if (spec_applied != NULL && !spec_applied[entry->spec_index])
        {
          if (!cdi_resolved_edits_append_spec (resolved, spec, error))
            goto fail;
          spec_applied[entry->spec_index] = true;
        }

      if (!cdi_resolved_edits_append_device (resolved, spec, fqdns[i], error))
        goto fail;
    }

  free (spec_applied);
  *out = resolved;
  return true;

fail:
  free (spec_applied);
  cdi_resolved_edits_free (resolved);
  *out = NULL;
  return false;
}

void
cdi_registry_free (CdiRegistry *registry)
{
  size_t i;

  if (registry == NULL)
    return;

  for (i = 0; i < registry->n_specs; i++)
    {
      free (registry->specs[i].path);
      json_decref (registry->specs[i].spec);
    }
  free (registry->specs);

  for (i = 0; i < registry->n_entries; i++)
    free (registry->entries[i].fqdn);
  free (registry->entries);

  free (registry);
}

size_t
cdi_error_list_count (const CdiErrorList *errors)
{
  return errors != NULL ? errors->n_messages : 0;
}

const char *
cdi_error_list_get (const CdiErrorList *errors,
                    size_t              index)
{
  if (errors == NULL || index >= errors->n_messages)
    return NULL;

  return errors->messages[index];
}

void
cdi_error_list_free (CdiErrorList *errors)
{
  size_t i;

  if (errors == NULL)
    return;

  for (i = 0; i < errors->n_messages; i++)
    free (errors->messages[i]);
  free (errors->messages);
  free (errors);
}

#ifdef CDI_TESTING
CdiRegistry *
cdi_registry_load_dirs_for_tests (const char     * const *dirs,
                                  size_t                 n_dirs,
                                  CdiErrorList         **errors)
{
  return cdi_registry_load_dirs_internal (dirs, n_dirs, errors);
}
#endif
