#define _POSIX_C_SOURCE 200112L

#include <stdio.h>
#include <math.h>
#include <stdarg.h>

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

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
};

#define MIN(x, y) ((x) < (y) ? (x) : (y))

void render_text(struct context *ctx, int x, int y, const char *fmt, ...)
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
}

double expr(double x)
{
    return pow(5.0, pow(log(pow(2.0-x, 2.0))/log(3.0), 2.0)) * (1.0/125.0) - pow(5.0, log(x - 2.0)/log(3.0));
}

void render(struct context *ctx)
{
    const int w = ctx->border.w;
    const int h = ctx->border.h;

    const vec2d pos = ctx->pos;

    const double width = ctx->scale;
    const double y = (ctx->pos.y/width)/2*w;
    double x;
    int px = 0, i;

    ctx->text_fg = 0xffffffff;
    SDL_RenderSetViewport(ctx->renderer, &ctx->border);

    for (; px < w; px += 1) {
        double v;
        x = (((double)px/w)*2 - 1)*width - pos.x;
        v = expr(x);

         if (v >= 0) {
             SDL_Rect r;
             SDL_SetRenderDrawColor(ctx->renderer, HEXCOLOR(0xffcf32b0));
             r.h = h;
             r.y = 0;
             r.x = px;
             r.w = 1;
             SDL_RenderFillRect(ctx->renderer, &r);
         }

         if (!isfinite(v)) {
             SDL_Rect r;
             SDL_SetRenderDrawColor(ctx->renderer, HEXCOLOR(0xffb0a19f));
             r.h = h;
             r.y = 0;
             r.x = px;
             r.w = 1;
             SDL_RenderFillRect(ctx->renderer, &r);
         }
         SDL_SetRenderDrawColor(ctx->renderer, HEXCOLOR(0xff00ffff));
         SDL_RenderDrawPoint(ctx->renderer, px, ((-v/width) + 1)/2*h + y);
    }

    SDL_SetRenderDrawColor(ctx->renderer, HEXCOLOR(0xffffffff));
    for (i = -100; i < 100; ++i) {
        int x = ((((double)i + pos.x)/width) + 1)/2*w;
        SDL_RenderDrawLine(ctx->renderer, x, h/2 - 3 + y, x, h/2 + 3 + y);
    }

    SDL_RenderDrawLine(ctx->renderer, 0, h/2 + y, w, h/2 + y);
    x = (((double)ctx->cursor.x/w)*2 - 1)*width - pos.x;
    render_text(ctx, ctx->cursor.x, ctx->cursor.y - ctx->text_size - ctx->window_size.y + h, "%lf, %lf", x, expr(x));
    SDL_RenderSetViewport(ctx->renderer, NULL);
}

void render_expr(struct context *ctx)
{
    int w = ctx->border.w;
    int h = ctx->border.h;
    SDL_RenderSetViewport(ctx->renderer, &ctx->border);

    render_text(ctx, 0, h/2 - 12, "*Expr*");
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
