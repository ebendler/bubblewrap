#include <cdi/cdi.h>
#include <stdio.h>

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

int
main (void)
{
  printf ("1..2\n");
  ok (cdi_version_string ()[0] != '\0', 1, "version string is present");
  ok (!cdi_is_qualified_name ("not-a-device"), 2, "malformed FQDN is rejected");
  return failures == 0 ? 0 : 1;
}
