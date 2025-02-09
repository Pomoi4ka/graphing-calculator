#include "context.h"
#include <assert.h>

#define DO_LOG 1
#define DONT_LOG 0

static void img_copy(char *dst, int dw, int dh,
                     int dx, int dy,
                     char *src, int sw, int sh)
{
    assert(dx >= 0);
    assert(dy >= 0);
    for (int y = 0; y < sh; ++y) {
        if (dh < dy + y) break;
        for (int x = 0; x < sw; ++x) {
            assert(dw > dx + x);
            dst[(dy + y)*dw + x + dx] = src[sw*y + x];
        }
    }
}

int put_text(struct context *ctx, int x, int y, const char *text)
{
    const char *cstr;
    int iw = 0, ih;
    int px = 0;
    char *pixels;
    FT_GlyphSlot slot = ctx->font->glyph;
    y = ctx->height - y;

    for (cstr = text; *cstr; cstr++) {
        if (FT_Load_Char(ctx->font, *cstr, FT_LOAD_DEFAULT)) {
            fprintf(stderr, "Failed to load glyph: %c\n", *cstr);
            continue;
        }

        iw += slot->advance.x >> 6;
    }

    int dsc = ctx->font->size->metrics.descender >> 6;
    ih = (ctx->font->size->metrics.ascender - ctx->font->size->metrics.descender) >> 6;
    pixels = malloc(iw * ih * sizeof (*pixels));
    memset(pixels, 0, iw*ih);
    px = 0;

    for (cstr = text; *cstr; ++cstr) {
        if (FT_Load_Char(ctx->font, *cstr, FT_LOAD_RENDER)) {
            fprintf(stderr, "Failed to load glyph: %c\n", *cstr);
            continue;
        }

        img_copy(pixels, iw, ih,
                 px + slot->bitmap_left,
                 ih - slot->bitmap_top + dsc,
                 (char *) slot->bitmap.buffer,
                 slot->bitmap.width,
                 slot->bitmap.rows);

        px += slot->advance.x >> 6;
    }

    glBindTexture(GL_TEXTURE_2D, ctx->text_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, iw, ih, 0,
                 GL_RED, GL_UNSIGNED_BYTE, pixels);

    float w = iw*ctx->text_size, h = ih*ctx->text_size;
    y -= h;

    float vertices[6][4] = {
        { x,     y + h,    0.0, 0.0 },
        { x,     y,        0.0, 1.0 },
        { x + w, y,        1.0, 1.0 },
        { x,     y + h,    0.0, 0.0 },
        { x + w, y,        1.0, 1.0 },
        { x + w, y + h,    1.0, 0.0 }
    };

    for (int i = 0; i < 6; ++i) {
        vertices[i][0] = vertices[i][0]/ctx->width*2.f - 1.f;
        vertices[i][1] = vertices[i][1]/ctx->height*2.f - 1.f;
    }

    glUseProgram(ctx->text_program);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(ctx->vao);

    glBindTexture(GL_TEXTURE_2D, ctx->text_tex);

    glBindVertexArray(ctx->vao);
    glBindBuffer(GL_ARRAY_BUFFER, ctx->vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), NULL, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float), 0);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    glDrawArrays(GL_TRIANGLES, 0, 6);

    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);

    free(pixels);

    return iw;
}

int load_font(struct context *ctx, const char *path)
{
    if (ctx->font) FT_Done_Face(ctx->font);
    if (FT_New_Face(ctx->ft, path, 0, &ctx->font)) {
        return -1;
    }

    FT_Set_Pixel_Sizes(ctx->font, 0, 48);

    return 0;
}

static int check_shader_compile_status(int shader, int log)
{
    char buf[1024];
    int succ;

    glGetShaderiv(shader, GL_COMPILE_STATUS, &succ);
    if (succ) return 0;

    glGetShaderInfoLog(shader, sizeof buf, NULL, buf);
    if (log) fprintf(stderr, "ERROR: could not compile shaders: %s\n", buf);

    return -1;
}

