#include "sv.h"
#include <ctype.h>
#include <string.h>
#include <stdlib.h>

String_View sv_from_cstr(const char *cstr)
{
    String_View sv;
    sv.data = cstr;
    sv.count = strlen(cstr);
    return sv;
}

String_View sv_chop(String_View *sv, size_t n)
{
    String_View chopped;

    if (n > sv->count) n = sv->count;
    chopped.data = sv->data;
    chopped.count = n;
    sv->data += n;
    sv->count -= n;
    return chopped;
}

String_View sv_trim_left(String_View sv)
{
    size_t i = 0;

    while (i < sv.count && isspace(sv.data[i])) {
        ++i;
    }

    sv_chop(&sv, i);
    return sv;
}

String_View sv_trim_right(String_View sv)
{
    size_t i = 0;

    while (i < sv.count && isspace(sv.data[sv.count - i - 1])) {
        ++i;
    }

    return sv_chop(&sv, sv.count - i);
}

String_View sv_trim(String_View sv)
{
    return sv_trim_right(sv_trim_left(sv));
}

String_View sv_chop_while(String_View *sv, int (*pred)(int))
{
    size_t i = 0;

    while (i < sv->count && pred(sv->data[i])) {
        ++i;
    }

    return sv_chop(sv, i);
}

double sv_to_double(String_View sv)
{
    char buf[256];
    size_t n = sv.count;
    if (n > sizeof buf - 1) n = sizeof buf - 1;
    memcpy(buf, sv.data, n);
    buf[n] = 0;
    return strtod(buf, NULL);
}

int sv_eq_cstr(String_View sv, const char *cstr)
{
    size_t cl = strlen(cstr);
    size_t i = 0;

    if (sv.count != cl) return 0;

    for (i = 0; i < sv.count; ++i) {
        if (*cstr++ != sv.data[i]) return 0;
    }

    return *cstr == '\0';
}

int sv_starts_with(String_View sv, const char *prefix)
{
    size_t prefix_len = strlen(prefix);
    size_t i = 0;

    if (prefix_len > sv.count) return 0;

    for (; i < prefix_len; ++i) {
        if (prefix[i] != sv.data[i]) return 0;
    }
    return 1;
}
