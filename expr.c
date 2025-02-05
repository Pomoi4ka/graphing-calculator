#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>

typedef struct {
    const char *data;
    size_t count;
} String_View;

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

enum expr_type {
    ET_BINOP,
    ET_FUNCALL,
    ET_CONST,
    ET_VAR,
    ET_UNARY
};

enum op {
    OP_ADD,
    OP_SUB,
    OP_MUL,
    OP_DIV,
    OP_POW
};

struct expr_binop {
    enum op op;
    struct expr *lhs, *rhs;
};

struct func_args {
    struct expr **items;
    size_t count;
    size_t capacity;
};

struct expr_funcall {
    String_View funcname;
    struct func_args args;
};

typedef struct expr {
    enum expr_type type;
    union {
        struct expr_binop e_binop;
        struct expr_funcall e_funcall;
        double e_const;
        String_View e_var;
        struct expr *e_unary;
    } as;
} Expr;

const char *op_fmt(enum op op)
{
    switch (op) {
    case OP_ADD: return "+";
    case OP_SUB: return "-";
    case OP_DIV: return "/";
    case OP_MUL: return "*";
    case OP_POW: return "^";
    }
    return "unknown";
}

void print_expr(Expr *expr, int indent)
{
    switch (expr->type) {
    case ET_BINOP:
        printf("%*sop: %s\n", indent*4, "", op_fmt(expr->as.e_binop.op));
        printf("%*slhs:\n", (indent + 1)*4, "");
        print_expr(expr->as.e_binop.lhs, indent + 1);
        printf("%*srhs:\n", (indent + 1)*4, "");
        print_expr(expr->as.e_binop.rhs, indent + 1);
        break;
    case ET_CONST:
        printf("%*sconst: %f\n", indent*4, "", expr->as.e_const); break;
    case ET_VAR:
        printf("%*svar: %.*s\n", indent*4, "",
               (int)expr->as.e_var.count,
               expr->as.e_var.data); break;
    case ET_FUNCALL: {
        size_t i;
        printf("%*sfuncall: %.*s\n", indent*4, "",
               (int)expr->as.e_funcall.funcname.count,
               expr->as.e_funcall.funcname.data);
        printf("%*sargs:\n", (indent + 1)*4, "");
        for (i = 0; i < expr->as.e_funcall.args.count; ++i) {
            print_expr(expr->as.e_funcall.args.items[i], indent + 1);
        }
    } break;
    case ET_UNARY:
        printf("%*sunary: neg\n", indent*4, "");
        print_expr(expr->as.e_unary, indent + 1);
        break;
    default: assert(0 && "not implemented");
    }
}

typedef struct {
    void *mem;
    size_t size;
    size_t pos;
} Expr_Pool;

Expr_Pool new_expr_pool(void)
{
    Expr_Pool pool;
    pool.size = 40*1024;
    pool.mem = malloc(pool.size);
    pool.pos = 0;
    return pool;
}

Expr *pool_new_expr(Expr_Pool *pool)
{
    void *ptr = (char*)pool->mem + pool->pos;
    pool->pos += sizeof(Expr);
    return ptr;
}

#define NO_OP (1<<3)

int get_op(char c) {
    switch (c) {
    case '+': return OP_ADD;
    case '-': return OP_SUB;
    case '(': case 'x':
         return OP_MUL|NO_OP;
    case '*': return OP_MUL;
    case '/': return OP_DIV;
    case '^': return OP_POW;
    }
    return -1;
}

int op_prec(enum op op)
{
    switch (op) {
    case OP_ADD: return 0;
    case OP_SUB: return 1;
    case OP_MUL: case OP_DIV: return 2;
    case OP_POW: return 2;
    }
    assert(0 && "unreachable");
}

int isconst(int c)
{
    return isdigit(c) || c == '.';
}

#define da_append(da, x)                                                \
    do {                                                                \
        if ((da)->count >= (da)->capacity) {                            \
            (da)->capacity = (da)->capacity ? (da)->capacity * 2 : 1;   \
            (da)->items = realloc((da)->items, (da)->capacity * sizeof(*(da)->items)); \
            assert((da)->items);                                        \
        }                                                               \
        (da)->items[(da)->count++] = x;                                 \
    } while (0)

Expr *parse_expr(Expr_Pool *pool, String_View *whole, int prec);

int parse_funcall_args(struct func_args *args, Expr_Pool *pool, String_View *whole)
{
    memset(args, 0, sizeof *args);
    while (whole->count && whole->data[0] != ')') {
        Expr *expr = parse_expr(pool, whole, -1);
        if (expr == NULL) return 0;
        da_append(args, expr);
        if (whole->count && whole->data[0] != ',') break;
        sv_chop(whole, 1);
    }
    return 1;
}

