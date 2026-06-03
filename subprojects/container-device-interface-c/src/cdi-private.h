#pragma once

#include <cdi-config.h>
#include <cdi/cdi.h>

#include <jansson.h>
#include <stdarg.h>
#include <stdlib.h>

#if defined(__GNUC__) || defined(__clang__)
#define CDI_PRIVATE __attribute__((visibility ("hidden")))
#else
#define CDI_PRIVATE
#endif

struct CdiError
{
  char *message;
};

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

CDI_PRIVATE char *cdi_strdup (const char *value);
CDI_PRIVATE char *cdi_strndup (const char *value,
                               size_t len);
CDI_PRIVATE bool cdi_is_valid_kind (const char *value);
CDI_PRIVATE bool cdi_is_valid_device_name (const char *value);
CDI_PRIVATE void cdi_set_error (CdiError **error,
                                const char *format,
                                ...)
  __attribute__((format (printf, 2, 3)));
CDI_PRIVATE json_t *cdi_yaml_load_file (const char *path,
                                        CdiError  **error);
CDI_PRIVATE json_t *cdi_load_spec_from_file (const char *path,
                                             CdiError  **error);

CDI_PRIVATE CdiResolvedEdits *cdi_resolved_edits_new (void);
CDI_PRIVATE bool cdi_resolved_edits_add_env (CdiResolvedEdits *edits,
                                             const char       *value);
CDI_PRIVATE bool cdi_resolved_edits_add_device_node (CdiResolvedEdits *edits,
                                                     const char       *path,
                                                     const char       *host_path);
CDI_PRIVATE bool cdi_resolved_edits_add_mount (CdiResolvedEdits *edits,
                                               const char       *host_path,
                                               const char       *container_path,
                                               bool              readonly);
CDI_PRIVATE void cdi_resolved_edits_add_unsupported (CdiResolvedEdits    *edits,
                                                     CdiUnsupportedMask   unsupported);
CDI_PRIVATE bool cdi_resolved_edits_append_spec (CdiResolvedEdits *resolved,
                                                 json_t           *spec,
                                                 CdiError        **error);
CDI_PRIVATE bool cdi_resolved_edits_append_device (CdiResolvedEdits *resolved,
                                                   json_t           *spec,
                                                   const char       *fqdn,
                                                   CdiError        **error);
/*
 * Frees any existing *@out and clears any existing *@error at entry. On
 * success, *@out is non-NULL and *@error is NULL. On failure, *@out is NULL and
 * *@error contains the best available error unless the caller passed NULL.
 */
CDI_PRIVATE bool cdi_resolve_devices_from_file (const char        *path,
                                                const char       **fqdns,
                                                size_t             n_fqdns,
                                                CdiResolvedEdits **out,
                                                CdiError         **error);
