#include "expr.h"
#include <string.h>
#include <ctype.h>

#define NO_OP (1<<5)

static Expr *parse_expr_sv(Expr_Pool *pool, String_View *whole, int prec);

static int get_op(String_View sv) {
    if (!sv.count) return -1;
    if (sv_starts_with(sv, ">=")) return OP_GTE;
    if (sv_starts_with(sv, "<=")) return OP_LTE;
    switch (sv.data[0]) {
    case '+': return OP_ADD;
    case '-': return OP_SUB;
    case '(': case 'x':
         return OP_MUL|NO_OP;
    case '*': return OP_MUL;
    case '/': return OP_DIV;
    case '^': return OP_POW;
    case '<': return OP_LT;
    case '>': return OP_GT;
    case '=': return OP_EQ;
    case '&': return OP_AND;
    case '|': return OP_OR;
    }

    return -1;
}

static int op_prec(BinOp op)
{
    switch (op) {
    case OP_AND: case OP_OR: return 0;
    case OP_EQ:
    case OP_GT: case OP_GTE:
    case OP_LT: case OP_LTE:
        return 1;
    case OP_ADD: return 2;
    case OP_SUB: return 3;
    case OP_MUL: case OP_DIV: return 4;
    case OP_POW: return 5;
    }
    assert(0 && "unreachable");
}

static int isconst(int c)
{
    return isdigit(c) || c == '.';
}

static const char *op_fmt(BinOp op)
{
    switch (op) {
    case OP_ADD: return "+";
    case OP_SUB: return "-";
    case OP_DIV: return "/";
    case OP_MUL: return "*";
    case OP_POW: return "^";
    case OP_GTE: return ">=";
    case OP_GT: return ">";
    case OP_LT: return "<";
    case OP_LTE: return "<=";
    case OP_EQ: return "=";
    case OP_OR: return "|";
    case OP_AND: return "&";
    }
    return "unknown";
}

Expr_Pool new_expr_pool(void)
{
    Expr_Pool pool;
    pool.size = 40*1024;
    pool.mem = malloc(pool.size);
    pool.pos = 0;
    return pool;
}

static Expr *pool_new_expr(Expr_Pool *pool)
{
    void *ptr = (char*)pool->mem + pool->pos;
    pool->pos += sizeof(Expr);
    return ptr;
}

static int parse_funcall_args(struct FuncArgs *args, Expr_Pool *pool, String_View *whole)
{
    memset(args, 0, sizeof *args);
    while (whole->count && whole->data[0] != ')') {
        Expr *expr = parse_expr_sv(pool, whole, -1);
        if (expr == NULL) return 0;
        da_append(args, expr);
        if (whole->count && whole->data[0] != ',') break;
        sv_chop(whole, 1);
    }
    return 1;
}

static int parse_term(Expr **expr, Expr_Pool *pool, String_View *whole)
{
    *whole = sv_trim_left(*whole);
    if (whole->count == 0) {
        return 0;
    }
    switch (whole->data[0]) {
    case '(':
        sv_chop(whole, 1);
        *expr = parse_expr_sv(pool, whole, -1);
        sv_chop(whole, 1);
        return 1;
    case '-':
        sv_chop(whole, 1);
        *expr = pool_new_expr(pool);
        (*expr)->type = ET_UNARY;
        (*expr)->as.e_unary = parse_expr_sv(pool, whole, 10);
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

static Expr *parse_expr_sv(Expr_Pool *pool, String_View *whole, int prec)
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
        op = get_op(*whole);
        if (op < 0) return NULL;
        if (op_prec(op & ~NO_OP) < prec) break;

        lhs = expr;
        expr = pool_new_expr(pool);
        expr->type = ET_BINOP;
        expr->as.e_binop.lhs = lhs;
        expr->as.e_binop.op = op & ~NO_OP;
        if ((op & NO_OP) == 0) sv_chop(whole, strlen(op_fmt(op)));
        expr->as.e_binop.rhs = parse_expr_sv(pool, whole, op_prec(op & ~NO_OP));
        if (expr->as.e_binop.rhs == NULL) return NULL;
    }

    return expr;
}

Expr *parse_expr(const char *cstr, Expr_Pool *pool)
{
    String_View whole = sv_from_cstr(cstr);
    return parse_expr_sv(pool, &whole, -1);
}
