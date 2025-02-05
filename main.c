#define _POSIX_C_SOURCE 200112L

#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <stdarg.h>

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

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

enum expr_type {
    ET_BINOP,
    ET_FUNCALL,
    ET_CONST,
    ET_VAR,
    ET_UNARY
};

enum op {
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

#define NO_OP (1<<5)

int get_op(String_View sv) {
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

int op_prec(enum op op)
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
        (*expr)->as.e_unary = parse_expr(pool, whole, 10);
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
        op = get_op(*whole);
        if (op < 0) return NULL;
        if (op_prec(op & ~NO_OP) < prec) break;

        lhs = expr;
        expr = pool_new_expr(pool);
        expr->type = ET_BINOP;
        expr->as.e_binop.lhs = lhs;
        expr->as.e_binop.op = op & ~NO_OP;
        if ((op & NO_OP) == 0) sv_chop(whole, strlen(op_fmt(op)));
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

union arity_func {
    double (*a1)(double);
    double (*a2)(double, double);
};

struct function {
    const char *name;
    int arity;
    union arity_func arities;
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
    if (fncs == NULL) return NULL;
    for (i = 0; i < fncs->count; ++i) {
        if (!sv_eq_cstr(name, fncs->items[i].name)) continue;
        return &fncs->items[i];
    }
    return NULL;
}

double eval_expr(Expr *expr, double x, struct functions *fncs)
{
    if (expr == NULL) return 1.0/0.0;
    switch (expr->type) {
    case ET_CONST: return expr->as.e_const;
    case ET_BINOP: {
        double lhs, rhs;
        lhs = eval_expr(expr->as.e_binop.lhs, x, fncs);
        rhs = eval_expr(expr->as.e_binop.rhs, x, fncs);
        switch (expr->as.e_binop.op) {
        case OP_OR: return isfinite(lhs) && isfinite(rhs) ? lhs || rhs : 1.0/0.0;
        case OP_AND: return isfinite(lhs) && isfinite(rhs) ? lhs && rhs : 1.0/0.0;
        case OP_EQ: return isfinite(lhs) && isfinite(rhs) ? fabs(lhs - rhs) <= 1e-3 : 1.0/0.0;
        case OP_LTE: return isfinite(lhs) && isfinite(rhs) ? lhs <= rhs : 1.0/0.0;
        case OP_GTE: return isfinite(lhs) && isfinite(rhs) ? lhs >= rhs : 1.0/0.0;
        case OP_LT: return isfinite(lhs) && isfinite(rhs) ? lhs < rhs : 1.0/0.0;
        case OP_GT: return isfinite(lhs) && isfinite(rhs) ? lhs > rhs : 1.0/0.0;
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
        if (sv_eq_cstr(expr->as.e_var, "x")) return x;
        if (sv_eq_cstr(expr->as.e_var, "t")) return SDL_GetTicks64()/1000.f;
        return 1.0/0.0;
    } break;
    case ET_UNARY: {
        return -eval_expr(expr->as.e_unary, x, fncs);
    } break;
    }
    assert(0 && "unreachable");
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

union arity_func a1(double (*f)(double))
{
    union arity_func result;
    result.a1 = f;
    return result;
}

union arity_func a2(double (*f)(double, double))
{
    union arity_func result;
    result.a2 = f;
    return result;
}

struct function function(const char *name, int arity, union arity_func func)
{
    struct function f;

    f.name = name;
    f.arity = arity;
    f.arities.a1 = *(double (**)(double))&func;

    return f;
}

#define HEXCOLOR(x) \
    (((x) >> 8*0) & 0xff), \
    (((x) >> 8*1) & 0xff), \
    (((x) >> 8*2) & 0xff), \
    (((x) >> 8*3) & 0xff)

typedef struct {
    double x, y;
} vec2d;

typedef struct {
    int x, y;
} vec2i;

struct context {
    double scale;
    double target_scale;
    vec2d pos;
    vec2d target_pos;
    vec2i cursor;
    vec2i window_size;
    int text_fg;
    int text_size;
    int quit;

    SDL_Rect border;

    SDL_Renderer *renderer;
    SDL_Texture *texture;
    TTF_Font *font;
    SDL_Window *window;
    Expr_Pool expr_pool;
    Expr *expr;
    struct functions funcs;
    int expr_cur_pos;
    char expr_cstr[512];
};

#define MIN(x, y) ((x) < (y) ? (x) : (y))

int render_text(struct context *ctx, int x, int y, const char *fmt, ...)
{
    char buf[4096];
    SDL_Surface *sfc, *sfc2;
    SDL_Rect dst;
    SDL_Rect src;
    va_list va;

    va_start(va, fmt);
    vsprintf(buf, fmt, va);
    va_end(va);

    sfc = TTF_RenderUTF8_Blended(ctx->font, buf, *(SDL_Color*)&ctx->text_fg);
    if (sfc == NULL) return 0;

    dst.w = MIN(sfc->w, ctx->border.w);
    dst.h = MIN(sfc->h, ctx->border.h);
    dst.x = 0;
    dst.y = 0;

    sfc2 = SDL_ConvertSurfaceFormat(sfc, SDL_PIXELFORMAT_RGBA8888, 0);
    SDL_FreeSurface(sfc);
    SDL_UpdateTexture(ctx->texture, &dst, sfc2->pixels, sfc2->pitch);
    SDL_FreeSurface(sfc2);
    src = dst;
    dst.x = x;
    dst.y = y;
    SDL_RenderCopy(ctx->renderer, ctx->texture, &src, &dst);
    return dst.w;
}

double expr(struct context *ctx, double x)
{
    if (ctx->expr == NULL) return 1.0/0.0;
    return eval_expr(ctx->expr, x, &ctx->funcs);
}

double expr_lhs(struct context *ctx, double x)
{
    if (ctx->expr == NULL) return 1.0/0.0;
    if (ctx->expr->type != ET_BINOP) return 1.0/0.0;
    if (ctx->expr->as.e_binop.lhs == NULL) return 1.0/0.0;
    return eval_expr(ctx->expr->as.e_binop.lhs, x, &ctx->funcs);
}

double expr_rhs(struct context *ctx, double x)
{
    if (ctx->expr->as.e_binop.rhs == NULL) return 1.0/0.0;
    return eval_expr(ctx->expr->as.e_binop.rhs, x, &ctx->funcs);
}

double screen_to_world_x(struct context *ctx, int px)
{
    return (((double)px/ctx->border.w)*2 - 1)*ctx->scale - ctx->pos.x;
}

double world_to_screen_x(struct context *ctx, double px)
{
    return ((px + ctx->pos.x)/ctx->scale + 1)/2*ctx->border.w;
}

double world_to_screen_y(struct context *ctx, double py)
{
    return ((py + ctx->pos.y)/ctx->scale + 1)/2*ctx->border.w;
}

void render(struct context *ctx)
{
    const int w = ctx->border.w;
    const int h = ctx->border.h;
    const int zero = world_to_screen_y(ctx, 0);

    double x;
    int px = 0, i;

    ctx->text_fg = 0xffffffff;
    SDL_RenderSetViewport(ctx->renderer, &ctx->border);

    for (; px < w; px += 1) {
        SDL_Rect r;
        double v;
        x = screen_to_world_x(ctx, px);
        v = expr(ctx, x);

        if (ctx->expr && ctx->expr->type == ET_BINOP &&
            ((ctx->expr->as.e_binop.op == OP_GT) ||
             (ctx->expr->as.e_binop.op == OP_LT) ||
             (ctx->expr->as.e_binop.op == OP_GTE) ||
             (ctx->expr->as.e_binop.op == OP_LTE) ||
             (ctx->expr->as.e_binop.op == OP_EQ) ||
             (ctx->expr->as.e_binop.op == OP_OR) ||
             (ctx->expr->as.e_binop.op == OP_AND))) {
            if (v) {
                SDL_SetRenderDrawColor(ctx->renderer, HEXCOLOR(0xffcf32b0));
                r.h = h; r.y = 0; r.x = px; r.w = 1;
                SDL_RenderFillRect(ctx->renderer, &r);
            }

            if (!isfinite(v)) {
                SDL_SetRenderDrawColor(ctx->renderer, HEXCOLOR(0xffb0a19f));
                r.h = h; r.y = 0; r.x = px; r.w = 1;
                SDL_RenderFillRect(ctx->renderer, &r);
            }

            SDL_SetRenderDrawColor(ctx->renderer, HEXCOLOR(0xff00ffff));
            SDL_RenderDrawPoint(ctx->renderer, px, world_to_screen_y(ctx, -expr_lhs(ctx, x)));
            SDL_SetRenderDrawColor(ctx->renderer, HEXCOLOR(0xffff00ff));
            SDL_RenderDrawPoint(ctx->renderer, px, world_to_screen_y(ctx, -expr_rhs(ctx, x)));
        } else {
            SDL_SetRenderDrawColor(ctx->renderer, HEXCOLOR(0xff00ffff));
            SDL_RenderDrawPoint(ctx->renderer, px, world_to_screen_y(ctx, -v));
        }
    }

    SDL_SetRenderDrawColor(ctx->renderer, HEXCOLOR(0xffffffff));
    for (i = -100; i < 100; ++i) {
        int x = world_to_screen_x(ctx, i);
        SDL_RenderDrawLine(ctx->renderer, x, zero + 3, x, zero - 3);
    }

    SDL_RenderDrawLine(ctx->renderer, 0, zero, w, zero);
    x = screen_to_world_x(ctx, ctx->cursor.x);
    render_text(ctx, ctx->cursor.x, ctx->cursor.y - ctx->text_size - ctx->window_size.y + h, "%lf, %lf", x, expr_lhs(ctx, x));
    SDL_RenderSetViewport(ctx->renderer, NULL);
}

float lerp(float a, float b, float t)
{
    return (b - a)*t + a;
}

void render_expr(struct context *ctx)
{
    SDL_Rect cursor;
    int text_w;
    int h = ctx->border.h;
    SDL_RenderSetViewport(ctx->renderer, &ctx->border);

    text_w = render_text(ctx, 0, h/2 - ctx->text_size/2, ctx->expr_cstr);

    SDL_SetRenderDrawColor(ctx->renderer, HEXCOLOR(0xffffffff));

    cursor.w = 3;
    cursor.h = ctx->text_size;

    cursor.x = lerp(0, text_w, (float)ctx->expr_cur_pos/strlen(ctx->expr_cstr));
    cursor.y = h/2 - ctx->text_size/2;
    SDL_RenderFillRect(ctx->renderer, &cursor);
}

void interpolate(struct context *ctx)
{
    const float k = 0.3;
    ctx->scale = fmaxf((ctx->target_scale - ctx->scale)*k + ctx->scale, 1e-2);
    ctx->pos.x = (ctx->target_pos.x - ctx->pos.x)*k + ctx->pos.x;
    ctx->pos.y = (ctx->target_pos.y - ctx->pos.y)*k + ctx->pos.y;
}

int init_ctx(struct context *ctx);
void deinit_ctx(struct context *ctx);
void handle_events(struct context *ctx);
void set_render_border(struct context *ctx, int x, int y, int w, int h);

int main(void)
{
    struct context ctx = {0};

    if (init_ctx(&ctx) < 0) {
        return 1;
    }

    while (!ctx.quit) {
        const int expr_height = 60;
        handle_events(&ctx);
        interpolate(&ctx);

        SDL_SetRenderDrawColor(ctx.renderer, HEXCOLOR(0xff181818));
        SDL_RenderClear(ctx.renderer);

        set_render_border(&ctx, 0, 0, ctx.window_size.x, expr_height);
        render_expr(&ctx);

        set_render_border(&ctx, 0, expr_height, ctx.window_size.x, ctx.window_size.y - expr_height);
        render(&ctx);

        SDL_RenderPresent(ctx.renderer);
    }

    deinit_ctx(&ctx);
    return 0;
}

void deinit_ctx(struct context *ctx)
{
    SDL_StopTextInput();
    TTF_CloseFont(ctx->font);
    TTF_Quit();

    SDL_DestroyRenderer(ctx->renderer);
    SDL_DestroyWindow(ctx->window);

    SDL_Quit();
}

int init_ctx(struct context *ctx)
{
    ctx->target_scale = ctx->scale = 6;
    ctx->window_size.x = 800;
    ctx->window_size.x = 600;

    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "ERROR: could not initialize SDL: %s\n",
                SDL_GetError());
        return -1;
    }

    if (TTF_Init() < 0) {
        fprintf(stderr, "ERROR: could not initialize TTF: %s\n",
                TTF_GetError());
        return -1;
    }

    ctx->text_size = 24;
    ctx->font = TTF_OpenFont("font.ttf", ctx->text_size);
    if (ctx->font == NULL) {
        fprintf(stderr, "ERROR: could not open font: %s\n",
                TTF_GetError());
        return -1;
    }

    ctx->window = SDL_CreateWindow("Graphing Calculator", SDL_WINDOWPOS_CENTERED,
                              SDL_WINDOWPOS_CENTERED, ctx->window_size.x,
                              ctx->window_size.y, SDL_WINDOW_RESIZABLE|SDL_WINDOW_OPENGL);
    if (ctx->window == NULL) {
        fprintf(stderr, "ERROR: could not create window: %s\n",
                SDL_GetError());
        return -1;
    }

    ctx->renderer = SDL_CreateRenderer(ctx->window, -1, SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);
    if (ctx->renderer == NULL) {
        fprintf(stderr, "ERROR: could not create renderer: %s\n",
                SDL_GetError());
        return -1;
    }

    ctx->texture = SDL_CreateTexture(ctx->renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING,
                                    ctx->window_size.x, ctx->window_size.y);
    SDL_SetTextureBlendMode(ctx->texture, SDL_BLENDMODE_BLEND);
    SDL_StartTextInput();

    ctx->expr_pool = new_expr_pool();
    add_function(&ctx->funcs, log_function());
    add_function(&ctx->funcs, function("sqrt", 1, a1(sqrt)));
    add_function(&ctx->funcs, function("sin", 1, a1(sin)));
    add_function(&ctx->funcs, function("cos", 1, a1(cos)));
    add_function(&ctx->funcs, function("tan", 1, a1(tan)));
    add_function(&ctx->funcs, function("mod", 2, a2(fmod)));

    return 0;
}

void on_window_event(struct context *ctx, SDL_Event *event)
{
    switch (event->window.event) {
    case SDL_WINDOWEVENT_RESIZED: {
        ctx->window_size.x = event->window.data1;
        ctx->window_size.y = event->window.data2;
        SDL_DestroyTexture(ctx->texture);
        ctx->texture = SDL_CreateTexture(ctx->renderer, SDL_PIXELFORMAT_RGBA8888,
                                         SDL_TEXTUREACCESS_STREAMING, ctx->window_size.x,
                                         ctx->window_size.y);
        SDL_SetTextureBlendMode(ctx->texture, SDL_BLENDMODE_BLEND);
    } break;
    }
}

void update_expr(struct context *ctx)
{
    ctx->expr_pool.pos = 0;
    ctx->expr = parse_expr_cstr(&ctx->expr_pool, ctx->expr_cstr);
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

void handle_keyboard(struct context *ctx, SDL_Event *event)
{
    switch (event->key.keysym.sym) {
    case SDLK_BACKSPACE: {
        ctx->expr_cur_pos -= !!ctx->expr_cur_pos;
        memmove(&ctx->expr_cstr[ctx->expr_cur_pos], &ctx->expr_cstr[ctx->expr_cur_pos+1], strlen(ctx->expr_cstr) - ctx->expr_cur_pos);
        update_expr(ctx);
    } break;
    case SDLK_LEFT: {
        ctx->expr_cur_pos -= !!ctx->expr_cur_pos;
    } break;
    case SDLK_RIGHT: {
        if ((size_t)ctx->expr_cur_pos >= strlen(ctx->expr_cstr)) break;
        ctx->expr_cur_pos++;
    } break;
    case SDLK_UP: {
        char *text = SDL_GetClipboardText();
        strncpy(ctx->expr_cstr, text, sizeof(ctx->expr_cstr));
        SDL_free(text);
    } break;
    case SDLK_DOWN: {
        printf("%s\n", ctx->expr_cstr);
    } break;
    case SDLK_RETURN: {
        print_expr(ctx->expr, 0);
    } break;
    }
}

void handle_text_input(struct context *ctx, SDL_Event *event)
{
    size_t i;
    for (i = 0; i < sizeof(event->text.text) && event->text.text[i]; ++i) {
        memmove(&ctx->expr_cstr[ctx->expr_cur_pos + 1], &ctx->expr_cstr[ctx->expr_cur_pos], strlen(ctx->expr_cstr) - ctx->expr_cur_pos);
        ctx->expr_cstr[ctx->expr_cur_pos++] = event->text.text[i];
    }
    update_expr(ctx);
}

void handle_events(struct context *ctx)
{
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_QUIT: ctx->quit = 1; break;
        case SDL_MOUSEWHEEL: {
            ctx->target_scale += event.wheel.y*-ctx->scale*0.1;
        } break;
        case SDL_MOUSEMOTION: {
            if (event.motion.state & SDL_MOUSEBUTTONDOWN) ctx->target_pos.x += event.motion.xrel*ctx->scale*0.001;
            if (event.motion.state & SDL_MOUSEBUTTONDOWN) ctx->target_pos.y += event.motion.yrel*ctx->scale*0.001;
            ctx->cursor.x = event.motion.x;
            ctx->cursor.y = event.motion.y;
        } break;
        case SDL_WINDOWEVENT: {
            on_window_event(ctx, &event);
        } break;
        case SDL_TEXTINPUT: handle_text_input(ctx, &event); break;
        case SDL_KEYDOWN: handle_keyboard(ctx, &event); break;
        }
    }
}

void set_render_border(struct context *ctx, int x, int y, int w, int h)
{
    ctx->border.x = x;
    ctx->border.y = y;
    ctx->border.w = w;
    ctx->border.h = h;
}
