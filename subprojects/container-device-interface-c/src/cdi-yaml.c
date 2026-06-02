#include "cdi-private.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <yaml.h>

static void
set_yaml_parser_error (yaml_parser_t *parser,
                       const char    *path,
                       CdiError     **error)
{
  const char *problem = parser->problem != NULL ? parser->problem : "unknown YAML error";

  cdi_set_error (error,
                 "failed to parse CDI YAML spec %s: %s at line %zu, column %zu",
                 path,
                 problem,
                 parser->problem_mark.line + 1,
                 parser->problem_mark.column + 1);
}

static bool
parse_yaml_event (yaml_parser_t *parser,
                  yaml_event_t  *event,
                  const char    *path,
                  CdiError     **error)
{
  if (yaml_parser_parse (parser, event))
    return true;

  set_yaml_parser_error (parser, path, error);
  return false;
}

static bool
is_empty_document_scalar (const yaml_event_t *event)
{
  return event->type == YAML_SCALAR_EVENT &&
         event->data.scalar.length == 0 &&
         event->data.scalar.style == YAML_PLAIN_SCALAR_STYLE &&
         event->data.scalar.tag == NULL &&
         event->data.scalar.plain_implicit;
}

static bool
tag_is (const yaml_char_t *tag,
        const char        *expected)
{
  return tag != NULL && strcmp ((const char *) tag, expected) == 0;
}

static bool
is_supported_scalar_tag (const yaml_char_t *tag)
{
  return tag == NULL ||
         tag_is (tag, YAML_STR_TAG) ||
         tag_is (tag, YAML_BOOL_TAG) ||
         tag_is (tag, YAML_INT_TAG) ||
         tag_is (tag, YAML_NULL_TAG);
}

static bool
scalar_text_equal (const yaml_char_t *value,
                   size_t             len,
                   const char        *expected)
{
  size_t expected_len = strlen (expected);

  return len == expected_len && memcmp (value, expected, len) == 0;
}

static bool
scalar_text_equal_ci (const yaml_char_t *value,
                      size_t             len,
                      const char        *expected)
{
  size_t expected_len = strlen (expected);
  size_t i;

  if (len != expected_len)
    return false;

  for (i = 0; i < len; i++)
    {
      if (tolower ((unsigned char) value[i]) !=
          tolower ((unsigned char) expected[i]))
        return false;
    }

  return true;
}

static bool
scalar_text_is_null (const yaml_char_t *value,
                     size_t             len)
{
  return len == 0 ||
         scalar_text_equal (value, len, "~") ||
         scalar_text_equal_ci (value, len, "null");
}

static bool
scalar_text_is_bool (const yaml_char_t *value,
                     size_t             len,
                     bool              *out)
{
  if (scalar_text_equal_ci (value, len, "true") ||
      scalar_text_equal_ci (value, len, "yes") ||
      scalar_text_equal_ci (value, len, "on"))
    {
      *out = true;
      return true;
    }

  if (scalar_text_equal_ci (value, len, "false") ||
      scalar_text_equal_ci (value, len, "no") ||
      scalar_text_equal_ci (value, len, "off"))
    {
      *out = false;
      return true;
    }

  return false;
}

static bool
scalar_text_is_decimal_integer (const yaml_char_t *value,
                                size_t             len)
{
  size_t i = 0;

  if (len == 0)
    return false;

  if (value[0] == '-' || value[0] == '+')
    i = 1;

  if (i == len)
    return false;

  for (; i < len; i++)
    {
      if (!isdigit ((unsigned char) value[i]))
        return false;
    }

  return true;
}