int parse_term(Expr **expr, Expr_Pool *pool, String_View *whole)
{
    *whole = sv_trim_left(*whole);
    if (whole->count == 0) {
        return 0;
    }
    switch (whole->data[0]) {
    case '(':
        sv_chop(whole, 1);
        *expr = parse_expr(pool, whole, -1);
        sv_chop(whole, 1);
        return 1;
    case '-':
        sv_chop(whole, 1);
        *expr = pool_new_expr(pool);
        (*expr)->type = ET_UNARY;
        (*expr)->as.e_unary = parse_expr(pool, whole, -1);
        return 1;
    }

    if (isdigit(whole->data[0])) {
        String_View c = sv_chop_while(whole, isconst);
        *expr = pool_new_expr(pool);
        (*expr)->type = ET_CONST;
        (*expr)->as.e_const = sv_to_double(c);
        return 1;
    }

    if (isalpha(whole->data[0])) {
        String_View name = sv_chop_while(whole, isalnum);
        *expr = pool_new_expr(pool);
        if (whole->count && whole->data[0] == '(') {
            int ret;
            (*expr)->type = ET_FUNCALL;
            (*expr)->as.e_funcall.funcname = name;
            sv_chop(whole, 1);
            ret = parse_funcall_args(&(*expr)->as.e_funcall.args, pool, whole);
            sv_chop(whole, 1);
            return ret;
        }
        (*expr)->type = ET_VAR;
        (*expr)->as.e_var = name;
        return 1;
    }

    return 1;
}

Expr *parse_expr(Expr_Pool *pool, String_View *whole, int prec)
{
    Expr *expr = NULL;
    *whole = sv_trim_left(*whole);
    if (!parse_term(&expr, pool, whole)) return NULL;
    while (whole->count &&
           whole->data[0] != ')' &&
           whole->data[0] != ',') {
        Expr *lhs;
        int op;
        *whole = sv_trim_left(*whole);
        if (whole->count == 0) break;
        op = get_op(whole->data[0]);
        if (op_prec(op & ~NO_OP) < prec) break;

        lhs = expr;
        expr = pool_new_expr(pool);
        expr->type = ET_BINOP;
        expr->as.e_binop.lhs = lhs;
        expr->as.e_binop.op = op & ~NO_OP;
        if ((op & NO_OP) == 0) sv_chop(whole, 1);
        expr->as.e_binop.rhs = parse_expr(pool, whole, op_prec(op & ~NO_OP));
        if (expr->as.e_binop.rhs == NULL) return NULL;
    }

    return expr;
}

Expr *parse_expr_cstr(Expr_Pool *pool, const char *cstr)
{
    String_View whole = sv_from_cstr(cstr);
    return parse_expr(pool, &whole, -1);
}

struct function {
    const char *name;
    int arity;
    union {
        double (*a1)(double);
        double (*a2)(double, double);
    } arities;
};

struct functions {
    struct function *items;
    size_t count;
    size_t capacity;
};

void add_function(struct functions *fncs, struct function f)
{
    da_append(fncs, f);
}

struct function *find_function(struct functions *fncs, String_View name)
{
    size_t i;
    for (i = 0; i < fncs->count; ++i) {
        if (!sv_eq_cstr(name, fncs->items[i].name)) continue;
        return &fncs->items[i];
    }
    return NULL;
}

double eval_expr(Expr *expr, Expr *x, struct functions *fncs)
{
    switch (expr->type) {
    case ET_CONST: return expr->as.e_const;
    case ET_BINOP: {
        double lhs, rhs;
        lhs = eval_expr(expr->as.e_binop.lhs, x, fncs);
        rhs = eval_expr(expr->as.e_binop.rhs, x, fncs);
        printf("%s: %f, %f\n", op_fmt(expr->as.e_binop.op), lhs, rhs);
        switch (expr->as.e_binop.op) {
        case OP_ADD: return lhs + rhs;
        case OP_SUB: return lhs - rhs;
        case OP_MUL: return lhs * rhs;
        case OP_DIV: return lhs / rhs;
        case OP_POW: return pow(lhs, rhs);
        }
    } break;
    case ET_FUNCALL: {
        struct function *f = find_function(fncs, expr->as.e_funcall.funcname);
        if (f == NULL) {
            return 1.0/0.0;
        }
        if (f->arity != (int)expr->as.e_funcall.args.count) {
            return 1.0/0.0;
        }

        switch (f->arity) {
        case 1: {
            double a1 = eval_expr(expr->as.e_funcall.args.items[0], x, fncs);
            return f->arities.a1(a1);
        } break;
        case 2: {
            double a1 = eval_expr(expr->as.e_funcall.args.items[0], x, fncs);
            double a2 = eval_expr(expr->as.e_funcall.args.items[1], x, fncs);
            return f->arities.a2(a1, a2);
        } break;
        }
    } break;
    case ET_VAR: {
        return eval_expr(x, NULL, fncs);
    } break;
    case ET_UNARY: {
        return -eval_expr(expr->as.e_unary, x, fncs);
    } break;
    }
    assert(0 && "not implemented");
}

double log_n(double n, double base)
{
    return log(n) / log(base);
}

struct function log_function(void)
{
    struct function f;

    f.name = "log";
    f.arity = 2;
    f.arities.a2 = log_n;

    return f;
}

struct function sqrt_function(void)
{
    struct function f;

    f.name = "sqrt";
    f.arity = 1;
    f.arities.a1 = sqrt;

    return f;
}

int main(int argc, char **argv)
{
    Expr_Pool pool;
    Expr *expr, *x;
    struct functions fncs = {0};

    if (argc < 3) {
        fprintf(stderr, "ERROR: expr expected\n");
        return 1;
    }

    pool = new_expr_pool();
    expr = parse_expr_cstr(&pool, argv[1]);
    x = parse_expr_cstr(&pool, argv[2]);

    add_function(&fncs, log_function());
    add_function(&fncs, sqrt_function());
    if (expr != NULL) {
        print_expr(expr, 0);
        printf("%f\n", eval_expr(expr, x, &fncs));
    } else {
        printf("Nil expr\n");
    }
    printf("%d\n", pool.pos);
    free(pool.mem);

    return 0;
}
