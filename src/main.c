#include <stdio.h>

#include "context.h"

#define HEXCOLOR(c)                   \
    (float)(((c) >> 8*0) & 0xff)/255, \
    (float)(((c) >> 8*1) & 0xff)/255, \
    (float)(((c) >> 8*2) & 0xff)/255, \
    (float)(((c) >> 8*3) & 0xff)/255

int main(void)
{
    struct context *ctx = init();
    if (load_font(ctx, "font.ttf") < 0) {
        fprintf(stderr, "ERROR: failed to load font\n");
        return 1;
    }

    double x = 0, y = 0;
    while (!glfwWindowShouldClose(ctx->window)) {
        glfwPollEvents();
        glClearColor(HEXCOLOR(0xff181818));
        glClear(GL_COLOR_BUFFER_BIT);

        glfwGetCursorPos(ctx->window, &x, &y);

        char buf[100];
        sprintf(buf, "%.2f %d", y, ctx->height);
        put_text(ctx, x, y, buf);

        glfwSwapBuffers(ctx->window);
    }

    fini(ctx);
    return 0;
}