static json_t *
convert_scalar_integer (const yaml_char_t *value,
                        size_t             len,
                        CdiError         **error)
{
  char *copy;
  char *end = NULL;
  long long parsed;
  json_t *integer;

  if (!scalar_text_is_decimal_integer (value, len))
    {
      cdi_set_error (error, "unsupported YAML integer value");
      return NULL;
    }

  copy = cdi_strndup ((const char *) value, len);
  if (copy == NULL)
    {
      cdi_set_error (error, "out of memory converting YAML integer");
      return NULL;
    }

  errno = 0;
  parsed = strtoll (copy, &end, 10);
  if (errno == ERANGE || end == copy || *end != '\0')
    {
      free (copy);
      cdi_set_error (error, "unsupported YAML integer value");
      return NULL;
    }
  free (copy);

  integer = json_integer ((json_int_t) parsed);
  if (integer == NULL)
    cdi_set_error (error, "out of memory converting YAML integer");

  return integer;
}

static json_t *
convert_scalar (yaml_event_t *event,
                CdiError    **error)
{
  const yaml_char_t *value = event->data.scalar.value;
  size_t len = event->data.scalar.length;
  bool bool_value;
  json_t *scalar;

  if (!is_supported_scalar_tag (event->data.scalar.tag))
    {
      cdi_set_error (error,
                     "unsupported YAML scalar tag: %s",
                     (const char *) event->data.scalar.tag);
      return NULL;
    }

  if (tag_is (event->data.scalar.tag, YAML_STR_TAG))
    {
      scalar = json_stringn ((const char *) value, len);
      if (scalar == NULL)
        cdi_set_error (error, "out of memory converting YAML string");

      return scalar;
    }

  if (tag_is (event->data.scalar.tag, YAML_NULL_TAG))
    return json_null ();

  if (tag_is (event->data.scalar.tag, YAML_BOOL_TAG))
    {
      if (!scalar_text_is_bool (value, len, &bool_value))
        {
          cdi_set_error (error, "unsupported YAML boolean value");
          return NULL;
        }

      return json_boolean (bool_value);
    }

  if (tag_is (event->data.scalar.tag, YAML_INT_TAG))
    return convert_scalar_integer (value, len, error);

  if (event->data.scalar.style == YAML_PLAIN_SCALAR_STYLE)
    {
      if (scalar_text_is_null (value, len))
        return json_null ();

      if (scalar_text_is_bool (value, len, &bool_value))
        return json_boolean (bool_value);

      if (scalar_text_is_decimal_integer (value, len))
        return convert_scalar_integer (value, len, error);
    }

  scalar = json_stringn ((const char *) value, len);
  if (scalar == NULL)
    cdi_set_error (error, "out of memory converting YAML string");

  return scalar;
}

static char *
copy_mapping_key (yaml_event_t *event,
                  size_t       *key_len,
                  CdiError    **error)
{
  const yaml_char_t *value;
  size_t len;
  char *key;

  if (event->type != YAML_SCALAR_EVENT)
    {
      cdi_set_error (error, "YAML mapping keys must be strings");
      return NULL;
    }

  if (event->data.scalar.anchor != NULL)
    {
      cdi_set_error (error, "unsupported YAML anchor in CDI spec");
      return NULL;
    }

  if (!is_supported_scalar_tag (event->data.scalar.tag) ||
      tag_is (event->data.scalar.tag, YAML_BOOL_TAG) ||
      tag_is (event->data.scalar.tag, YAML_INT_TAG) ||
      tag_is (event->data.scalar.tag, YAML_NULL_TAG))
    {
      cdi_set_error (error, "YAML mapping keys must be strings");
      return NULL;
    }

  value = event->data.scalar.value;
  len = event->data.scalar.length;
  if (memchr (value, '\0', len) != NULL)
    {
      cdi_set_error (error, "YAML mapping key contains NUL byte");
      return NULL;
    }

  key = cdi_strndup ((const char *) value, len);
  if (key == NULL)
    {
      cdi_set_error (error, "out of memory converting YAML mapping key");
      return NULL;
    }

  *key_len = len;
  return key;
}