static int check_program_link_status(int program, int log)
{
    char buf[1024];
    int succ;

    glGetProgramiv(program, GL_LINK_STATUS, &succ);
    if (succ) return 0;

    glGetProgramInfoLog(program, sizeof buf, NULL, buf);

    if (log) fprintf(stderr, "ERROR: could not link program: %s\n", buf);
    return -1;
}

static int compile_shader_sv(String_View vert_source, String_View frag_source)
{
    int vert, frag, program;

    vert = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vert, 1, &vert_source.data, (int *)&vert_source.count);
    glCompileShader(vert);

    if (check_shader_compile_status(vert, DO_LOG) < 0) {
        return -1;
    }

    frag = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(frag, 1, &frag_source.data, (int *)&frag_source.count);
    glCompileShader(frag);

    if (check_shader_compile_status(frag, DO_LOG) < 0) {
        return -1;
    }

    program = glCreateProgram();
    glAttachShader(program, vert);
    glAttachShader(program, frag);
    glLinkProgram(program);

    if (check_program_link_status(program, DO_LOG) < 0) {
        return -1;
    }

    glDeleteShader(vert);
    glDeleteShader(frag);

    return program;
}

static int compile_shader(const char *vert, const char *frag)
{
    return compile_shader_sv(sv_from_cstr(vert), sv_from_cstr(frag));
}

static int create_text_shader(struct context *ctx)
{
    const char *vert_shader =
        "#version 330 core\n"
        "layout (location = 0) in vec4 vertex;\n"
        "out vec2 TexCoords;\n"
        "void main() {\n"
        "    gl_Position = vec4(vertex.xy, 0.0, 1.0);\n"
        "    TexCoords = vertex.zw;\n"
        "}\n";

    const char *frag_shader =
        "#version 330 core\n"
        "in vec2 TexCoords;\n"
        "out vec4 color;\n"
        "uniform sampler2D text;\n"
        "uniform vec3 textColor;\n"
        "void main() {\n"
        "    vec4 sampled = vec4(1.0, 1.0, 1.0, texture(text, TexCoords).r);\n"
        "    color = vec4(textColor, 1.0) * sampled;\n"
        "}\n";

    ctx->text_program = compile_shader(vert_shader, frag_shader);

    return ctx->text_program;
}

static int create_blank_shader(struct context *ctx)
{
    const char *vert_shader =
        "#version 330 core\n"
        "layout (location = 0) in vec2 aPos;\n"
        "void main() {\n"
        "    gl_Position = vec4(aPos, 0.0, 1.0);\n"
        "}\n";

    const char *frag_shader =
        "#version 330 core\n"
        "out vec4 FragColor;\n"
        "void main() {\n"
        "    FragColor = vec4(1.0, 1.0, 1.0, 1.0);\n"
        "}\n";
    ctx->blank_program = compile_shader(vert_shader, frag_shader);
    return ctx->blank_program;
}

