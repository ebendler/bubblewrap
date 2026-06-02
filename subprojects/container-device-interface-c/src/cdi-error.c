#include "cdi-private.h"

#include <string.h>

const char *
cdi_version_string (void)
{
  return CDI_VERSION_STRING;
}

bool
cdi_is_qualified_name (const char *value)
{
  const char *eq = value != NULL ? strchr (value, '=') : NULL;
  return value != NULL && value[0] != '\0' && value[0] != '/' &&
         eq != NULL && eq != value && eq[1] != '\0';
}
