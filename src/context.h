#ifndef CONTEXT_H_
#define CONTEXT_H_

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "expr.h"

struct context {
    GLFWwindow *window;
    int width, height;

    int blank_program;
    int text_program;
    FT_Library ft;
    FT_Face font;

    GLuint vao, vbo;
    GLuint text_tex;
    float text_size;

    Expr_Pool pool;
    Expr *expr;
    char expr_buffer[512];
    int buffer_pos;
};

struct context *init(void);
void fini(struct context *);
int load_font(struct context *, const char *path);
int put_text(struct context *, int x, int y, const char *text);
void render_expr(struct context *);

#endif