static int text_render_init(struct context *ctx)
{
    FT_Init_FreeType(&ctx->ft);

    if (create_text_shader(ctx) < 0) return -1;
    if (create_blank_shader(ctx) < 0) return -1;

    glUseProgram(ctx->text_program);
    glUniform3f(glGetUniformLocation(ctx->text_program, "textColor"), 1.f, 1.f, 1.f);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    glGenTextures(1, &ctx->text_tex);
    glBindTexture(GL_TEXTURE_2D, ctx->text_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    return 0;
}

static struct context *_ctx = NULL;

static void resize_callback(GLFWwindow *window, int width, int height)
{
    (void) window;
    glViewport(0, 0, width, height);
    _ctx->width = width;
    _ctx->height = height;
}

static void key_input(GLFWwindow *window, int key, int scancode, int action, int mods)
{
    (void) window;
    (void) scancode;
    (void) action;
    (void) mods;
    if (action == GLFW_RELEASE) return;
    switch (key) {
    case GLFW_KEY_BACKSPACE:
        if (!_ctx->buffer_pos) break;
        memmove(&_ctx->expr_buffer[_ctx->buffer_pos - 1],
                &_ctx->expr_buffer[_ctx->buffer_pos],
                strlen(_ctx->expr_buffer) - _ctx->buffer_pos + 1);
        _ctx->buffer_pos--;
        break;
    case GLFW_KEY_LEFT:
        if (_ctx->buffer_pos) _ctx->buffer_pos--;
        break;
    case GLFW_KEY_RIGHT:
        if (_ctx->buffer_pos < (int)strlen(_ctx->expr_buffer))
            _ctx->buffer_pos++;
        break;
    default: {}
    }
}

static void char_input(GLFWwindow *window, unsigned int codepoint)
{
    (void) window;
    memmove(&_ctx->expr_buffer[_ctx->buffer_pos + 1],
            &_ctx->expr_buffer[_ctx->buffer_pos],
            strlen(_ctx->expr_buffer) - _ctx->buffer_pos);
    _ctx->expr_buffer[_ctx->buffer_pos++] = codepoint;
}

struct context *init(void)
{
    if (_ctx != NULL) {
        fprintf(stderr, "Context already initialized\n");
        return NULL;
    }

    struct context *ctx = malloc(sizeof *ctx);
    memset(ctx, 0, sizeof *ctx);

    if (!glfwInit()) {
        return NULL;
    }

    ctx->width = 800;
    ctx->height = 600;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    ctx->window = glfwCreateWindow(ctx->width, ctx->height, "Graphing Calculator", NULL, NULL);
    if (ctx->window == NULL) {
        fprintf(stderr, "ERROR: could not create window\n");
        return NULL;
    }

    glfwMakeContextCurrent(ctx->window);

    if (glewInit()) {
        fprintf(stderr, "ERROR: Glew init failed\n");
        return NULL;
    }

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glGenVertexArrays(1, &ctx->vao);
    glGenBuffers(1, &ctx->vbo);
    glBindVertexArray(ctx->vao);
    glBindBuffer(GL_ARRAY_BUFFER, ctx->vbo);
    glEnableVertexAttribArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    if (text_render_init(ctx) < 0) return NULL;

    glViewport(0, 0, ctx->width, ctx->height);
    _ctx = ctx;
    glfwSetWindowSizeCallback(ctx->window, resize_callback);
    glfwSetCharCallback(ctx->window, char_input);
    glfwSetKeyCallback(ctx->window, key_input);
    ctx->text_size = 1.f;

    ctx->pool = new_expr_pool();

    return ctx;
}

void fini(struct context *ctx)
{
    free(ctx->pool.mem);

    FT_Done_Face(ctx->font);
    FT_Done_FreeType(ctx->ft);

    glDeleteVertexArrays(1, &ctx->vao);
    glDeleteBuffers(1, &ctx->vbo);
    glDeleteProgram(ctx->text_program);

    glfwDestroyWindow(ctx->window);
    glfwTerminate();
    free(ctx);
}

float lerp(float a, float b, float t);

void render_expr(struct context *ctx)
{
    int ox = 10, y = 10;
    int bl = strlen(ctx->expr_buffer);
    int text_width = put_text(ctx, ox, y, ctx->expr_buffer);
    int w = 3, h = 56*ctx->text_size;
    int x = lerp(0, text_width, (float) ctx->buffer_pos / (bl ? bl : 1))*ctx->text_size + ox;

    y = ctx->height - y;
    y -= h;

    float vertices[] = {
        // 0-1   3
        // |/   /|
        // 2   5-4
        x    , y,
        x + w, y,
        x    , y + h,
        x + w, y,
        x + w, y + h,
        x    , y + h,
    };

    for (int i = 0; i < 6; i++) {
        vertices[i*2 + 0] = vertices[i*2 + 0]/ctx->width*2.f - 1.f;
        vertices[i*2 + 1] = vertices[i*2 + 1]/ctx->height*2.f - 1.f;
    }

    glBindVertexArray(ctx->vao);
    glBindBuffer(GL_ARRAY_BUFFER, ctx->vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), NULL);
    glEnableVertexAttribArray(0);
    glUseProgram(ctx->blank_program);

    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}
