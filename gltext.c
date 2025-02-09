#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#define HEXCOLOR(x)                   \
    (float)(((x) >> 8*0) & 0xff)/255, \
    (float)(((x) >> 8*1) & 0xff)/255, \
    (float)(((x) >> 8*2) & 0xff)/255, \
    (float)(((x) >> 8*3) & 0xff)/255

void window_resize(GLFWwindow *window, int w, int h)
{
    (void) window;
    glViewport(0, 0, w, h);
}

void ckce(int shader)
{
    char buf[1024];
    int succ;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &succ);
    if (succ) return;

    glGetShaderInfoLog(shader, sizeof buf, NULL, buf);
    fprintf(stderr, "ERROR: could not compile shaders: %s\n", buf);
}

int load_shaders(void)
{
    int frag, vert, program;
    vert = glCreateShader(GL_VERTEX_SHADER);
    frag = glCreateShader(GL_FRAGMENT_SHADER);

    const char vert_source[] =
        "#version 330 core\n"
        "in vec2 position;"
        "in vec3 color;"
        "in vec2 Texcoord;"
        "out vec3 Color;\n"
        "out vec2 TexCoord;\n"
        "void main()\n"
        "{\n"
        "    Color = color;\n"
        "    gl_Position = vec4(position, 0.0, 1.0);\n"
        "    TexCoord = Texcoord;\n"
        "}\n";

    const char frag_source[] =
        "#version 330 core\n"
        "in vec3 Color;\n"
        "in vec2 TexCoord;\n"
        "out vec4 FragColor;\n"
        "uniform sampler2D text;\n"
        "void main()\n"
        "{\n"
        "    FragColor = texture(text, TexCoord);\n"
        "}\n";

    glShaderSource(vert, 1, (const char * const[]){vert_source}, NULL);
    glCompileShader(vert);
    glShaderSource(frag, 1, (const char * const[]){frag_source}, NULL);
    glCompileShader(frag);

    ckce(vert);
    ckce(frag);

    program = glCreateProgram();
    glAttachShader(program, vert);
    glAttachShader(program, frag);
    glLinkProgram(program);

    glDeleteShader(vert);
    glDeleteShader(frag);

    return program;
}

int main(void)
{
    GLuint texture;
    GLFWwindow *window;
    FT_Library lib;
    FT_Face face;
    int shader;

    if (FT_Init_FreeType(&lib)) {
        fprintf(stderr, "ft\n");
        return 1;
    }

    if (!glfwInit()) {
        fprintf(stderr, "glfw\n");
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);

    window = glfwCreateWindow(800, 600, "text", NULL, NULL);
    if (!window) {
        fprintf(stderr, "window\n");
        return 1;
    }

    if (FT_New_Face(lib, "font.ttf", 0, &face)) {
        fprintf(stderr, "ft face\n");
        return 1;
    }

    glfwMakeContextCurrent(window);

    if (glewInit()) {
        fprintf(stderr, "glew\n");
        return 1;
    }

    glfwSetWindowSizeCallback(window, window_resize);

    glViewport(0, 0, 800, 600);

    glGenTextures(1, &texture);
    shader = load_shaders();

    FT_Set_Char_Size(face, 0, 16*64, 300, 300);

    if (FT_Load_Glyph(face, FT_Get_Char_Index(face, 'f'), FT_LOAD_RENDER|FT_LOAD_TARGET_LCD)) {
        fprintf(stderr, "Glyph error\n");
        return 1;
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(texture, GL_TEXTURE_2D);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2, 2, 0, GL_FLOAT, GL_UNSIGNED_BYTE,
                 (float[]) {
                     1.f, 0.f,
                     0.f, 1.f
                 });
    glGenerateMipmap(GL_TEXTURE_2D);

   glUniform1i(glGetUniformLocation(shader, "text"), 0);

    while (!glfwWindowShouldClose(window)) {
        glClearColor(HEXCOLOR(0xff181818));
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(shader);

        glBindTexture(texture, GL_TEXTURE_2D);
        glBegin(GL_TRIANGLES);
        glVertex2f(1.0f, 1.0f);
        glVertex2f(1.0f, -1.0f);
        glVertex2f(-1.0f, -1.0f);
        glVertex2f(-1.0f, -1.0f);
        glVertex2f(-1.0f, 1.0f);
        glVertex2f(1.0f, 1.0f);
        glEnd();

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    return 0;
}
