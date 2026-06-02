#include <cdi/cdi.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

static void
ok (int condition,
    int number,
    const char *description)
{
  if (!condition)
    failures++;

  printf ("%s %d - %s\n", condition ? "ok" : "not ok", number, description);
}

static void
skip (int number,
      const char *description,
      const char *reason)
{
  printf ("ok %d - %s # SKIP %s\n", number, description, reason);
}

static char *
copy_string (const char *value)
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

int
main (void)
{
  static const char *locale_candidates[] = {
    "aa_DJ.iso88591",
    "en_US.iso88591",
    "C",
  };
  CdiQualifiedName name = { 0 };
  CdiQualifiedName fresh;
  CdiError *error = NULL;
  char *saved_locale;
  const char *active_locale = NULL;
  size_t i;

  printf ("1..12\n");
  ok (cdi_is_qualified_name ("nvidia.com/gpu=0"), 1, "valid FQDN accepted");
  ok (!cdi_is_qualified_name ("not-a-device"), 2, "plain string rejected");
  ok (!cdi_is_qualified_name ("/dev/null"), 3, "path rejected");
  ok (!cdi_is_qualified_name ("nvidia.com/gpu="), 4, "empty device name rejected");
  ok (cdi_parse_qualified_name ("nvidia.com/gpu=0", &name, &error), 5, "valid FQDN parses");
  ok (name.kind != NULL && strcmp (name.kind, "nvidia.com/gpu") == 0, 6, "parsed kind matches");
  ok (name.name != NULL && strcmp (name.name, "0") == 0, 7, "parsed name matches");
  cdi_qualified_name_clear (&name);
  cdi_error_free (error);
  error = NULL;

  ok (!cdi_parse_qualified_name ("not-a-device", &name, &error) &&
      cdi_error_message (error) != NULL &&
      strstr (cdi_error_message (error), "invalid CDI device name") != NULL,
      8,
      "invalid parse reports invalid CDI device name");
  cdi_qualified_name_clear (&name);
  cdi_error_free (error);
  error = NULL;

  memset (&fresh, 0xff, sizeof (fresh));
  ok (cdi_parse_qualified_name ("nvidia.com/gpu=0", &fresh, &error) &&
      fresh.kind != NULL &&
      strcmp (fresh.kind, "nvidia.com/gpu") == 0 &&
      fresh.name != NULL &&
      strcmp (fresh.name, "0") == 0,
      9,
      "parse initializes fresh output");
  cdi_qualified_name_clear (&fresh);
  cdi_error_free (error);

  ok (cdi_error_message (NULL) != NULL, 10, "NULL error has fallback message");

  memset (&fresh, 0xff, sizeof (fresh));
  ok (!cdi_parse_qualified_name ("not-a-device", &fresh, &error) &&
      fresh.kind == NULL &&
      fresh.name == NULL,
      11,
      "invalid parse initializes fresh output as empty");
  cdi_qualified_name_clear (&fresh);
  cdi_error_free (error);

  saved_locale = setlocale (LC_CTYPE, NULL);
  saved_locale = copy_string (saved_locale);

  for (i = 0; i < sizeof (locale_candidates) / sizeof (locale_candidates[0]); i++)
    {
      active_locale = setlocale (LC_CTYPE, locale_candidates[i]);
      if (active_locale != NULL && strcmp (active_locale, "C") != 0)
        break;
      active_locale = NULL;
    }

  if (active_locale != NULL)
    ok (!cdi_is_qualified_name ("\xe9""a/gpu=0"), 12, "non-ASCII vendor byte rejected");
  else
    skip (12, "non-ASCII vendor byte rejected", "no single-byte non-C locale available");

  if (saved_locale != NULL)
    {
      setlocale (LC_CTYPE, saved_locale);
      free (saved_locale);
    }
  return failures == 0 ? 0 : 1;
}
