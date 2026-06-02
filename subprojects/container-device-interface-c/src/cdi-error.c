#include "cdi-private.h"

#include <stdio.h>
#include <string.h>

static const char cdi_error_fallback_message[] = "CDI error details unavailable";

const char *
cdi_version_string (void)
{
  return CDI_VERSION_STRING;
}

char *
cdi_strdup (const char *value)
{
  size_t len;
  char *copy;

  if (value == NULL)
    return NULL;

  len = strlen (value);
  copy = malloc (len + 1);
  if (copy == NULL)
    return NULL;

  memcpy (copy, value, len + 1);
  return copy;
}

char *
cdi_strndup (const char *value,
             size_t len)
{
  char *copy;

  if (value == NULL)
    return NULL;

  copy = malloc (len + 1);
  if (copy == NULL)
    return NULL;

  memcpy (copy, value, len);
  copy[len] = '\0';
  return copy;
}

void
cdi_set_error (CdiError **error,
               const char *format,
               ...)
{
  va_list args;
  va_list copy;
  int len;
  char *message;
  CdiError *replacement;

  if (error == NULL)
    return;

  replacement = malloc (sizeof (*replacement));
  if (replacement == NULL)
    {
      cdi_error_free (*error);
      *error = NULL;
      return;
    }

  va_start (args, format);
  va_copy (copy, args);
  len = vsnprintf (NULL, 0, format, copy);
  va_end (copy);

  if (len < 0)
    {
      va_end (args);
      message = NULL;
    }
  else
    {
      message = malloc ((size_t) len + 1);
      if (message != NULL)
        vsnprintf (message, (size_t) len + 1, format, args);
      va_end (args);
    }

  if (message == NULL)
    {
      message = cdi_strdup (cdi_error_fallback_message);
      if (message == NULL)
        {
          free (replacement);
          cdi_error_free (*error);
          *error = NULL;
          return;
        }
    }

  replacement->message = message;

  cdi_error_free (*error);
  *error = replacement;
}

const char *
cdi_error_message (const CdiError *error)
{
  if (error == NULL || error->message == NULL)
    return cdi_error_fallback_message;

  return error->message;
}

void
cdi_error_free (CdiError *error)
{
  if (error == NULL)
    return;

  free (error->message);
  free (error);
}
