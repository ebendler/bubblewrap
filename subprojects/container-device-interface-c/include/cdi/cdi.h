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

typedef enum
{
  CDI_UNSUPPORTED_NONE = 0,
  CDI_UNSUPPORTED_HOOKS = 1 << 0,
  CDI_UNSUPPORTED_NET_DEVICES = 1 << 1,
  CDI_UNSUPPORTED_ADDITIONAL_GIDS = 1 << 2,
  CDI_UNSUPPORTED_INTEL_RDT = 1 << 3,
} CdiUnsupportedMask;

typedef struct
{
  char *kind;
  char *name;
} CdiQualifiedName;

typedef struct
{
  const char *value;
} CdiEnv;

typedef struct
{
  const char *path;
  const char *host_path;
} CdiDeviceNode;

typedef struct
{
  const char *host_path;
  const char *container_path;
  bool readonly;
} CdiMount;

/*
 * On success, initializes @out with newly allocated fields. On failure, leaves
 * @out as { NULL, NULL }. Call cdi_qualified_name_clear() before reusing an
 * output struct that previously held a successful parse result.
 */
bool cdi_parse_qualified_name (const char       *value,
                               CdiQualifiedName *out,
                               CdiError        **error);
void cdi_qualified_name_clear (CdiQualifiedName *name);

/* Returns a stable non-NULL fallback for NULL errors. */
const char *cdi_error_message (const CdiError *error);
void cdi_error_free (CdiError *error);

const CdiEnv *cdi_resolved_edits_get_env (const CdiResolvedEdits *edits,
                                          size_t                 *n_env);
const CdiDeviceNode *cdi_resolved_edits_get_device_nodes (const CdiResolvedEdits *edits,
                                                          size_t                 *n_nodes);
const CdiMount *cdi_resolved_edits_get_mounts (const CdiResolvedEdits *edits,
                                               size_t                 *n_mounts);
CdiUnsupportedMask cdi_resolved_edits_get_unsupported (const CdiResolvedEdits *edits);
void cdi_resolved_edits_free (CdiResolvedEdits *edits);

#ifdef CDI_TESTING
CdiResolvedEdits *cdi_resolved_edits_new_for_tests (void);
bool cdi_resolved_edits_add_env_for_tests (CdiResolvedEdits *edits,
                                           const char       *value);
bool cdi_resolved_edits_add_device_node_for_tests (CdiResolvedEdits *edits,
                                                   const char       *path,
                                                   const char       *host_path);
bool cdi_resolved_edits_add_mount_for_tests (CdiResolvedEdits *edits,
                                             const char       *host_path,
                                             const char       *container_path,
                                             bool              readonly);
void cdi_resolved_edits_add_unsupported_for_tests (CdiResolvedEdits    *edits,
                                                   CdiUnsupportedMask   unsupported);
bool cdi_resolve_devices_from_file_for_tests (const char        *path,
                                              const char       **fqdns,
                                              size_t             n_fqdns,
                                              CdiResolvedEdits **out,
                                              CdiError         **error);
#endif

#ifdef __cplusplus
}
#endif
