#include <ctype.h>
#include <string.h>
#include <wctype.h>

#define CLASS(name)                                                            \
  int isw##name(wint_t c) { return c < 128 && is##name((int)c); }

CLASS(alnum)
CLASS(alpha)
CLASS(blank)
CLASS(cntrl)
CLASS(digit)
CLASS(graph)
CLASS(lower)
CLASS(print)
CLASS(punct)
CLASS(space)
CLASS(upper)
CLASS(xdigit)

wint_t towlower(wint_t c) { return c < 128 ? (wint_t)tolower((int)c) : c; }
wint_t towupper(wint_t c) { return c < 128 ? (wint_t)toupper((int)c) : c; }

static const struct {
  const char *name;
  int (*test)(wint_t);
} classes[] = {
    {"alnum", iswalnum}, {"alpha", iswalpha}, {"blank", iswblank},
    {"cntrl", iswcntrl}, {"digit", iswdigit}, {"graph", iswgraph},
    {"lower", iswlower}, {"print", iswprint}, {"punct", iswpunct},
    {"space", iswspace}, {"upper", iswupper}, {"xdigit", iswxdigit},
};
#define CLASSES ((int)(sizeof classes / sizeof *classes))

wctype_t wctype(const char *name) {
  for (int i = 0; i < CLASSES; i++)
    if (strcmp(name, classes[i].name) == 0)
      return i + 1;
  return 0;
}

int iswctype(wint_t c, wctype_t type) {
  return type > 0 && type <= CLASSES && classes[type - 1].test(c);
}

wctrans_t wctrans(const char *name) {
  if (strcmp(name, "tolower") == 0)
    return 1;
  return strcmp(name, "toupper") == 0 ? 2 : 0;
}

wint_t towctrans(wint_t c, wctrans_t type) {
  return type == 1 ? towlower(c) : type == 2 ? towupper(c) : c;
}
