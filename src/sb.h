#ifndef SB_H_
#define SB_H_

#include <stdlib.h>
#include <assert.h>

#define da_append(da, x)                                                \
    do {                                                                \
        if ((da)->count >= (da)->capacity) {                            \
            (da)->capacity = (da)->capacity ? (da)->capacity * 2 : 1;   \
            (da)->items = realloc((da)->items, (da)->capacity * sizeof(*(da)->items)); \
            assert((da)->items);                                        \
        }                                                               \
        (da)->items[(da)->count++] = x;                                 \
    } while (0)


#define da_append_many(da, xs, cnt)                                     \
    do {                                                                \
        assert(sizeof (*(xs)) == sizeof (*(da)->items));                \
        while ((da)->count + cnt > (da)->capacity) {                    \
            (da)->capacity = (da)->capacity ? (da)->capacity * 2 : 1;   \
            (da)->items = realloc((da)->items, (da)->capacity * sizeof(*(da)->items)); \
            assert((da)->items);                                        \
        }                                                               \
        memcpy(&(da)->items[(da)->count], xs, (cnt) * sizeof(*(xs)));   \
        (da)->count += cnt;                                             \
    } while (0)

typedef struct {
    char *items;
    size_t count;
    size_t capacity;
} String_Builder;

#define sb_push(sb, x) da_append(sb, x);
#define sb_push_cstr(sb, cstr) do { da_append_many(sb, cstr, strlen(cstr)); } while (0)
#define sb_push_sv(sb, sv) do { da_append_many(sb, (sv).data, (sv).count); } while (0)

#endif
