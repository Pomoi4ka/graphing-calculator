#include <stdio.h>

#include "context.h"
#include "expr.h"

#define HEXCOLOR(c)                   \
    (float)(((c) >> 8*0) & 0xff)/255, \
    (float)(((c) >> 8*1) & 0xff)/255, \
    (float)(((c) >> 8*2) & 0xff)/255, \
    (float)(((c) >> 8*3) & 0xff)/255

float lerp(float a, float b, float t)
{
    return (b - a)*t + a;
}

int main(void)
{
    struct context *ctx = init();
    if (load_font(ctx, "font.ttf") < 0) {
        fprintf(stderr, "ERROR: failed to load font\n");
        return 1;
    }

    while (!glfwWindowShouldClose(ctx->window)) {
        glfwPollEvents();
        glClearColor(HEXCOLOR(0xff181818));
        glClear(GL_COLOR_BUFFER_BIT);
        ctx->text_size = 0.7;

        render_expr(ctx);

        glfwSwapBuffers(ctx->window);
    }

    fini(ctx);
    return 0;
}