static json_t *convert_yaml_event (yaml_parser_t *parser,
                                   yaml_event_t  *event,
                                   const char    *path,
                                   CdiError     **error);

static json_t *
convert_sequence (yaml_parser_t *parser,
                  yaml_event_t  *event,
                  const char    *path,
                  CdiError     **error)
{
  json_t *sequence;

  if (event->data.sequence_start.anchor != NULL)
    {
      cdi_set_error (error, "unsupported YAML anchor in CDI spec");
      return NULL;
    }

  if (event->data.sequence_start.tag != NULL &&
      !tag_is (event->data.sequence_start.tag, YAML_SEQ_TAG))
    {
      cdi_set_error (error,
                     "unsupported YAML sequence tag: %s",
                     (const char *) event->data.sequence_start.tag);
      return NULL;
    }

  sequence = json_array ();
  if (sequence == NULL)
    {
      cdi_set_error (error, "out of memory converting YAML sequence");
      return NULL;
    }

  while (true)
    {
      yaml_event_t child;
      json_t *value;

      if (!parse_yaml_event (parser, &child, path, error))
        goto fail;

      if (child.type == YAML_SEQUENCE_END_EVENT)
        {
          yaml_event_delete (&child);
          return sequence;
        }

      value = convert_yaml_event (parser, &child, path, error);
      if (value == NULL)
        goto fail;

      if (json_array_append (sequence, value) != 0)
        {
          json_decref (value);
          cdi_set_error (error, "out of memory appending YAML sequence value");
          goto fail;
        }
      json_decref (value);
    }

fail:
  json_decref (sequence);
  return NULL;
}

static json_t *
convert_mapping (yaml_parser_t *parser,
                 yaml_event_t  *event,
                 const char    *path,
                 CdiError     **error)
{
  json_t *mapping;

  if (event->data.mapping_start.anchor != NULL)
    {
      cdi_set_error (error, "unsupported YAML anchor in CDI spec");
      return NULL;
    }

  if (event->data.mapping_start.tag != NULL &&
      !tag_is (event->data.mapping_start.tag, YAML_MAP_TAG))
    {
      cdi_set_error (error,
                     "unsupported YAML mapping tag: %s",
                     (const char *) event->data.mapping_start.tag);
      return NULL;
    }

  mapping = json_object ();
  if (mapping == NULL)
    {
      cdi_set_error (error, "out of memory converting YAML mapping");
      return NULL;
    }

  while (true)
    {
      yaml_event_t key_event;
      char *key;
      size_t key_len = 0;
      yaml_event_t value_event;
      json_t *value;

      if (!parse_yaml_event (parser, &key_event, path, error))
        goto fail;

      if (key_event.type == YAML_MAPPING_END_EVENT)
        {
          yaml_event_delete (&key_event);
          return mapping;
        }

      key = copy_mapping_key (&key_event, &key_len, error);
      yaml_event_delete (&key_event);
      if (key == NULL)
        goto fail;

      if (json_object_getn (mapping, key, key_len) != NULL)
        {
          cdi_set_error (error, "duplicate YAML mapping key: %s", key);
          free (key);
          goto fail;
        }

      if (!parse_yaml_event (parser, &value_event, path, error))
        {
          free (key);
          goto fail;
        }

      value = convert_yaml_event (parser, &value_event, path, error);
      if (value == NULL)
        {
          free (key);
          goto fail;
        }

      if (json_object_setn (mapping, key, key_len, value) != 0)
        {
          json_decref (value);
          cdi_set_error (error, "out of memory setting YAML mapping value");
          free (key);
          goto fail;
        }
      json_decref (value);
      free (key);
    }

fail:
  json_decref (mapping);
  return NULL;
}

