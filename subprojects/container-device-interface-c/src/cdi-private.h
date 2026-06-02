#pragma once

#include <cdi-config.h>
#include <cdi/cdi.h>

#include <stdarg.h>
#include <stdlib.h>

struct CdiError
{
  char *message;
};

char *cdi_strdup (const char *value);
char *cdi_strndup (const char *value,
                   size_t len);
void cdi_set_error (CdiError **error,
                    const char *format,
                    ...)
  __attribute__((format (printf, 2, 3)));
