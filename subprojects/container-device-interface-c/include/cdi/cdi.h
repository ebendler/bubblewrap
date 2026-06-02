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
