#ifndef SV_H_
#define SV_H_
#include <stddef.h>

typedef struct {
    const char *data;
    size_t count;
} String_View;

String_View sv_from_cstr(const char *cstr);
String_View sv_chop(String_View *sv, size_t n);
String_View sv_trim_left(String_View sv);
String_View sv_trim_right(String_View sv);
String_View sv_trim(String_View sv);
String_View sv_chop_while(String_View *sv, int (*pred)(int));
double sv_to_double(String_View sv);
int sv_eq_cstr(String_View sv, const char *cstr);
int sv_starts_with(String_View sv, const char *prefix);


#endif