static json_t *
convert_yaml_event (yaml_parser_t *parser,
                    yaml_event_t  *event,
                    const char    *path,
                    CdiError     **error)
{
  json_t *value = NULL;

  switch (event->type)
    {
    case YAML_ALIAS_EVENT:
      cdi_set_error (error, "unsupported YAML alias in CDI spec");
      break;

    case YAML_SCALAR_EVENT:
      if (event->data.scalar.anchor != NULL)
        cdi_set_error (error, "unsupported YAML anchor in CDI spec");
      else
        value = convert_scalar (event, error);
      break;

    case YAML_SEQUENCE_START_EVENT:
      value = convert_sequence (parser, event, path, error);
      break;

    case YAML_MAPPING_START_EVENT:
      value = convert_mapping (parser, event, path, error);
      break;

    default:
      cdi_set_error (error, "unexpected YAML event in CDI spec");
      break;
    }

  yaml_event_delete (event);
  return value;
}

json_t *
cdi_yaml_load_file (const char *path,
                    CdiError  **error)
{
  FILE *file;
  yaml_parser_t parser;
  bool parser_initialized = false;
  yaml_event_t event;
  json_t *root = NULL;

  if (path == NULL)
    {
      cdi_set_error (error, "CDI YAML spec path is NULL");
      return NULL;
    }

  file = fopen (path, "rb");
  if (file == NULL)
    {
      cdi_set_error (error, "failed to open CDI YAML spec %s: %s", path, strerror (errno));
      return NULL;
    }

  if (!yaml_parser_initialize (&parser))
    {
      cdi_set_error (error, "failed to initialize YAML parser");
      goto out;
    }
  parser_initialized = true;
  yaml_parser_set_input_file (&parser, file);

  if (!parse_yaml_event (&parser, &event, path, error))
    goto out;

  if (event.type != YAML_STREAM_START_EVENT)
    {
      yaml_event_delete (&event);
      cdi_set_error (error, "unexpected YAML stream start in CDI spec");
      goto out;
    }
  yaml_event_delete (&event);

  if (!parse_yaml_event (&parser, &event, path, error))
    goto out;

  if (event.type == YAML_STREAM_END_EVENT)
    {
      yaml_event_delete (&event);
      cdi_set_error (error, "CDI YAML spec %s is empty", path);
      goto out;
    }

  if (event.type != YAML_DOCUMENT_START_EVENT)
    {
      yaml_event_delete (&event);
      cdi_set_error (error, "unexpected YAML document start in CDI spec");
      goto out;
    }
  yaml_event_delete (&event);

  if (!parse_yaml_event (&parser, &event, path, error))
    goto out;

  if (event.type == YAML_DOCUMENT_END_EVENT)
    {
      yaml_event_delete (&event);
      cdi_set_error (error, "CDI YAML spec %s is empty", path);
      goto out;
    }

  if (is_empty_document_scalar (&event))
    {
      yaml_event_delete (&event);
      cdi_set_error (error, "CDI YAML spec %s is empty", path);
      goto out;
    }

  root = convert_yaml_event (&parser, &event, path, error);
  if (root == NULL)
    goto out;

  if (!parse_yaml_event (&parser, &event, path, error))
    {
      json_decref (root);
      root = NULL;
      goto out;
    }

  if (event.type != YAML_DOCUMENT_END_EVENT)
    {
      yaml_event_delete (&event);
      json_decref (root);
      root = NULL;
      cdi_set_error (error, "unexpected YAML document end in CDI spec");
      goto out;
    }
  yaml_event_delete (&event);

  if (!parse_yaml_event (&parser, &event, path, error))
    {
      json_decref (root);
      root = NULL;
      goto out;
    }

  if (event.type != YAML_STREAM_END_EVENT)
    {
      yaml_event_delete (&event);
      json_decref (root);
      root = NULL;
      cdi_set_error (error, "unsupported YAML stream with multiple documents");
      goto out;
    }
  yaml_event_delete (&event);

out:
  if (parser_initialized)
    yaml_parser_delete (&parser);
  fclose (file);
  return root;
}
