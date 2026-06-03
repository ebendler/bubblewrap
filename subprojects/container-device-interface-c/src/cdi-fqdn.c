#include "cdi-private.h"

#include <string.h>

static bool
is_alpha (char c)
{
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

static bool
is_alnum (char c)
{
  return is_alpha (c) || (c >= '0' && c <= '9');
}

static bool
valid_kind_middle_char (char c)
{
  return is_alnum (c) || c == '_' || c == '-' || c == '.';
}

static bool
valid_name_middle_char (char c)
{
  return is_alnum (c) || c == '_' || c == '-' || c == '.' || c == ':';
}

static bool
valid_kind_part (const char *value,
                 size_t len)
{
  size_t i;

  if (len < 2 || !is_alpha (value[0]) || !is_alnum (value[len - 1]))
    return false;

  for (i = 1; i + 1 < len; i++)
    {
      if (!valid_kind_middle_char (value[i]))
        return false;
    }

  return true;
}

static bool
valid_device_name (const char *value,
                   size_t len)
{
  size_t i;

  if (len == 0 || !is_alnum (value[0]) || !is_alnum (value[len - 1]))
    return false;

  for (i = 1; i + 1 < len; i++)
    {
      if (!valid_name_middle_char (value[i]))
        return false;
    }

  return true;
}

static bool
valid_kind (const char *value,
            size_t      len)
{
  const char *slash;
  size_t vendor_len;
  size_t class_len;

  if (value == NULL ||
      len == 0 ||
      value[0] == '/' ||
      memchr (value, '=', len) != NULL)
    return false;

  slash = memchr (value, '/', len);
  if (slash == NULL ||
      slash == value ||
      slash + 1 == value + len ||
      memchr (slash + 1, '/', len - (size_t) (slash - value) - 1) != NULL)
    return false;

  vendor_len = (size_t) (slash - value);
  class_len = len - vendor_len - 1;

  return valid_kind_part (value, vendor_len) &&
         valid_kind_part (slash + 1, class_len);
}

bool
cdi_is_valid_kind (const char *value)
{
  return value != NULL && valid_kind (value, strlen (value));
}

bool
cdi_is_valid_device_name (const char *value)
{
  return value != NULL && valid_device_name (value, strlen (value));
}

static bool
validate_qualified_name (const char *value,
                         const char **eq_out,
                         const char **slash_out)
{
  const char *eq;
  const char *slash;
  size_t kind_len;
  size_t name_len;

  if (value == NULL || value[0] == '\0' || value[0] == '/')
    return false;

  eq = strchr (value, '=');
  if (eq == NULL || eq == value || eq[1] == '\0')
    return false;

  slash = strchr (value, '/');
  if (slash == NULL || slash == value || slash > eq || strchr (slash + 1, '/') != NULL)
    return false;

  kind_len = (size_t) (eq - value);
  name_len = strlen (eq + 1);

  if (!valid_kind (value, kind_len) ||
      !valid_device_name (eq + 1, name_len))
    return false;

  if (eq_out != NULL)
    *eq_out = eq;
  if (slash_out != NULL)
    *slash_out = slash;

  return true;
}

bool
cdi_parse_qualified_name (const char       *value,
                          CdiQualifiedName *out,
                          CdiError        **error)
{
  CdiQualifiedName tmp = { 0 };
  const char *eq = NULL;

  if (out == NULL)
    {
      cdi_set_error (error, "invalid CDI device name: output parameter is NULL");
      return false;
    }

  out->kind = NULL;
  out->name = NULL;

  if (!validate_qualified_name (value, &eq, NULL))
    {
      cdi_set_error (error, "invalid CDI device name: %s", value != NULL ? value : "(null)");
      return false;
    }

  tmp.kind = cdi_strndup (value, (size_t) (eq - value));
  tmp.name = cdi_strdup (eq + 1);
  if (tmp.kind == NULL || tmp.name == NULL)
    {
      cdi_qualified_name_clear (&tmp);
      cdi_set_error (error, "out of memory parsing CDI device name");
      return false;
    }

  *out = tmp;
  return true;
}

bool
cdi_is_qualified_name (const char *value)
{
  return validate_qualified_name (value, NULL, NULL);
}

void
cdi_qualified_name_clear (CdiQualifiedName *name)
{
  if (name == NULL)
    return;

  free (name->kind);
  free (name->name);
  name->kind = NULL;
  name->name = NULL;
}
