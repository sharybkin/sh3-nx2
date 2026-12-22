#include "../d3d8/gl.h"
#include "../runtime/rt.h"
#include "../runtime/nx2.h"
#include "../runtime/guest_bounds.h"

static GLenum (APIENTRY *get_error)(void);

void nx2_gl_check(const char *stage) {
    GLenum error = get_error();
    if (error != GL_NO_ERROR) rt_fatal("GL %s: %x", stage, error);
}

void nx2_gl_attributes(void) {
    if (SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4) ||
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3) ||
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE))
        rt_fatal("GL attributes: %s", SDL_GetError());
}

SDL_GLContext nx2_gl_open(SDL_Window *w) {
    rt_log("SDL desktop GL 4.3 core context");
    SDL_GLContext ctx = SDL_GL_CreateContext(w);
    if (!ctx) rt_fatal("GL context: %s", SDL_GetError());
    int width, height, drawable_w, drawable_h;
    SDL_GetWindowSize(w, &width, &height);
    SDL_GL_GetDrawableSize(w, &drawable_w, &drawable_h);
    rt_log("SDL window=%dx%d drawable=%dx%d", width, height, drawable_w, drawable_h);
    get_error = (__typeof__(get_error))SDL_GL_GetProcAddress("glGetError");
    if (!get_error) rt_fatal("missing glGetError");
    gl_load();
    GLint major = 0, minor = 0, profile = 0, n = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &profile);
    glGetIntegerv(GL_NUM_EXTENSIONS, &n);
    rt_log("GL %s / %s / %s GLSL %s profile=%x extensions=%d", glGetString(GL_VENDOR),
           glGetString(GL_RENDERER), glGetString(GL_VERSION), glGetString(GL_SHADING_LANGUAGE_VERSION), profile, n);
    bool clip = false;
    for (GLint i = 0; i < n; i++) {
        const char *name = (const char *)glGetStringi(GL_EXTENSIONS, i);
        if (!name) rt_fatal("missing GL extension %d", i);
#ifdef SH3_PROBE
        rt_log("extension %s", name);
#endif
        if (!strcmp(name, "GL_ARB_clip_control")) clip = true;
    }
    nx2_gl_check("capabilities");
    if (!guest_gl(major, minor, clip, profile & GL_CONTEXT_CORE_PROFILE_BIT))
        rt_fatal("requires desktop GL 4.5 or 4.3 with ARB_clip_control");
    if (SDL_GL_SetSwapInterval(1)) rt_log("vsync: %s", SDL_GetError());
    return ctx;
}
