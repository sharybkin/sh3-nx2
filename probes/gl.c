#include "../src/d3d8/gl.h"
#include "../src/runtime/rt.h"
#include "../src/runtime/nx2.h"

void probe_shader(void);
void probe_formats(void);
static void pixel(int x, int y, int red) {
    unsigned char rgba[4];
    glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    if (rgba[0] != (red ? 255 : 0) || rgba[1] || rgba[2] != (red ? 0 : 255))
        rt_fatal("pixel %d,%d = %u %u %u", x, y, rgba[0], rgba[1], rgba[2]);
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    probe_start("sdmc:/switch/sh3-gl.log");
    rt_log("SDL video");
    if (SDL_Init(SDL_INIT_VIDEO)) rt_fatal("SDL: %s", SDL_GetError());
    nx2_gl_attributes();
    rt_log("window");
    SDL_Window *w = SDL_CreateWindow("GL probe", 0, 0, SH3_DEFAULT_RES_W, SH3_DEFAULT_RES_H,
                                     SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
    if (!w) rt_fatal("window: %s", SDL_GetError());
    SDL_GLContext ctx = nx2_gl_open(w);
    rt_log("formats");
    probe_formats();
    nx2_gl_check("texture formats");
    rt_log("project GLSL 430");
    probe_shader();
    nx2_gl_check("shader");
    rt_log("depth stencil and first draw");
    GLuint fbo, tex[2], vao, vbo;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glGenTextures(2, tex);
    glBindTexture(GL_TEXTURE_2D, tex[0]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex[0], 0);
    glBindTexture(GL_TEXTURE_2D, tex[1]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH24_STENCIL8, 8, 8, 0, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, NULL);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, tex[1], 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) rt_fatal("incomplete FBO");
    glViewport(0, 0, 8, 8);
    glClipControl(GL_UPPER_LEFT, GL_ZERO_TO_ONE);
    glEnable(GL_DEPTH_CLAMP);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_STENCIL_TEST);
    glStencilFunc(GL_EQUAL, 7, 255);
    glClearColor(0, 0, 1, 1);
    glClearDepth(0.5);
    glClearStencil(7);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    const float vertices[][4] = {{0,0,.25,1}, {16,0,.25,1}, {0,4,.25,1}};
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof vertices, vertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 0, NULL);
    glEnableVertexAttribArray(0);
    glVertexAttrib4f(5, 1, 0, 0, 1);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    pixel(1, 1, 1);
    pixel(1, 6, 0);
    float z;
    glReadPixels(1, 1, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &z);
    if (!(z > .249f && z < .251f)) rt_fatal("depth %f", z);
    unsigned char stencil;
    glReadPixels(1, 1, 1, 1, GL_STENCIL_INDEX, GL_UNSIGNED_BYTE, &stencil);
    if (stencil != 7) rt_fatal("stencil %u", stencil);
    nx2_gl_check("readback");
    int width, height;
    SDL_GL_GetDrawableSize(w, &width, &height);
    if (width < 8 || height < 8) rt_fatal("drawable size");
    for (int i = 0; i < 3; i++) {
        rt_log("blit and swap %d", i+1);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glBlitFramebuffer(0, 0, 8, 8, 0, height, width, 0, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        pixel(width/8, height/8, 0);
        pixel(width/8, height*7/8, 1);
        SDL_GL_SwapWindow(w);
        nx2_gl_check("swap");
    }
    SDL_GL_DeleteContext(ctx);
    SDL_DestroyWindow(w);
    SDL_Quit();
    rt_log("PASS graphics");
    return 0;
}
