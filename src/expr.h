#ifndef EXPR_H_
#define EXPR_H_

#include <stddef.h>
#include "sv.h"
#include "sb.h"

typedef enum {
    ET_BINOP,
    ET_FUNCALL,
    ET_CONST,
    ET_VAR,
    ET_UNARY
} ExprType;

typedef enum {
    OP_SUB,
    OP_ADD,
    OP_MUL,
    OP_DIV,
    OP_POW,
    OP_LT,
    OP_LTE,
    OP_GT,
    OP_GTE,
    OP_EQ,
    OP_OR,
    OP_AND
} BinOp;

struct ExprBinop {
    BinOp op;
    struct Expr *lhs, *rhs;
};

struct FuncArgs {
    struct Expr **items;
    size_t count;
    size_t capacity;
};

struct ExprFuncall {
    String_View funcname;
    struct FuncArgs args;
};

typedef struct Expr {
    ExprType type;
    union {
        struct ExprBinop e_binop;
        struct ExprFuncall e_funcall;
        double e_const;
        String_View e_var;
        struct Expr *e_unary;
    } as;
} Expr;

typedef struct {
    void *mem;
    size_t size;
    size_t pos;
} Expr_Pool;

Expr_Pool new_expr_pool(void);
Expr *parse_expr(const char *, Expr_Pool *pool);
String_Builder generate_shader(Expr *);

#endif
