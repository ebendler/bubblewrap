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

typedef struct
{
  char *kind;
  char *name;
} CdiQualifiedName;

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

#ifdef __cplusplus
}
#endif
