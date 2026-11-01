/*
 * pc/src/pc_gpu3d_gl.c -- the gl producer: selector, context and renderer
 * (PERF_3D.md 5.1, 5.2's Linux half, and 5.3's frame loop).
 *
 * THE CONTEXT IS OFFSCREEN, IN THIS PROCESS, AND REACHED AT RUN TIME: EGL
 * through dlopen and dlsym, WGL through LoadLibrary and GetProcAddress,
 * never a link-time import either way, so a machine with no GL runs
 * exactly the binary it always ran and the refusal is a printed line
 * instead of a loader error (the winmm lesson). Mesa's surfaceless
 * platform is asked for first, because the producer needs no window and no
 * display server; a plain default display is the fallback, and a pbuffer
 * stands in where surfaceless MakeCurrent is refused. Windows has no
 * surfaceless anything, so it gets a window that is never shown.
 *
 * THE CONTEXT PATH SERVES THREE HOSTS. On a glibc desktop the stack is
 * loaded into its own link namespace (see below); on Android it is loaded
 * flat, because the app build exports one symbol and so has nothing to
 * interpose with; on Windows there is no interposition to be had at all,
 * a PE binds every call at link time, so the loader is the plain one.
 * Everything after the context is the same code on all three -- the
 * renderer was aimed at GLES from the start, which is why the second host
 * cost a soname and two loader calls, and the third a calling convention
 * and a version line, rather than a port. The context is GLES3, or the
 * desktop 3.3 that is the same feature set under another name: the final
 * pass reads the depth plane as a texture and the main pass writes the
 * polygon ID beside the picture.
 *
 * THE RENDERER IS THE 3DS PILOT'S SETTLED ANSWERS, RE-AIMED AT GLES
 * (3ds/src/3ds_pica3d.c and 3ds_pica3d_gpu.c are the derivations; each
 * rule below names its own). The geometry engine has already done the
 * matrices, the lighting, the clipping and the viewport transform, so a
 * vertex goes out as (ndc*w, z, w): the GPU divides by w, recovers the
 * screen position the DS computed, and interpolates every attribute
 * against the same w the DS used. What the pilot could only prove on its
 * own console does NOT carry -- PICA orientation, tiling, command-buffer
 * ceilings are that hardware's -- and the referee here is the desktop's
 * own --gpu3d-diff instrument (5.4), which judges every frame this file
 * draws against the software oracle in this same process.
 *
 * A FRAME THIS RENDERER CANNOT DRAW HONESTLY IS REFUSED, PER FRAME, and
 * the software rasterizer draws it instead -- the 3DS's own pattern.
 * Refused: shadow polygons (stencil semantics the DS ties to polygon
 * IDs), a shading mode other than modulation (the survey found none in
 * 6.8 M polygons, so the other three would be dead code nobody measured),
 * the clear image (slot-2 bitmap clears), mixed depth modes in one frame (one
 * depth test per frame, the 3DS rule), a texture past the converter's
 * ceiling, and vertex overflow. Each refusal is counted and reported at
 * exit, so a run that quietly fell back to soft says so in numbers. A
 * fogged frame was refused too, on the belief that this game never fogs;
 * Snowpoint fogs nearly every frame (2026-10-03), so the final pass draws the
 * DS's fog now (gl_post_up) and the "fog" count stays at zero.
 *
 * WHAT IS KNOWINGLY NOT DRAWN, so the diff's report reads honestly: the
 * DS's anti-aliasing (a second colour buffer no GL fixed function
 * reaches; the edge pixels it blends are filled here, solid, by the
 * outline lines), and edge marking's blend against the pixel UNDER the
 * edge (it blends into the pixel's own colour). The 3DS's claim classes
 * stand: exact where no GPU arithmetic, bounded where blended, reported
 * where rasterized. Those diffs land in the instrument's blend and
 * raster classes.
 */

/* A SEPARATE LINK NAMESPACE, and it is load-bearing: this binary defines
 * the DS SDK's own time() and exports it (ELF interposition -- the
 * override of libc's time() has to be dynamic to win, so it is visible to
 * every flat-loaded library). Measured twice on the first probes: Mesa's
 * init called time(), reached the DWC stack's, and died on
 * OS_IsTickAvailable -- and RTLD_DEEPBIND was NOT enough, because Mesa
 * dlopens its gallium driver internally, flat, where deep binding on
 * libEGL does not reach. dlmopen(LM_ID_NEWLM) loads the whole GL stack
 * where the executable's symbols do not exist, and Mesa's internal loads
 * stay in the caller's namespace, so the driver is isolated too. The
 * price is a second libc in that namespace whose errno and FILE* are not
 * ours ([[static-dlopen-loads-a-second-libc]] is the ledger entry) --
 * nothing of libc crosses this seam, only GL entry points. */
#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pc_bench.h"
#include "pc_gpu3d.h"
#include "pc_gpu3d_gl.h"
#include "pc_gpu3d_gl_tex.h"

static int GlActive;

/* Why the run is not on gl, said once at exit beside how often each frame
 * path ran -- a spike whose fallback is silent is a benchmark measuring
 * the wrong producer. */
static unsigned long long GlFrames, GlPolys;
static unsigned long long GlRefused[8];
/*
 * AND WHERE A FRAME OF IT GOES, split three ways under --bench, because
 * "the producer is slow" is not a finding and "the readback is the frame"
 * is: the same split on the handheld is what found the 21 ms read that
 * keep mode exists to remove (ANDROID.md). Draw is the submission, pack
 * is the pass that folds eight bits back down to the DS's six, read is
 * glReadPixels alone. Each is two clock reads a frame and only when the
 * instrument is armed.
 */
static unsigned long long GlNsDraw, GlNsRead, GlNsPack;
static const char *const kRefusedName[8] = {
    "shadow", "shading", "fog", "clear-image", "mixed-depth", "texture",
    "room", "gl-error"
};
enum {
    REF_SHADOW = 0, REF_SHADING, REF_FOG, REF_CLEARIMG, REF_MIXED,
    REF_TEXTURE, REF_ROOM, REF_GLERR
};

int pc_gpu3d_gl_active(void)
{
    return GlActive;
}

/*
 * BACKGROUND (pc_gpu3d_gl.h). Written by the app's thread, read once a frame
 * by the one that renders, and nothing else rides on it -- no other memory is
 * published through it -- so a relaxed atomic is the whole of the contract:
 * the frame after the store sees it, which is all "skip the GPU's work while
 * nobody can see it" needs. Defined outside the host gate so every build
 * links the call the app makes.
 */
static int GlBackground;

void pc_gpu3d_gl_set_background(int on)
{
    __atomic_store_n(&GlBackground, on ? 1 : 0, __ATOMIC_RELAXED);
}

#if defined(__linux__) || defined(_WIN32)
#if defined(_WIN32)
/*
 * WHAT WINDOWS OPENS, AND WHY NONE OF IT IS AN IMPORT. opengl32, gdi32 and
 * user32 are all reached with LoadLibrary and GetProcAddress, for the same
 * reason the other host reaches EGL with dlopen: an exe that IMPORTS a
 * graphics library is an exe whose loader runs that library's initialiser
 * before main(), and one extra load-time DLL was once enough to leave an
 * allocation in the low 64 MB this port maps DS memory into (the winmm
 * lesson, written down in pc_win_clock.c). By the time any of this runs the
 * guest map is already claimed -- armrec_mem_init() is 150 lines earlier in
 * pc_main.c -- so the driver's own DLLs, which are large and arrive at
 * wglCreateContext, have nowhere dangerous to land.
 */
#include <windows.h>
#else
#include <dlfcn.h>
#include <pthread.h>
#endif
#include <math.h>

#if !defined(_WIN32)
/*
 * WHAT THE GL STACK IS CALLED, which is the whole of the difference between
 * a glibc host and bionic: Android carries no soname version on either
 * library, and has neither dlmopen nor dlinfo to load them with.
 */
#if defined(__ANDROID__)
#define GL_EGL_SONAME  "libEGL.so"
#define GL_GLES_SONAME "libGLESv2.so"
#else
#define GL_EGL_SONAME  "libEGL.so.1"
#define GL_GLES_SONAME "libGLESv2.so.2"
#endif
#endif

/*
 * THE CALLING CONVENTION IS PART OF THE TYPE ON WIN32, and getting it wrong
 * is not a warning: every GL entry point there is __stdcall, so the callee
 * pops the arguments, and a call through a cdecl pointer pops them a second
 * time and walks off the stack a few frames later. One macro on every
 * pointer below is the whole of it, and it is empty on every other host.
 */
#if defined(_WIN32)
#define GLCALL WINAPI
#else
#define GLCALL
#endif

/*
 * AND THE SHADING LANGUAGE HAS TWO SPELLINGS OF THE SAME LANGUAGE. Every
 * shader here is GLSL ES 3.00, because the renderer was aimed at GLES from
 * the start; desktop GL's 3.30 is that language with a different version
 * line, down to accepting the ES precision statements and qualifiers, which
 * it carries for exactly this purpose (GLSL 3.30, 4.5.2 and 4.5.3: "added
 * for code portability with OpenGL ES"). So the version line is the only
 * thing that moves and a shader stays one source for both hosts.
 */
#if defined(_WIN32)
#define GLSL_VERSION "#version 330 core\n"
#else
#define GLSL_VERSION "#version 300 es\n"
#endif

typedef void *EGLDisplay, *EGLConfig, *EGLContext, *EGLSurface;
typedef int EGLint;
typedef unsigned EGLBoolean, EGLenum;

#define EGL_PLATFORM_SURFACELESS_MESA 0x31DD
#define EGL_OPENGL_ES_API             0x30A0
#define EGL_OPENGL_ES2_BIT            0x0004
#define EGL_OPENGL_ES3_BIT            0x0040
#define EGL_RENDERABLE_TYPE           0x3040
#define EGL_SURFACE_TYPE              0x3033
#define EGL_PBUFFER_BIT               0x0001
#define EGL_WIDTH                     0x3057
#define EGL_HEIGHT                    0x3056
#define EGL_NONE                      0x3038
#define EGL_CONTEXT_CLIENT_VERSION    0x3098

/*
 * The corner of the GLES2 ABI this file touches, spelled locally: the
 * build machine has the runtime libraries, not the headers, and vendoring
 * a header for this many names would be more surface than this. All cdecl
 * on this ABI. Numbers are the GLES2 core's own.
 */
#define GL_RENDERER                   0x1F01
#define GL_VERSION                    0x1F02
#define GL_EXTENSIONS                 0x1F03
#define GL_COLOR_BUFFER_BIT           0x4000
#define GL_DEPTH_BUFFER_BIT           0x0100
#define GL_STENCIL_BUFFER_BIT         0x0400
#define GL_TEXTURE_2D                 0x0DE1
#define GL_RGBA                       0x1908
#define GL_UNSIGNED_BYTE              0x1401
#define GL_FLOAT                      0x1406
#define GL_TRIANGLES                  0x0004
#define GL_TEXTURE0                   0x84C0
#define GL_TEXTURE_MIN_FILTER         0x2801
#define GL_TEXTURE_MAG_FILTER         0x2800
#define GL_TEXTURE_WRAP_S             0x2802
#define GL_TEXTURE_WRAP_T             0x2803
#define GL_NEAREST                    0x2600
#define GL_CLAMP_TO_EDGE              0x812F
#define GL_PACK_ROW_LENGTH            0x0D02
#define GL_ARRAY_BUFFER               0x8892
#define GL_STREAM_DRAW                0x88E0
#define GL_PIXEL_PACK_BUFFER          0x88EB
#define GL_STREAM_READ                0x88E1
#define GL_MAP_READ_BIT               0x0001
#define GL_REPEAT                     0x2901
#define GL_MIRRORED_REPEAT            0x8370
#define GL_FRAMEBUFFER                0x8D40
#define GL_READ_FRAMEBUFFER           0x8CA8
#define GL_DRAW_FRAMEBUFFER           0x8CA9
#define GL_RENDERBUFFER               0x8D41
#define GL_COLOR_ATTACHMENT0          0x8CE0
#define GL_DEPTH_ATTACHMENT           0x8D00
#define GL_STENCIL_ATTACHMENT         0x8D20
#define GL_FRAMEBUFFER_COMPLETE       0x8CD5
#define GL_DEPTH24_STENCIL8_OES       0x88F0
#define GL_DEPTH_COMPONENT16          0x81A5
#define GL_DEPTH_COMPONENT24          0x81A6
#define GL_LINEAR                     0x2601
#define GL_LINEAR_MIPMAP_LINEAR       0x2703
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#define GL_LEQUAL                     0x0203
#define GL_TEXTURE_COMPARE_MODE       0x884C
#define GL_TEXTURE_COMPARE_FUNC       0x884D
#define GL_COMPARE_REF_TO_TEXTURE     0x884E
#define GL_DEPTH_COMPONENT            0x1902
#define GL_TEXTURE1                   0x84C1
#define GL_STENCIL_INDEX8             0x8D48
#define GL_DEPTH_TEST                 0x0B71
#define GL_STENCIL_TEST               0x0B90
#define GL_BLEND                      0x0BE2
#define GL_DITHER                     0x0BD0
#define GL_CULL_FACE                  0x0B44
#define GL_SCISSOR_TEST               0x0C11
#define GL_LESS                       0x0201
#define GL_EQUAL                      0x0202
#define GL_GREATER                    0x0204
#define GL_NOTEQUAL                   0x0205
#define GL_ALWAYS                     0x0207
#define GL_KEEP                       0x1E00
#define GL_REPLACE                    0x1E01
#define GL_INCR                       0x1E02
#define GL_ZERO                       0
#define GL_ONE                        1
#define GL_SRC_ALPHA                  0x0302
#define GL_ONE_MINUS_SRC_ALPHA        0x0303
#define GL_CONSTANT_ALPHA             0x8003
#define GL_ONE_MINUS_CONSTANT_ALPHA   0x8004
#define GL_FUNC_ADD                   0x8006
#define GL_MAX_EXT                    0x8008
#define GL_VERTEX_SHADER              0x8B31
#define GL_FRAGMENT_SHADER            0x8B30
#define GL_COMPILE_STATUS             0x8B81
#define GL_LINK_STATUS                0x8B82
#define GL_NO_ERROR                   0
/* GLES3, for the keep check's integer textures and its quad. */
#define GL_TRIANGLE_STRIP             0x0005
#define GL_UNSIGNED_INT               0x1405
#define GL_RGBA8UI                    0x8D7C
#define GL_RGBA32UI                   0x8D70
#define GL_RGBA_INTEGER               0x8D99
#define GL_R8UI                       0x8232
#define GL_R32UI                      0x8236
#define GL_COLOR                      0x1800
#define GL_NONE                       0
#define GL_RED                        0x1903
#define GL_R8                         0x8229
#define GL_COLOR_ATTACHMENT1          0x8CE1
#define GL_DEPTH_STENCIL_ATTACHMENT   0x821A
#define GL_DEPTH_STENCIL              0x84F9
#define GL_UNSIGNED_INT_24_8          0x84FA
#define GL_RED_INTEGER                0x8D94

/* The image and sync extensions keep mode rides (EGL_KHR_image_base,
 * EGL_KHR_gl_texture_2D_image, EGL_KHR_fence_sync, EGL_KHR_wait_sync),
 * spelled locally for the same reason as the core above. */
typedef void *EGLImageKHR, *EGLSyncKHR;
#define EGL_EXTENSIONS                0x3055
#define EGL_GL_TEXTURE_2D_KHR         0x30B1
#define EGL_GL_TEXTURE_LEVEL_KHR      0x30BC
#define EGL_SYNC_FENCE_KHR            0x30F9

static EGLDisplay (*p_eglGetPlatformDisplayEXT)(EGLenum, void *,
                                                const EGLint *);
static EGLDisplay (*p_eglGetDisplay)(void *);
static EGLBoolean (*p_eglInitialize)(EGLDisplay, EGLint *, EGLint *);
static EGLBoolean (*p_eglBindAPI)(EGLenum);
static EGLBoolean (*p_eglChooseConfig)(EGLDisplay, const EGLint *,
                                       EGLConfig *, EGLint, EGLint *);
static EGLContext (*p_eglCreateContext)(EGLDisplay, EGLConfig, EGLContext,
                                        const EGLint *);
static EGLSurface (*p_eglCreatePbufferSurface)(EGLDisplay, EGLConfig,
                                               const EGLint *);
static EGLBoolean (*p_eglMakeCurrent)(EGLDisplay, EGLSurface, EGLSurface,
                                      EGLContext);
static EGLBoolean (*p_eglTerminate)(EGLDisplay);
static void *(*p_eglGetProcAddress)(const char *);
static const char *(*p_eglQueryString)(EGLDisplay, EGLint);
static EGLImageKHR (*p_eglCreateImageKHR)(EGLDisplay, EGLContext, EGLenum,
                                          void *, const EGLint *);
static EGLBoolean (*p_eglDestroyImageKHR)(EGLDisplay, EGLImageKHR);
static EGLSyncKHR (*p_eglCreateSyncKHR)(EGLDisplay, EGLenum, const EGLint *);
static EGLBoolean (*p_eglDestroySyncKHR)(EGLDisplay, EGLSyncKHR);
static EGLint (*p_eglWaitSyncKHR)(EGLDisplay, EGLSyncKHR, EGLint);

static const unsigned char *(GLCALL *p_glGetString)(unsigned);
static unsigned (GLCALL *p_glGetError)(void);
static void (GLCALL *p_glEnable)(unsigned);
static void (GLCALL *p_glDisable)(unsigned);
static void (GLCALL *p_glViewport)(int, int, int, int);
static void (GLCALL *p_glClearColor)(float, float, float, float);
static void (GLCALL *p_glClearDepthf)(float);
static void (GLCALL *p_glClearStencil)(int);
static void (GLCALL *p_glClear)(unsigned);
static void (GLCALL *p_glDepthFunc)(unsigned);
static void (GLCALL *p_glDepthMask)(unsigned char);
static void (GLCALL *p_glBlendFuncSeparate)(unsigned, unsigned, unsigned,
                                            unsigned);
static void (GLCALL *p_glBlendEquationSeparate)(unsigned, unsigned);
static void (GLCALL *p_glStencilFunc)(unsigned, int, unsigned);
static void (GLCALL *p_glStencilOp)(unsigned, unsigned, unsigned);
static void (GLCALL *p_glColorMask)(unsigned char, unsigned char,
                                    unsigned char, unsigned char);
static void (GLCALL *p_glBlendColor)(float, float, float, float);
static void (GLCALL *p_glUniform2f)(int, float, float);
static void (GLCALL *p_glUniform4f)(int, float, float, float, float);
static unsigned (GLCALL *p_glCreateShader)(unsigned);
static void (GLCALL *p_glShaderSource)(unsigned, int, const char *const *,
                                       const int *);
static void (GLCALL *p_glCompileShader)(unsigned);
static void (GLCALL *p_glGetShaderiv)(unsigned, unsigned, int *);
static void (GLCALL *p_glGetShaderInfoLog)(unsigned, int, int *, char *);
static unsigned (GLCALL *p_glCreateProgram)(void);
static void (GLCALL *p_glAttachShader)(unsigned, unsigned);
static void (GLCALL *p_glBindAttribLocation)(unsigned, unsigned, const char *);
static void (GLCALL *p_glLinkProgram)(unsigned);
static void (GLCALL *p_glGetProgramiv)(unsigned, unsigned, int *);
static void (GLCALL *p_glGetProgramInfoLog)(unsigned, int, int *, char *);
static void (GLCALL *p_glUseProgram)(unsigned);
static int (GLCALL *p_glGetUniformLocation)(unsigned, const char *);
static void (GLCALL *p_glUniform1i)(int, int);
static void (GLCALL *p_glVertexAttribPointer)(unsigned, int, unsigned,
                                              unsigned char, int,
                                              const void *);
static void (GLCALL *p_glEnableVertexAttribArray)(unsigned);
static void (GLCALL *p_glDrawArrays)(unsigned, int, int);
static void (GLCALL *p_glGenTextures)(int, unsigned *);
static void (GLCALL *p_glBindTexture)(unsigned, unsigned);
static void (GLCALL *p_glActiveTexture)(unsigned);
static void (GLCALL *p_glTexImage2D)(unsigned, int, int, int, int, int,
                                     unsigned, unsigned, const void *);
static void (GLCALL *p_glTexParameteri)(unsigned, unsigned, int);
static void (GLCALL *p_glPixelStorei)(unsigned, int);
static void (GLCALL *p_glGenBuffers)(int, unsigned *);
static void (GLCALL *p_glBindBuffer)(unsigned, unsigned);
static void (GLCALL *p_glBufferData)(unsigned, long, const void *,
                                     unsigned);
static void *(GLCALL *p_glMapBufferRange)(unsigned, long, long, unsigned);
static unsigned char (GLCALL *p_glUnmapBuffer)(unsigned);
static void (GLCALL *p_glGenFramebuffers)(int, unsigned *);
static void (GLCALL *p_glBindFramebuffer)(unsigned, unsigned);
static void (GLCALL *p_glFramebufferTexture2D)(unsigned, unsigned, unsigned,
                                               unsigned, int);
static void (GLCALL *p_glGenRenderbuffers)(int, unsigned *);
static void (GLCALL *p_glBindRenderbuffer)(unsigned, unsigned);
static void (GLCALL *p_glRenderbufferStorage)(unsigned, unsigned, int, int);
static void (GLCALL *p_glFramebufferRenderbuffer)(unsigned, unsigned, unsigned,
                                                  unsigned);
static unsigned (GLCALL *p_glCheckFramebufferStatus)(unsigned);
static void (GLCALL *p_glReadPixels)(int, int, int, int, unsigned, unsigned,
                                     void *);
static void (GLCALL *p_glFlush)(void);
static void (GLCALL *p_glDrawBuffers)(int, const unsigned *);
static void (GLCALL *p_glClearBufferfv)(unsigned, int, const float *);
static void (GLCALL *p_glUniform1f)(int, float);
static void (GLCALL *p_glUniform3fv)(int, int, const float *);
static void (GLCALL *p_glUniform4fv)(int, int, const float *);
static void (GLCALL *p_glUniform1iv)(int, int, const int *);
static void (GLCALL *p_glBlitFramebuffer)(int, int, int, int, int, int, int,
                                          int, unsigned, unsigned);
static void (GLCALL *p_glDisableVertexAttribArray)(unsigned);
static void (GLCALL *p_glUniform1ui)(int, unsigned);  /* GLES3; the check */
static void (GLCALL *p_glUniformMatrix4fv)(int, int, unsigned char,
                                           const float *);
/*
 * A TILED GPU WRITES EVERY PLANE BACK unless it is told the plane is done
 * with: the phone's GPU draws the frame a tile at a time in on-chip memory
 * and, at the end of the pass, stores each attachment out to its texture --
 * depth and stencil included, though nothing reads this frame's depth after
 * the frame. glInvalidateFramebuffer is that telling. Core in GLES 3.0 and in
 * desktop GL 4.3; optional here, NULL on a desktop GL older than that, and a
 * NULL is only a frame that stores what it did not need to.
 */
static void (GLCALL *p_glInvalidateFramebuffer)(unsigned, int,
                                                const unsigned *);

/* The kept context: brought up once at selection, current on the main
 * thread -- render_frame_now() runs there -- for the rest of the run. */
static void *GlLibEgl, *GlLibGles;
static EGLDisplay GlDpy;
static EGLContext GlCtx;
static EGLSurface GlSurf;
static int GlHaveMaxBlend;

/* The renderer's own objects, sized at the first frame -- the render grid
 * (scale and wide width) is fixed before guest code runs but after the
 * producer is selected. */
static int RndW, RndH;
static unsigned Fbo, FboTex, PostFbo;
/* The landing's own pass and target: see gl_pack_up(). */
static unsigned PackFbo, PackTex, PackProg;
/*
 * THE FRAME'S VERTICES GO TO THE GPU ONCE, and that is not a detail: the
 * lit program reads TEN attributes out of a 128-byte vertex, and with
 * client-side arrays a desktop driver re-reads and re-copies the range
 * every single glDrawArrays -- a town's frame is a few hundred of those.
 * It costs the same at every internal resolution, which is the tell that
 * it is the driver's copying and not the drawing: 1.07 ms a frame at 1x
 * and at 4x alike on a GTX 1050 Ti. One buffer, one upload a frame,
 * offsets instead of pointers.
 *
 * The full-screen quads (the final pass, the pack, the keep-mode combine
 * check) and the shadow pass's casters stay client-side; each is one draw
 * a frame and a buffer for them would be ceremony. Each unbinds this one
 * first, because an attribute pointer with a buffer bound is an OFFSET
 * into it and the quad would be read out of the middle of the town.
 */
static unsigned VertVbo;
/* Frames answered without drawing while the app was in the background. */
static unsigned long long GlBgFrames;
/*
 * AND ONE FOR THE CASTERS. The shadow pass drew from client-side arrays,
 * which makes the driver re-copy the vertex data on EVERY draw, and that
 * pass issues one draw per caster batch -- 128 a frame in a town. It is the
 * same defect a buffer object already fixed for the main pass (PERF_3D.md,
 * the ten client arrays): the cost showed up as driver time in `draw` and
 * looked like fill, which is why halving the map changed nothing.
 */
static unsigned CastVbo;
/* The two the read alternates between, and the grid they are sized for. */
static unsigned PackPbo[2];
static int PboCur, PboFilled, PboW, PboH;

/* PC_GPU3D_ASYNC: on unless it is told otherwise. Off puts the read back
 * the way it was, which is the comparison anyone doubting the frame of
 * latency wants to be able to make. */
static int gl_async_on(void)
{
    static int cached;

    if (cached == 0) {
        const char *e = getenv("PC_GPU3D_ASYNC");

        cached = (e != NULL && e[0] == '0') ? -1 : 1;
    }
    return cached > 0;
}

/* The main pass's other planes: depth-and-stencil as a texture so the
 * final pass can read depth; the picture and the opaque polygon ID per
 * pixel, which that pass reads on an edge-marking frame and writes the
 * picture out of. */
static unsigned ScratchTex, IdTex, DepthTex;
static int FboEdge = -1;            /* the ID plane attached, or not     */
static unsigned Prog, WhiteTex, PostProg;
static int UId = -1;
static int UEdge = -1, UClearId = -1, UClearZ = -1, UReversed = -1,
           UMix = -1;
/* THE SAMPLE POINT, in grid pixels -- the pilot's `half=`, kept a knob
 * (PC_GPU3D_HALF) because its value is a property of the rasterizer
 * under it and wants re-sweeping per driver. The pilot's PICA landed on
 * 15/32; THIS default is llvmpipe's own sweep (2026-08-27, town-walk,
 * 2,500 frames x {0.25..0.5}): the diff's EXACT class -- pixels only the
 * clear wrote, the kill criterion 5.5 requires at zero -- is 19,870 bad
 * at 0.5, 6,621 at 13/32, 931 at 5/16 and ZERO at 1/4, where gl's edges
 * stay inside every span the DS drew; the cost is +5%% mean gap in the
 * REPORTED class, which is the distribution 5.5 weighs, not a bar it
 * sets. See gl_emit(). */
static double SampleOff = 0.25;
/* A W-buffer frame's nearest W, read off the list before any vertex goes
 * out: the depth fed is WNear / W, so the nearest surface sits at 1.0 and
 * the rest of the frame spreads down the buffer's whole range. Raw 1/W
 * was the title model's face -- W runs to the millions, 1/W lived in the
 * bottom sixteen codes of a 24-bit buffer, and two surfaces 1% apart in W
 * were the same code, so the later-drawn lost and the picture chose per
 * pixel (2026-09-13, PC_GPU3D_DIFF frame 165). */
static double WNear = 1.0;
static float *Verts;                /* GL3D_VF floats a vertex, client arrays */
static float *FillVerts;            /* the edge fill, copied after Verts */
static int FillN;
static int VertN;
static uint32_t *TexScratch;        /* the converter's output           */

/*
 * KEEP MODE (pc_gpu3d_gl.h): the ring the presenter samples from. Three
 * slots, because at any moment one is the latest published, one may be
 * on the presenter's screen, and the producer needs a third to draw
 * into. KeepLatest and KeepHeld are the two it avoids; the lock is held
 * for the few instructions that read or move them, on either thread, and
 * never across a GL call. A slot's done fence is the producer's ("the
 * draw is complete"), its free fence the presenter's ("my last use is
 * complete"); each side waits on the other's, server-side, before it
 * touches the texture.
 */
#define KEEP_SLOTS 3
/*
 * TWO BANKS OF THE RING, because a grid that moves used to empty it: the
 * images were remade in place and the latest set to none, so between the
 * resize and the first frame published at the new grid a presenter asking
 * got nothing, and the window showed a frame with no 3D layer in it. Now the
 * new grid's images are made in the other bank, the old bank's frames stay
 * acquirable at their own grid and serial, and a slot moves to the new bank
 * only when a frame is drawn into it. The old bank is let go once nothing
 * the presenter can reach still names it (keep_bank_drop). Slot numbers stay
 * 0..2 -- the presenter keys its own textures by them -- and each slot
 * carries the bank, grid and serial of the frame it holds.
 */
#define KEEP_BANKS 2
static int KeepWanted;                 /* pc_gpu3d_gl_keep(1) asked       */
static int KeepOn;                     /* ...and the display could        */
static unsigned KeepTex[KEEP_BANKS][KEEP_SLOTS];
static EGLImageKHR KeepImg[KEEP_BANKS][KEEP_SLOTS];
static EGLSyncKHR KeepDone[KEEP_SLOTS];
static EGLSyncKHR KeepFree[KEEP_SLOTS];
static int KeepLatest = -1, KeepHeld = -1;
static int KeepDrawing = -1;           /* the slot the producer is in now */
static unsigned KeepFrame[KEEP_SLOTS]; /* which published frame a slot holds */
static unsigned KeepPublished;         /* frames published, the id above   */
static int KeptThis = -1;              /* this frame's slot, or the rows  */
static int KeepBank;                   /* the bank new frames are drawn in */
static int KeepBankLive[KEEP_BANKS];   /* the bank's images exist         */
static int KeepW, KeepH;               /* the grid KeepBank's images hold */
static unsigned KeepSerial;            /* moves when the images are remade */
/* Per slot, the frame it holds: which bank, at what grid, of which serial. */
static int KeepSlotBank[KEEP_SLOTS];
static int KeepSlotW[KEEP_SLOTS], KeepSlotH[KEEP_SLOTS];
static unsigned KeepSlotSerial[KEEP_SLOTS];
#if defined(_WIN32)
/* Win32's own, for the reason pc_workers.c gives at length: mingw's
 * libwinpthread reaches for symbols that stop the exe loading on the oldest
 * Windows this port starts on, and a critical section is the same program.
 * It is brought up beside the context, which is the only place keep can be
 * armed from. */
static CRITICAL_SECTION KeepLock;
#define keep_lock()   EnterCriticalSection(&KeepLock)
#define keep_unlock() LeaveCriticalSection(&KeepLock)
#else
static pthread_mutex_t KeepLock = PTHREAD_MUTEX_INITIALIZER;
#define keep_lock()   pthread_mutex_lock(&KeepLock)
#define keep_unlock() pthread_mutex_unlock(&KeepLock)
#endif

/* The check (pc_gpu3d_gl.h): the combine shader drawn here, against the
 * CPU compose of the same landed frame. */
static int KeepCheck;
static int KeepCheckFrames;     /* PC_GPU3D_KEEP_CHECK=2: a line a frame */
static unsigned ChkProg, ChkFbo, ChkTex, ChkIn[6];
static int ChkW, ChkH;
static unsigned char *ChkBuf;
static unsigned long long ChkFrames, ChkPixels, ChkBad, ChkBadUnder,
                          ChkWorst;

/* Triangulating fans out of the DS's own limits: 6,144 vertices, and a
 * clipped polygon carries at most ten -- the 3DS's arithmetic. */
#define GL3D_MAX_TRIS  8192
#define GL3D_MAX_VERTS (GL3D_MAX_TRIS * 3)
/* Floats per vertex: the DS's ten (clip position, colour and alpha, texel),
 * then what a lighting pass reads -- view position, normal and its lit
 * flag, the material's four colours, the light set and mask. */
#define GL3D_VF 32
#define GL3D_LIGHT_SETS 8
#define GL3D_CLOUD_CELL 96        /* world units a cloud octave's cell spans */
#define GL3D_CLOUD_WIND 14.0      /* world units a second (a tile is 16) */

/*
 * PC_GPU3D_LIGHT: vanilla is the DS's own per-vertex light, the diff
 * instrument's oracle and the default. soft lights every lit polygon per
 * pixel from the game's own material and lights (the area light's hour,
 * so dusk falls out of it) with a Blinn-Phong specular; full is soft plus
 * the sun's shadow. An unlit polygon -- the map's land, whose light is
 * baked into its vertex colours -- keeps the DS's colour pipeline exactly,
 * and outdoors both kinds are then lit by the hour's daylight (DayTab).
 */
static int LightMode;
static unsigned ProgLit;
static int UIdLit = -1, ULDir = -1, ULCol = -1;
static float LightDir[GL3D_LIGHT_SETS][4][3];
static float LightCol[GL3D_LIGHT_SETS][4][3];
static int LightSetN;
static int LightSetUse[GL3D_LIGHT_SETS]; /* polygons on each set this frame */
static int CurLightSet;
static unsigned CurLightMask;
static int gl_program_lit_up(void);

/*
 * The sun's shadow (PC_GPU3D_LIGHT=full): one depth pass of the frame's
 * polygons from the brightest light of the first light set, orthographic
 * and fitted to the frame's own view-space bounds, into a square depth
 * texture the lit program samples with a 3 by 3 window. Casters are
 * alpha-tested with their own texture, so a person's sprite and a tree's
 * cutout cast their silhouettes. Every polygon casts and every polygon
 * receives; a lit one loses its diffuse and specular in shadow, an unlit
 * one (the land) drops to the shadow tone.
 */
#define GL3D_SHADOW_MAX 2048
/*
 * AND THE MAP FOLLOWS THE DETAIL LEVEL, because what it costs is fill and
 * hd3d is the one lever anybody has over fill. It was a fixed 2048 square at
 * every level, so a machine that stepped down to SD bought the screen's own
 * fill down four times over and the shadow pass not at all -- there was no way
 * to buy the shadow down at all, which is the wrong shape for the most
 * expensive thing here (measured 2026-09-15: the shadow costs more than
 * per-pixel lighting and the map's lamps together, about half of it in the
 * nine-tap window every lit pixel reads).
 *
 * HALVING IT IS A TRADE THAT SCALES RATHER THAN A NUMBER TO PICK. Halved for
 * everybody it measured 1.58 ms on a software rasterizer and nothing at all on
 * a GTX 1050 Ti, and it moved 1.8% of the picture's pixels -- so it is worth
 * having where the machine is short of fill and worth not having where it is
 * not. At SD the 3D layer is 512 by 384 pixels and a 1024 map is still twice
 * as fine as the picture it shades; at HD and above the fine map stays.
 */
static int ShadowPx = GL3D_SHADOW_MAX;
static unsigned ShadowTex, ShadowFbo, ProgShadow;
static int UShMat = -1, UShOn = -1, UShMatS = -1, UShTexel = -1;
/*
 * SOFTER SUN SHADOWS (PC_GPU3D_SOFTSHADOW, the desktop's; off on Android,
 * whose fill rate keeps the 3 by 3 window). A shadow is crisp where it
 * meets what casts it and softer the further it falls: the lit program
 * searches the shadow map round the receiver for what stands between it
 * and the sun, and widens its filter by how far that blocker is above it
 * (PCSS). The search reads the map's raw depth through a sampler object
 * with the comparison off, since the texture itself compares; a GL without
 * sampler objects keeps the window.
 */
#if defined(__ANDROID__)
static int SoftOn = 0;
#else
static int SoftOn = 1;
#endif
static unsigned SoftSampler;
static float ShHalfW = 1.0f, ShDepthR = 1.0f;   /* the fit's x half-width, z range */
static int UShSoft = -1;
static void (GLCALL *p_glGenSamplers)(int, unsigned *);
static void (GLCALL *p_glBindSampler)(unsigned, unsigned);
static void (GLCALL *p_glSamplerParameteri)(unsigned, unsigned, int);

static int shadow_px_for_hd(int hd)
{
    return hd >= 3 ? GL3D_SHADOW_MAX : GL3D_SHADOW_MAX / 2;
}
static float ShadowMat[16];
static int ShadowOn;
/*
 * The sun, in view space (x right, y up, z toward the viewer), pointing at
 * the light. The game's own four lights are a white headlight down the
 * view axis and the SDK's three defaults, the same at every hour (measured
 * over a day in Jubilife), so the sun is this port's, and it rides the
 * game's clock: up in the east at six, south and high at noon, down in
 * the west at eighteen; then the moon on the same arc through the night,
 * with a fainter shadow. The field camera is fixed, looking north and
 * pitched down, so a world basis in view space is a constant: east is
 * screen right, up leans toward the viewer, south is toward the viewer
 * and down the screen. Through the switches at six and eighteen the
 * shadow fades out and back, so its direction never jumps. PC_GPU3D_SUN
 * =x,y,z fixes a direction instead.
 */
static float Sun[3];
static int SunFixed;
/*
 * CLOUD SHADOWS (PC_GPU3D_CLOUDS). From this camera the screen is ground
 * and roofs, so the one thing the sky can do to the picture is take the sun
 * off a patch of it. A noise field lies in the WORLD's ground plane (the
 * view position through the inverse of the frame's camera, pc_gpu3d.h), so
 * a cloud's shadow stays put under a walking player and only the wind moves
 * it; the drift runs on the VBlank count, so a replay draws the same
 * clouds. Where a cloud stands the sun's share drops by the strength --
 * the sun's own shadow already has none to lose, and indoors, at the
 * switches and in vanilla there is no sun term for it to touch.
 * CloudCov is the share of the sky covered, CloudStr how much sun a cloud
 * takes away.
 */
static int CloudsOn = 1;
static float CloudCov = 0.45f, CloudStr = 0.45f;
static int UCloud = -1, UCloudM = -1;
extern uint32_t pc_os_vblank_count;     /* src/pc_os_lite.c */
static float ShadowDim = 0.6f;   /* the ground's tone in shadow, this frame */
extern int pc_rtc_cached_hour(int *minute); /* src/rtc.c, patched */
/*
 * THE SUN'S DIRECTION ON THE LAND. The game already colours the hour: its
 * dusk is warm and its night is blue on the land and on the people alike
 * (measured 2026-09-14, vanilla at 17:30 and 23:00 against noon). What
 * the shadow map added was darkness with no light behind it -- the land
 * is unlit, its light baked into its vertex colours, so a wall facing the
 * sun and a wall facing away were the same brightness, and a person was
 * as bright in a building's shade as on the road. So every pixel the lit
 * program draws is the DS's own colour times
 * ambient + sun * wrap(N.S) * shadow, with ambient + 0.85 sun held at
 * one in every row so the hour's brightness stays the game's and only
 * the direction is added: the ground and a face toward the sun sit at
 * vanilla, a face away from it drops toward ambient, and the shade's tone
 * is ambient over the sum, 0.62 by day and 0.80 by night, which is the
 * tone the shadow used to paint flat. The sun leans warm at six and
 * eighteen and neutral at noon, lightly, since the game's cast is already
 * there. Through the switches the sun's share moves into the ambient with
 * the shadow's fade, so nothing dips when the direction jumps from west to
 * east. Indoors, in a cave, in a battle and on the title the ambient is
 * one and the sun nothing, which is the DS's colour exactly.
 *
 * The rows are every two hours, ambient then sun, interpolated.
 * PC_GPU3D_DAYLIGHT=A,S scales the two columns for tuning by eye and is
 * reported when set; S above one is more contrast between faces.
 */
static const float DayTab[12][6] = {
    { 0.80f, 0.80f, 0.84f,   0.22f, 0.22f, 0.22f },   /* 00 */
    { 0.80f, 0.80f, 0.84f,   0.22f, 0.22f, 0.22f },   /* 02 */
    { 0.80f, 0.80f, 0.84f,   0.22f, 0.22f, 0.22f },   /* 04 */
    { 0.58f, 0.57f, 0.56f,   0.48f, 0.45f, 0.41f },   /* 06 */
    { 0.60f, 0.60f, 0.60f,   0.46f, 0.45f, 0.44f },   /* 08 */
    { 0.64f, 0.64f, 0.64f,   0.42f, 0.42f, 0.42f },   /* 10 */
    { 0.64f, 0.64f, 0.64f,   0.42f, 0.42f, 0.42f },   /* 12 */
    { 0.64f, 0.64f, 0.64f,   0.42f, 0.42f, 0.42f },   /* 14 */
    { 0.60f, 0.60f, 0.59f,   0.46f, 0.45f, 0.43f },   /* 16 */
    { 0.58f, 0.56f, 0.55f,   0.48f, 0.43f, 0.37f },   /* 18 */
    { 0.80f, 0.80f, 0.84f,   0.22f, 0.22f, 0.22f },   /* 20 */
    { 0.80f, 0.80f, 0.84f,   0.22f, 0.22f, 0.22f },   /* 22 */
};
static float DayAmb[3] = { 1.0f, 1.0f, 1.0f };   /* this frame's, outdoors */
static float DaySun[3];                          /* faded through the switch */
static float DayScale[2] = { 1.0f, 1.0f };       /* PC_GPU3D_DAYLIGHT */
static int UAmb = -1, USunCol = -1, USunV = -1;
/*
 * THE LAMPS (PC_GPU3D_LAMPS). The field hands the geometry engine the
 * map's lamps as point lights in world space (pc_field_lights.c through
 * the MapPropManager_Render patch); the frame's camera matrix brings them
 * into view space, every one whose pool falls on something drawn goes to
 * the lit program, and a night-only light is weighed by the hour: nothing
 * by day, in through the hour after eighteen, out through the hour after
 * five. A light marked always (a cave's) ignores the hour and is the one
 * kind that is drawn indoors.
 *
 * The count below is the most the program can hold at once, not the most
 * a map may have: what a frame sends is what its own screen needs, so the
 * shader's loop is three lights long in Floaroma and twenty in Jubilife.
 * Measured at 23:00 from the survey's station in every Sinnoh town
 * (pc/lamps_survey.py), the most that ever fell on one screen was 24, in
 * Jubilife, of the 73 that city has; 32 leaves that room. Before this the
 * cap was 8 and the survivors were the ones nearest the middle of what was
 * drawn, so in any town with more than eight a lamp lit up as the player
 * walked into range of it and went out behind him. PC_GPU3D_LAMPS_MAX
 * lowers the cap for a machine that cannot afford the fragment loop.
 */
/*
 * 64, and the number is the owner's own log. A wide desktop window sees far
 * more of a town than the survey's station did: at 1360 x 768 in Jubilife
 * the frame had 76 lamp clusters on the map and 33 of them reaching the
 * screen, against a ceiling of 32 -- so one lamp lost the race every frame
 * and WHICH one it was moved with the submit order, which is a lamp
 * flickering as the player walks. The survey that said 24 was enough stood
 * at the DS's own width.
 *
 * 48 and not more because the handheld has to link the same shader: a GLES3
 * driver need only offer 224 uniform vectors, and the lit program already
 * spends about 143 of them at 32 lamps. 48 leaves room; 64 would sit at
 * roughly 207, and a program that will not link takes the whole producer
 * down to the software rasterizer. The per-pixel loop runs uPLN times, not
 * this many, so the ceiling itself costs nothing until it is used.
 */
#define GL3D_LAMPS 48
/*
 * How strong a lit lamp is, against the colours the kinds below are given.
 * Everything a lamp adds to the picture -- the pool on the street, the halo
 * round the bulb, the rim on the people under it -- is carried by the colour
 * the frame's table hands on, so this one factor scales all three together.
 * Halved (owner, 2026-10-04): at full the towns read as floodlit by night.
 */
#define GL3D_LAMP_STRENGTH 0.5f
#define GL3D_STR_(x) #x
#define GL3D_STR(x) GL3D_STR_(x)
static float NightW;                  /* 0 by day, 1 by night, ramps between */
static int LampsOn = 1;
static int LampsMax = GL3D_LAMPS;     /* PC_GPU3D_LAMPS_MAX */
static int UPL = -1, UPLCol = -1, UPLN = -1;
/* The frame's lamps, kept for the draw loop to hand each batch its own few. */
static float LampPos[GL3D_LAMPS][4], LampCol[GL3D_LAMPS][3];
static int LampFrameN, LampPerBatch;
static int LampsSaid;
static void gl_lights_bind(int sunlit);
/*
 * THE GLOW ROUND A LIT LAMP (PC_GPU3D_GLOW, on with the lamps). The pools
 * above are the light a lamp throws on the street; this is the halo at the
 * lamp itself -- a soft disc of its own colour round the bulb, added in the
 * final pass. It is the frame's drawn lamps and nothing else, at the weight
 * the pools carry, so nothing glows that the game does not light at that
 * hour: by day a street lamp's weight is zero and so is its glow, and
 * indoors only the always-lit kind (2) is in the list at all.
 *
 * WHERE ON THE SCREEN. The bulb is a point in view space; where the frame
 * drew it is the frame's own projection, which the producer is never
 * handed. So it is fitted from the frame's vertices, each of which carries
 * both its view position and its clip position (exactly linear in each
 * other), and the screen from the clip by the viewport (affine in x/w).
 * A frame the fit does not describe to a couple of pixels draws no glow.
 *
 * AND WHETHER IT IS SEEN. The final pass reads the depth plane round the
 * bulb's pixel, so a roof between the camera and a lamp hides its halo the
 * way it hides the lamp, with the edge softened over five taps.
 */
static int GlowOn = 1;
static float GlowGain = 1.0f;          /* PC_GPU3D_GLOW=G, 0..4 */
static int GlowN, GlowRev, GlowFitBad;
static float GlowP[GL3D_LAMPS][4];      /* grid x, y, near depth, radius px */
static float GlowC[GL3D_LAMPS][3];
static unsigned long long GlowFrames;
static int UGlowN = -1, UGlowP = -1, UGlowC = -1, UGlowTap = -1;
static int UGlowGain = -1;
/*
 * THE WATER (PC_GPU3D_WATER). A lake or the sea is a material too (the
 * watch names it kind 4: sea, lake, puddle, a cave's dun_sea, the wfall
 * props), and the lit program gives it three things the DS's flat animated
 * texture never had: the sun's glint, riding the texture's own light and
 * dark so it moves with the game's scroll; a tint toward the hour's sky;
 * and a shore -- the water's alpha fades where the ground under it is
 * close, read from a copy of the depth plane taken before the translucent
 * batches, which on a W-buffer frame converts to distance exactly (the
 * field is one). The copy costs one blit per frame that has water.
 */
static int WaterOn = 1;
/*
 * THE WEATHER ON THE GROUND (PC_GPU3D_WEATHER). The game draws its rain,
 * snow and sand as 2D layers over the field and leaves the ground under them
 * as it is on a clear day. This lays what that weather does onto the land,
 * from the field's own weather id (pc_gpu3d_scene_weather), so a clear map
 * never has any of it: rain darkens and wets every surface, pools on the
 * flat in puddles that take the sky's colour, and rings the puddles and the
 * water with drops; snow lies white on whatever faces up (never on water);
 * a sandstorm tints the land the colour of the sand. In rain and snow the
 * clouds close in. Under the sky only, and with the lit program, so vanilla
 * and every room are untouched. Each amount eases in and out over a second
 * or two as the game's own weather changes.
 */
static int WeatherOn = 1;
static float WxAmt[3];                  /* rain, snow, sand, eased */
static int UWx = -1, UWind = -1, UFoam = -1;
/*
 * THE RIM ON PEOPLE (PC_GPU3D_RIM). From late afternoon through the night a
 * sprite picks up a thin edge of its own light on the side facing the sun
 * (or the moon in its place) and the lamps near it, and loses as much on
 * the far side, so a person stands off the ground without the sprite
 * getting any brighter overall: the edge is found from the sprite's own
 * alpha one texel either way on screen, and the rim only scales the pixel
 * the game already lit. RimW is 0 by day, rising from 16:00 to 18:00,
 * 1 through the night, falling from 05:00 to 07:00. Under the sky only.
 */
static int RimOn = 1, URim = -1;
static float RimW;
static int FoamOn = 1;                  /* PC_GPU3D_FOAM */
static unsigned long long WeatherFrames;
static unsigned WaterDepthTex, WaterFbo;
static int FrameWater, WaterCopied;
static int UWDep = -1, UWDepOn = -1, UWNear = -1, UWaterOn = -1;
/* A Z frame's screen depth against view distance W is a + b / W (the
 * perspective's own shape); the first water polygon with a depth spread
 * fixes a and b for the frame, so the shore can read distance off the
 * copied plane. */
static float WaterZa, WaterZb;
static int UWZa = -1, UWZb = -1;
static int WaterSaid;
/*
 * THE WORLD'S GRADE (PC_GPU3D_GRADE, pc_gpu3d_grade in pc_gpu3d.h). The
 * host's four numbers -- temperature, tint, saturation, lift -- laid over
 * the 3D layer in the final pass, after edge marking, so both landings
 * carry it: the rows the 2D engine composes over and the kept image the
 * combine shader blends are the same `final`, and PC_GPU3D_KEEP_CHECK
 * still compares like with like. A frame the game draws without edge
 * marking takes the final pass anyway while a grade is up, with the marking
 * itself off (uMark). The clear is left as it is: the void past a map's edge
 * stays the game's black under a winter's lift.
 *
 * On with lighting; PC_GPU3D_GRADE=0 refuses it, and =T,G,S,L replaces the
 * host's numbers for the eye wherever the host asked for a grade (with no
 * host at all, the engine's own build, on every outdoor frame).
 */
/*
 * THE WORLD'S TEXTURES FILTERED (PC_GPU3D_FILTER=world). Every DS texture is
 * bound GL_NEAREST with no mip chain, so at the field's pitch the ground
 * shimmers as the camera moves and at hd3d 4 every texel is a 4-to-16 pixel
 * block. With this on, a textured polygon that is not a sprite -- not one
 * whose corners share a depth, which in the field is a billboard and on a
 * title or a 3D menu is a screen-facing quad -- samples trilinearly with the
 * driver's best anisotropy; a sprite stays nearest, because hd3d is an
 * integer scale and nearest keeps pixel art exact where bilinear smears it.
 * One image serves both: the filter is set at each bind. Transparent texels
 * take their opaque neighbours' colour first (pc_gltex_dilate), or bilinear
 * reads black into every cutout's edge, and a filtered opaque cutout is
 * tested at half alpha (uCut) rather than the DS's any-alpha-at-all, or every
 * leaf grows by half a texel. Off by default; the three GL entry points it
 * needs are optional, and a host without them says so and stays nearest.
 */
static int FilterOn;
static float FilterAniso;           /* 1 when the extension is absent */
static unsigned long long FilterBatches, FilterSprites;
static void (GLCALL *p_glGenerateMipmap)(unsigned);
static void (GLCALL *p_glTexParameterf)(unsigned, unsigned, float);
static void (GLCALL *p_glGetFloatv)(unsigned, float *);
static int UCut = -1, UCutLit = -1;
/*
 * OUTLINES AT THE PICTURE'S SCALE (PC_GPU3D_OUTLINE). Edge marking marks one
 * grid pixel, which is the DS's outline at native and a quarter of it at
 * hd3d 4. With this on the final pass marks a band OutlineW DS pixels wide
 * at any scale -- each pixel walks out along the DS's four directions to the
 * first pixel of another polygon ID and is marked when that one is further,
 * the band's last pixel by its share of the width. At native it is the DS's
 * own rule.
 */
static float OutlineW;              /* 0: one grid pixel at every scale  */
static unsigned long long OutlineFrames;
static int UBand = -1;
/* The DS's fog in the final pass (gl_post_up). */
static int UFogOn = -1, UFogT = -1, UFogOff = -1, UFogShift = -1;
static int UFogCol = -1, UFogAlpha = -1, UClearFog = -1, UClearDs = -1;
static int UPostWNear = -1;
static unsigned long long DsFogFrames;

static int GradeOn;
static int GradeFixed;
static float GradeFix[4];
static unsigned long long GradeFrames;
static int UMark = -1, UGradeOn = -1, UGrade = -1;
/*
 * The shadow pass draws the geometry engine's CASTERS (pc_gpu3d.h): every
 * polygon the game submitted, before the clipper and the facing test,
 * six floats a vertex -- view position, texel, alpha. The frame's own
 * fans are only what survived the frustum, and a shadow map built from
 * them had every building at the screen's edge casting a shadow cut off
 * in a straight line, and a building one tile past the edge casting
 * nothing, so the town's shadows appeared and vanished as the player
 * walked. A sprite -- a polygon whose corners share one depth, which in
 * the field's pitched view only a billboard does -- goes into the map
 * standing upright and facing the sun, so a person casts a person and not
 * the sliver a quad edge-on to the light would.
 */
#define GL3D_CAST_VF 6
#define GL3D_MAX_CAST_VERTS (PC_GX_MAX_CASTERS * 6)
#define GL3D_MAX_CAST_BATCH 2048
static float *CastVerts;
static int CastN;
static struct { int first, count, tex; } CastBatch[GL3D_MAX_CAST_BATCH];
static int CastBatchN;
static int FrameTextured;
/* Casters the texture cache had no slot for this frame: each is a shadow
 * that is not cast, and which ones they are depends on the order they were
 * submitted in, so they flicker. Reported with the caster trace. */
static int CastNoTex;
/* The fit's hold: the half-extents the map was last built at, in 32-unit
 * steps, and how long a smaller need has stood (gl_shadow_pass). */
static float HoldH[3];
static int HoldSlack[3];
/* A sprite receives its shadow at its feet: while its fans are built the
 * view position every vertex carries is this one point. */
static int CurFootOn;
static float CurFoot[3];
/*
 * THE WIND (PC_GPU3D_WIND). A tree's crown and the tall grass (material
 * kinds 5 and 6, pc_map_lamps.c) lean with the breeze the clouds drift on:
 * each corner moves by its height above its own polygon's lowest corner, so
 * a trunk's foot and a crown's join with its base never move, a crown's top
 * moves about two and a half units and a blade's tip one and a half -- a
 * sixth of a tile at most, and the foot that the game's own still shadow
 * lies under never moves at all, so the two never part. The lean rises and falls on its own beat,
 * a slower gust runs across the map in the wind's direction, and the phase
 * is taken from where the corner stands in the WORLD, so walking does not
 * make the trees shiver. The move is made on screen through the frame's
 * own projection (gl_glow_fit); the shadow pass draws the trees still.
 * Under the sky only, with the lit program.
 */
static int WindOn = 1, WindFrame, CurWind;
static float CurWindMin;
static double WindP[4][4], WindS[2][2], WindTime;
static float WindA[3][3], WindInv[3][3], WindT[3];
static unsigned long long WindFrames;
#define GL3D_WIND_X 0.924f            /* the clouds' drift, normalised */
#define GL3D_WIND_Z 0.381f
/* A sprite's fans carry the flag the daylight reads (gl_vertex o[31]). */
static int CurBill;


static void gl_sun_now(void)
{
    static const float E[3] = { 1.0f, 0.0f, 0.0f };
    static const float U[3] = { 0.0f, 0.75f, 0.66f };
    static const float Sth[3] = { 0.0f, -0.66f, 0.75f };
    const float lo = 50.0f * (float)M_PI / 180.0f;
    const float hi = 70.0f * (float)M_PI / 180.0f;
    int minute = 0, hour, night, i, row;
    float h, a, sa, ca, el, f, base, t;

    hour = pc_rtc_cached_hour(&minute);
    if (hour < 0) {
        hour = 12;                      /* before the clock is read: noon */
        minute = 0;
    }
    h = (float)hour + (float)minute / 60.0f;
    night = h < 6.0f || h >= 18.0f;
    if (night) {
        h = h < 6.0f ? h + 24.0f : h;   /* 18..30 */
        a = (float)M_PI * (h - 18.0f) / 12.0f;
    } else {
        a = (float)M_PI * (h - 6.0f) / 12.0f;
    }
    sa = (float)sin((double)a);
    ca = (float)cos((double)a);
    /* THE SUN STAYS HIGH. The hour swings it round the sky -- east at
     * six, south at noon, west at eighteen -- but its height runs only
     * from lo at the switches to hi at noon: this is a town seen from
     * above, and a sun near the horizon laid every building's shadow
     * across the whole street, the tall ones across the whole town (the
     * owner's first play, 2026-09-14). At lo a wall's shadow is most of
     * the wall's height; at hi a third. Through the hour after six and
     * eighteen the shadow fades in and out so the switch from sun to moon
     * never jumps a shadow's direction. */
    el = lo + (hi - lo) * (sa > 0.0f ? sa : 0.0f);
    f = sa / 0.25f;
    if (f > 1.0f) f = 1.0f;
    if (f < 0.0f) f = 0.0f;
    if (!SunFixed) {
        for (i = 0; i < 3; i++) {
            Sun[i] = (float)cos((double)el) * (E[i] * ca + Sth[i] * sa)
                   + (float)sin((double)el) * U[i];
        }
    } else {
        f = 1.0f;                       /* a fixed sun never sets */
    }
    base = night ? 0.8f : 0.6f;
    ShadowDim = 1.0f - (1.0f - base) * f;

    /* The hour's row pair, leaned between (DayTab). Through the switch
     * the sun's share moves into the ambient as the fade takes it, at the
     * ground's own weight, so the picture's brightness never dips. h is
     * the clock's again here, 0..24. */
    h = (float)hour + (float)minute / 60.0f;
    row = (int)(h / 2.0f);
    t = h / 2.0f - (float)row;
    for (i = 0; i < 3; i++) {
        const float *a0 = DayTab[row % 12], *a1 = DayTab[(row + 1) % 12];
        float amb = (a0[i] + (a1[i] - a0[i]) * t) * DayScale[0];
        float sun = (a0[3 + i] + (a1[3 + i] - a0[3 + i]) * t) * DayScale[1];

        DayAmb[i] = amb + sun * (1.0f - f) * 0.85f;
        DaySun[i] = sun * f;
    }
    RimW = h >= 18.0f || h < 5.0f ? 1.0f
         : h >= 16.0f ? (h - 16.0f) / 2.0f
         : h < 7.0f ? (7.0f - h) / 2.0f : 0.0f;
    if (h >= 19.0f || h < 5.0f) {
        NightW = 1.0f;
    } else if (h >= 18.0f) {
        NightW = h - 18.0f;
    } else if (h < 6.0f) {
        NightW = 6.0f - h;
    } else {
        NightW = 0.0f;
    }
}

/*
 * The clouds into the lit program: the camera's inverse, so the shader can
 * take a view position back to the world's ground plane, and the wind's
 * offset, coverage and strength. A frame with no camera matrix has no
 * world to lay them in and draws none.
 */
static void gl_clouds_bind(void)
{
    float m[16], o[4];
    int32_t cm[16];
    float B[3][3], inv[3][3], tb[3], det;
    int i, j;

    o[0] = o[1] = o[2] = o[3] = 0.0f;
    /* The matrix serves the weather as well as the clouds, so it is made
     * whenever the frame has a camera; only the clouds' own numbers wait on
     * their switch. */
    if (!pc_gpu3d_render_camera(cm)) {
        p_glUniform4fv(UCloud, 1, o);
        return;
    }
    for (j = 0; j < 3; j++) {
        for (i = 0; i < 3; i++) {
            B[i][j] = (float)cm[4 * j + i] / 4096.0f;
        }
        tb[j] = (float)cm[12 + j] / 4096.0f;
    }
    det = B[0][0] * (B[1][1] * B[2][2] - B[1][2] * B[2][1])
        - B[0][1] * (B[1][0] * B[2][2] - B[1][2] * B[2][0])
        + B[0][2] * (B[1][0] * B[2][1] - B[1][1] * B[2][0]);
    if (det > -1.0e-6f && det < 1.0e-6f) {
        p_glUniform4fv(UCloud, 1, o);
        return;
    }
    inv[0][0] = (B[1][1] * B[2][2] - B[1][2] * B[2][1]) / det;
    inv[0][1] = (B[0][2] * B[2][1] - B[0][1] * B[2][2]) / det;
    inv[0][2] = (B[0][1] * B[1][2] - B[0][2] * B[1][1]) / det;
    inv[1][0] = (B[1][2] * B[2][0] - B[1][0] * B[2][2]) / det;
    inv[1][1] = (B[0][0] * B[2][2] - B[0][2] * B[2][0]) / det;
    inv[1][2] = (B[0][2] * B[1][0] - B[0][0] * B[1][2]) / det;
    inv[2][0] = (B[1][0] * B[2][1] - B[1][1] * B[2][0]) / det;
    inv[2][1] = (B[0][1] * B[2][0] - B[0][0] * B[2][1]) / det;
    inv[2][2] = (B[0][0] * B[1][1] - B[0][1] * B[1][0]) / det;
    /* world = inv * (view - t), column-major for GL */
    for (j = 0; j < 3; j++) {
        for (i = 0; i < 3; i++) {
            m[4 * j + i] = inv[i][j];
        }
        m[4 * j + 3] = 0.0f;
    }
    for (i = 0; i < 3; i++) {
        m[12 + i] = -(inv[i][0] * tb[0] + inv[i][1] * tb[1]
                    + inv[i][2] * tb[2]);
    }
    m[15] = 1.0f;
    /* THE WIND: a breeze from the west-north-west at GL3D_CLOUD_WIND units
     * a second, wrapped at the noise's own period so the offset never
     * grows past a float's comfort and the wrap lands on the same clouds. */
    {
        const double period = 64.0 * GL3D_CLOUD_CELL;
        double d = (double)pc_os_vblank_count / 60.0 * GL3D_CLOUD_WIND;

        o[0] = (float)-fmod(d * 0.92, period);
        o[1] = (float)-fmod(d * 0.38, period);
    }
    o[2] = CloudCov;
    o[3] = CloudStr;
    {
        /* rain and snow close the sky: three quarters of it, and each
         * cloud takes more of the sun */
        float grey = WxAmt[0] > WxAmt[1] ? WxAmt[0] : WxAmt[1];

        o[2] += (0.75f - o[2]) * (o[2] < 0.75f ? grey : 0.0f);
        o[3] += (0.6f - o[3]) * (o[3] < 0.6f ? grey : 0.0f);
    }
    if (!CloudsOn || CloudStr <= 0.0f) {
        o[0] = o[1] = o[2] = o[3] = 0.0f;
    }
    p_glUniformMatrix4fv(UCloudM, 1, 0, m);
    p_glUniform4fv(UCloud, 1, o);
}

/* The weather's three amounts into the lit program (which must be
 * current), eased on the game's frames toward what the field's weather
 * says. `sunlit` because rain on a room's floor is not a thing. */
static void gl_weather_bind(int sunlit)
{
    float want[3] = { 0.0f, 0.0f, 0.0f }, u[4];
    int k;

    if (WeatherOn && sunlit) {
        switch (pc_gpu3d_scene_weather()) {
        case 2:                         /* RAINING */
            want[0] = 0.8f;
            break;
        case 3:                         /* HEAVY_RAIN */
        case 4:                         /* THUNDERSTORM */
            want[0] = 1.0f;
            break;
        case 5:                         /* SNOWING */
            want[1] = 0.8f;
            break;
        case 6:                         /* HEAVY_SNOW */
        case 7:                         /* BLIZZARD */
            want[1] = 1.0f;
            break;
        case 10:                        /* SANDSTORM */
            want[2] = 1.0f;
            break;
        default:
            break;
        }
    }
    if (!sunlit) {
        WxAmt[0] = WxAmt[1] = WxAmt[2] = 0.0f;  /* a door is not a fade */
    } else if (pc_gpu3d_render_fresh()) {
        for (k = 0; k < 3; k++) {
            float d = want[k] - WxAmt[k];

            if (d > 1.0f / 60.0f) d = 1.0f / 60.0f;
            if (d < -1.0f / 60.0f) d = -1.0f / 60.0f;
            WxAmt[k] += d;
        }
    }
    u[0] = WxAmt[0];
    u[1] = WxAmt[1];
    u[2] = WxAmt[2];
    u[3] = (float)fmod((double)pc_os_vblank_count / 60.0, 600.0);
    p_glUniform4fv(UWx, 1, u);
    p_glUniform2f(UWind, WindFrame ? 1.0f : 0.0f, (float)WindTime);
    p_glUniform1i(UFoam, FoamOn && WaterOn);
    p_glUniform1f(URim, RimOn && sunlit ? RimW : 0.0f);
    WeatherFrames += (unsigned long long)(u[0] + u[1] + u[2] > 0.0f);
}

/* The frame's daylight into the lit program, which must be current:
 * outdoors the hour's ambient, its sun and the sun's direction; anywhere
 * else ambient one and no sun, so a room, a cave, a battle and the title
 * are the DS's colour exactly. */
static void gl_daylight_bind(void)
{
    static const float kOne[3] = { 1.0f, 1.0f, 1.0f };
    static const float kNone[3] = { 0.0f, 0.0f, 0.0f };

    if (pc_gpu3d_scene_sunlit()) {
        float v[3], len;
        int i;

        gl_sun_now();
        len = (float)sqrt((double)(Sun[0] * Sun[0] + Sun[1] * Sun[1]
                                 + Sun[2] * Sun[2]));
        for (i = 0; i < 3; i++) {
            v[i] = len > 0.0f ? Sun[i] / len : 0.0f;
        }
        p_glUniform3fv(UAmb, 1, DayAmb);
        p_glUniform3fv(USunCol, 1, DaySun);
        p_glUniform3fv(USunV, 1, v);
        gl_weather_bind(1);
        gl_clouds_bind();
        gl_lights_bind(1);
    } else {
        static const float kNoCloud[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

        p_glUniform3fv(UAmb, 1, kOne);
        p_glUniform3fv(USunCol, 1, kNone);
        p_glUniform3fv(USunV, 1, kNone);
        gl_clouds_bind();           /* the world's matrix, for the foam */
        p_glUniform4fv(UCloud, 1, kNoCloud);
        gl_weather_bind(0);
        gl_lights_bind(0);
    }
}
static int gl_program_shadow_up(void);
static int gl_shadow_up(void);
static void gl_shadow_pass(void);
#define GL3D_MAX_BATCH 1024

struct gl3d_batch {
    int first, count;               /* into the vertex array             */
    int ffirst, fcount;             /* the edge fill, into FillVerts     */
    int tex;                        /* cache slot, or -1 untextured      */
    uint32_t texparam;              /* for the wrap bits at bind         */
    uint8_t blend, depthWrite, depthEqual;
    uint8_t filt;                   /* sampled filtered (PC_GPU3D_FILTER) */
    /* Attr bits 24-29. In the key because edge marking's stencil
     * reference is per draw -- the 3DS measured seven IDs a frame,
     * following objects, so the split lands where the texture already
     * split. Alpha is deliberately NOT here: it rides in the vertex, and
     * every value 1..31 appears in this game. */
    uint8_t polyid;
    uint8_t fog;                    /* Attr bit 15, into the ID plane's bit 6 */
    /*
     * THE VIEW-SPACE BOX THIS BATCH FILLS, and the lamps that can reach it.
     * A lamp's pool falls off to exactly zero at its radius, so a lamp whose
     * sphere misses this box contributes nothing to any pixel of it -- the
     * fragment loop was running every lamp in the FRAME against every pixel,
     * which in a town at night is 22 to 33 of them against a million pixels
     * for a result that is zero nearly every time. Culling per batch is
     * arithmetic, not approximation: the picture is identical.
     */
    float bmin[3], bmax[3];
    uint8_t lamp[GL3D_LAMPS];
    int lampN;
};
static struct gl3d_batch Batch[GL3D_MAX_BATCH];
static int BatchN;

/*
 * DECODE EACH IMAGE ONCE PER FRAME, the software renderer's own 3.3
 * verdict re-applied: the cache's life is the frame's texture latch, a
 * generation number invalidates everything the moment the next frame
 * latches, and there is no content to hash because there is no state
 * carried across the latch. The 3DS survey's working set is 28 images a
 * frame; 64 slots is past double, and a frame needing more is refused.
 * The image key strips wrap, flip and the coordinate-transform mode
 * (PC_GLTEX_KEY_MASK) -- sampler state, set at bind, two polygons
 * sampling one image through different wraps share one upload.
 */
/*
 * 128 AND NOT 64, because the drawn frame is not the only reader. The
 * survey that sized this counted the images a frame DRAWS -- 28 -- and
 * doubling that was the headroom. Then the shadow pass arrived, and it
 * converts a texture for every caster too, including the polygons the
 * facing test and the clipper threw away; a street in Jubilife runs 2 to
 * 4 casters past the end of a 64-slot cache every frame, and a caster
 * with no slot used to cast nothing at all. Which ones missed out
 * depended on the order the game submitted them in, so the shadows they
 * should have cast blinked as the player walked. Measured 2026-09-15.
 */
#define GL3D_TEX_SLOTS 128
static struct {
    uint32_t key, pal;
    uint32_t sum;                   /* the image's FNV, while filtering */
    unsigned gen;
    unsigned name;                  /* the GL texture object             */
    int w, h;
} TexCache[GL3D_TEX_SLOTS];
static unsigned TexGen;

#if defined(_WIN32)
/* ------------------------------------------------------------------ */
/* The Windows context: a hidden window, WGL, and nothing imported      */
/* ------------------------------------------------------------------ */

static HMODULE WinGl, WinGdi, WinUser;
static HWND    WinWnd;
static HDC     WinDc;
static HGLRC   WinRc;

static PROC  (WINAPI *p_wglGetProcAddress)(LPCSTR);
static HGLRC (WINAPI *p_wglCreateContext)(HDC);
static BOOL  (WINAPI *p_wglMakeCurrent)(HDC, HGLRC);
static BOOL  (WINAPI *p_wglDeleteContext)(HGLRC);
static void  (GLCALL *p_glClearDepth)(double);

static int  (WINAPI *p_ChoosePixelFormat)(HDC, const PIXELFORMATDESCRIPTOR *);
static BOOL (WINAPI *p_SetPixelFormat)(HDC, int,
                                       const PIXELFORMATDESCRIPTOR *);

static ATOM (WINAPI *p_RegisterClassA)(const WNDCLASSA *);
static HWND (WINAPI *p_CreateWindowExA)(DWORD, LPCSTR, LPCSTR, DWORD, int,
                                        int, int, int, HWND, HMENU,
                                        HINSTANCE, LPVOID);
static BOOL (WINAPI *p_DestroyWindow)(HWND);
static HDC  (WINAPI *p_GetDC)(HWND);
static int  (WINAPI *p_ReleaseDC)(HWND, HDC);
static LRESULT (WINAPI *p_DefWindowProcA)(HWND, UINT, WPARAM, LPARAM);

/* The window is never shown, never drawn into and never pumped. It is here
 * because a WGL context needs a device context and a device context needs a
 * window; everything this renderer draws goes to its own framebuffer
 * object, exactly as it does behind a surfaceless EGL display. */
static LRESULT CALLBACK gl_win_proc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    return p_DefWindowProcA(w, m, wp, lp);
}

/* glClearDepthf is ARB_ES2_compatibility's spelling, core only since 4.1,
 * and the 1.1 function underneath it takes a double and has been in every
 * opengl32.dll ever shipped. The renderer clears depth once a frame from a
 * value it holds as a float either way. */
static void GLCALL gl_clear_depthf(float d)
{
    p_glClearDepth((double)d);
}

static void *gl_sym(const char *name)
{
    void *fn = NULL;

    /* wglGetProcAddress answers what the DRIVER added after OpenGL 1.1 and
     * nothing before it, and is documented to answer a small set of
     * non-null failures besides; opengl32.dll itself exports 1.1 and
     * nothing after. Asking both covers the whole table. */
    if (p_wglGetProcAddress != NULL) {
        PROC pr = p_wglGetProcAddress(name);
        uintptr_t v = (uintptr_t)pr;

        if (v > 3 && v != (uintptr_t)-1) {
            fn = (void *)pr;
        }
    }
    if (fn == NULL && WinGl != NULL) {
        fn = (void *)GetProcAddress(WinGl, name);
    }
    if (fn == NULL && strcmp(name, "glClearDepthf") == 0
        && WinGl != NULL) {
        p_glClearDepth = (void (GLCALL *)(double))
            (void *)GetProcAddress(WinGl, "glClearDepth");
        if (p_glClearDepth != NULL) {
            fn = (void *)gl_clear_depthf;
        }
    }
    return fn;
}

/* Everything this took, given back in the order it was taken, so a refused
 * bring-up leaves the process exactly as it found it. */
static void gl_win_down(void)
{
    if (p_wglMakeCurrent != NULL) {
        p_wglMakeCurrent(NULL, NULL);
    }
    if (WinRc != NULL && p_wglDeleteContext != NULL) {
        p_wglDeleteContext(WinRc);
    }
    if (WinDc != NULL && WinWnd != NULL && p_ReleaseDC != NULL) {
        p_ReleaseDC(WinWnd, WinDc);
    }
    if (WinWnd != NULL && p_DestroyWindow != NULL) {
        p_DestroyWindow(WinWnd);
    }
    WinRc = NULL;
    WinDc = NULL;
    WinWnd = NULL;
}
#else
static void *gl_sym(const char *name)
{
    return dlsym(GlLibGles, name);
}
#endif

static int gl_sym_all(void)
{
    struct { void *fn; const char *name; } *e, entries[] = {
        { &p_glGetString, "glGetString" },
        { &p_glGetError, "glGetError" },
        { &p_glEnable, "glEnable" },
        { &p_glDisable, "glDisable" },
        { &p_glViewport, "glViewport" },
        { &p_glClearColor, "glClearColor" },
        { &p_glClearDepthf, "glClearDepthf" },
        { &p_glClearStencil, "glClearStencil" },
        { &p_glClear, "glClear" },
        { &p_glDepthFunc, "glDepthFunc" },
        { &p_glDepthMask, "glDepthMask" },
        { &p_glBlendFuncSeparate, "glBlendFuncSeparate" },
        { &p_glBlendEquationSeparate, "glBlendEquationSeparate" },
        { &p_glStencilFunc, "glStencilFunc" },
        { &p_glStencilOp, "glStencilOp" },
        { &p_glColorMask, "glColorMask" },
        { &p_glBlendColor, "glBlendColor" },
        { &p_glUniform2f, "glUniform2f" },
        { &p_glUniform4f, "glUniform4f" },
        { &p_glCreateShader, "glCreateShader" },
        { &p_glShaderSource, "glShaderSource" },
        { &p_glCompileShader, "glCompileShader" },
        { &p_glGetShaderiv, "glGetShaderiv" },
        { &p_glGetShaderInfoLog, "glGetShaderInfoLog" },
        { &p_glCreateProgram, "glCreateProgram" },
        { &p_glAttachShader, "glAttachShader" },
        { &p_glBindAttribLocation, "glBindAttribLocation" },
        { &p_glLinkProgram, "glLinkProgram" },
        { &p_glGetProgramiv, "glGetProgramiv" },
        { &p_glGetProgramInfoLog, "glGetProgramInfoLog" },
        { &p_glUseProgram, "glUseProgram" },
        { &p_glGetUniformLocation, "glGetUniformLocation" },
        { &p_glUniform1i, "glUniform1i" },
        { &p_glVertexAttribPointer, "glVertexAttribPointer" },
        { &p_glEnableVertexAttribArray, "glEnableVertexAttribArray" },
        { &p_glDrawArrays, "glDrawArrays" },
        { &p_glGenTextures, "glGenTextures" },
        { &p_glBindTexture, "glBindTexture" },
        { &p_glActiveTexture, "glActiveTexture" },
        { &p_glTexImage2D, "glTexImage2D" },
        { &p_glTexParameteri, "glTexParameteri" },
        { &p_glPixelStorei, "glPixelStorei" },
        { &p_glGenBuffers, "glGenBuffers" },
        { &p_glBindBuffer, "glBindBuffer" },
        { &p_glBufferData, "glBufferData" },
        { &p_glMapBufferRange, "glMapBufferRange" },
        { &p_glUnmapBuffer, "glUnmapBuffer" },
        { &p_glGenFramebuffers, "glGenFramebuffers" },
        { &p_glBindFramebuffer, "glBindFramebuffer" },
        { &p_glFramebufferTexture2D, "glFramebufferTexture2D" },
        { &p_glGenRenderbuffers, "glGenRenderbuffers" },
        { &p_glBindRenderbuffer, "glBindRenderbuffer" },
        { &p_glRenderbufferStorage, "glRenderbufferStorage" },
        { &p_glFramebufferRenderbuffer, "glFramebufferRenderbuffer" },
        { &p_glCheckFramebufferStatus, "glCheckFramebufferStatus" },
        { &p_glReadPixels, "glReadPixels" },
        { &p_glFlush, "glFlush" },
        { &p_glDrawBuffers, "glDrawBuffers" },
        { &p_glClearBufferfv, "glClearBufferfv" },
        { &p_glUniform1f, "glUniform1f" },
        { &p_glUniform3fv, "glUniform3fv" },
        { &p_glUniform4fv, "glUniform4fv" },
        { &p_glUniform1iv, "glUniform1iv" },
        { &p_glBlitFramebuffer, "glBlitFramebuffer" },
        { &p_glUniformMatrix4fv, "glUniformMatrix4fv" },
        { &p_glDisableVertexAttribArray, "glDisableVertexAttribArray" },
        { NULL, NULL }
    };
    void *inv;

    for (e = entries; e->name != NULL; e++) {
        void *fn = gl_sym(e->name);

        if (fn == NULL) {
            fprintf(stderr, "pc-gpu3d: gl refused -- this host's GL has"
                            " no %s\n", e->name);
            return -1;
        }
        memcpy(e->fn, &fn, sizeof fn);
    }
    /* Optional: the soft shadows' raw read (SoftOn) and nothing else. */
    {
        void *a = gl_sym("glGenSamplers"), *b = gl_sym("glBindSampler");
        void *c = gl_sym("glSamplerParameteri");

        if (a != NULL && b != NULL && c != NULL) {
            memcpy(&p_glGenSamplers, &a, sizeof a);
            memcpy(&p_glBindSampler, &b, sizeof b);
            memcpy(&p_glSamplerParameteri, &c, sizeof c);
        }
    }
    /* Optional too: the planes a frame is done with (gl_discard). */
    inv = gl_sym("glInvalidateFramebuffer");
    if (inv != NULL) {
        memcpy(&p_glInvalidateFramebuffer, &inv, sizeof inv);
    }
    return 0;
}

/*
 * Bring the offscreen GLES3 context up and KEEP it: display, context and
 * both library handles stay for the run, current on this thread. Returns
 * 0 with the renderer named on stderr, or -1 with the reason -- one line
 * either way, so a headless log says exactly how far the machine got.
 */
#if defined(_WIN32)
/*
 * The same bring-up on Windows, and the same one printed line either way.
 *
 * THE CONTEXT IS A PLAIN wglCreateContext ONE, which every real driver
 * answers with its highest COMPATIBILITY profile. That is what this
 * renderer wants: OpenGL 3.3's feature set and none of the fixed pipeline,
 * plus vertex array object zero staying legal the way it is in GLES, which
 * a core profile alone would take away. A machine with no installed ICD
 * gets Microsoft's own GDI renderer instead, which answers version 1.1 --
 * refused below by name, with the run left on the software rasterizer,
 * which draws exactly what vanilla would have drawn.
 *
 * Nothing here is an extension and nothing here is newer than Windows 2000,
 * for the reason at the top of this file and the one pc_workers.c gives:
 * this exe still has to load on the oldest Windows the port starts on.
 */
static int gl_context_up_win(void)
{
    PIXELFORMATDESCRIPTOR pfd;
    WNDCLASSA wc;
    HINSTANCE inst = GetModuleHandleA(NULL);
    const unsigned char *renderer, *version;
    int pf, major = 0, minor = 0;

    WinGl = LoadLibraryA("opengl32.dll");
    WinGdi = LoadLibraryA("gdi32.dll");
    WinUser = LoadLibraryA("user32.dll");
    if (WinGl == NULL || WinGdi == NULL || WinUser == NULL) {
        fprintf(stderr, "pc-gpu3d: gl refused -- opengl32.dll would not"
                        " open on this machine\n");
        return -1;
    }

    p_wglGetProcAddress = (PROC (WINAPI *)(LPCSTR))
        (void *)GetProcAddress(WinGl, "wglGetProcAddress");
    p_wglCreateContext = (HGLRC (WINAPI *)(HDC))
        (void *)GetProcAddress(WinGl, "wglCreateContext");
    p_wglMakeCurrent = (BOOL (WINAPI *)(HDC, HGLRC))
        (void *)GetProcAddress(WinGl, "wglMakeCurrent");
    p_wglDeleteContext = (BOOL (WINAPI *)(HGLRC))
        (void *)GetProcAddress(WinGl, "wglDeleteContext");
    p_ChoosePixelFormat = (int (WINAPI *)(HDC, const PIXELFORMATDESCRIPTOR *))
        (void *)GetProcAddress(WinGdi, "ChoosePixelFormat");
    p_SetPixelFormat = (BOOL (WINAPI *)(HDC, int,
                                        const PIXELFORMATDESCRIPTOR *))
        (void *)GetProcAddress(WinGdi, "SetPixelFormat");
    p_RegisterClassA = (ATOM (WINAPI *)(const WNDCLASSA *))
        (void *)GetProcAddress(WinUser, "RegisterClassA");
    p_CreateWindowExA = (HWND (WINAPI *)(DWORD, LPCSTR, LPCSTR, DWORD, int,
                                         int, int, int, HWND, HMENU,
                                         HINSTANCE, LPVOID))
        (void *)GetProcAddress(WinUser, "CreateWindowExA");
    p_DestroyWindow = (BOOL (WINAPI *)(HWND))
        (void *)GetProcAddress(WinUser, "DestroyWindow");
    p_GetDC = (HDC (WINAPI *)(HWND))(void *)GetProcAddress(WinUser, "GetDC");
    p_ReleaseDC = (int (WINAPI *)(HWND, HDC))
        (void *)GetProcAddress(WinUser, "ReleaseDC");
    p_DefWindowProcA = (LRESULT (WINAPI *)(HWND, UINT, WPARAM, LPARAM))
        (void *)GetProcAddress(WinUser, "DefWindowProcA");

    if (p_wglGetProcAddress == NULL || p_wglCreateContext == NULL
        || p_wglMakeCurrent == NULL || p_wglDeleteContext == NULL
        || p_ChoosePixelFormat == NULL || p_SetPixelFormat == NULL
        || p_RegisterClassA == NULL || p_CreateWindowExA == NULL
        || p_DestroyWindow == NULL || p_GetDC == NULL || p_ReleaseDC == NULL
        || p_DefWindowProcA == NULL) {
        fprintf(stderr, "pc-gpu3d: gl refused -- opengl32, gdi32 or user32"
                        " is missing core entry points\n");
        return -1;
    }

    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = gl_win_proc;
    wc.hInstance = inst;
    wc.lpszClassName = "pcGpu3dGl";
    /* A second registration answers zero and is not an error worth telling
     * apart: the window below is what says whether this worked. */
    p_RegisterClassA(&wc);
    WinWnd = p_CreateWindowExA(0, "pcGpu3dGl", "pc-gpu3d", WS_OVERLAPPED,
                               0, 0, 16, 16, NULL, NULL, inst, NULL);
    if (WinWnd == NULL || (WinDc = p_GetDC(WinWnd)) == NULL) {
        fprintf(stderr, "pc-gpu3d: gl refused -- no window to hang a device"
                        " context on\n");
        gl_win_down();
        return -1;
    }

    memset(&pfd, 0, sizeof pfd);
    pfd.nSize = sizeof pfd;
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    pfd.cStencilBits = 8;
    pf = p_ChoosePixelFormat(WinDc, &pfd);
    if (pf == 0 || !p_SetPixelFormat(WinDc, pf, &pfd)) {
        fprintf(stderr, "pc-gpu3d: gl refused -- no pixel format on this"
                        " device supports OpenGL\n");
        gl_win_down();
        return -1;
    }

    WinRc = p_wglCreateContext(WinDc);
    if (WinRc == NULL || !p_wglMakeCurrent(WinDc, WinRc)) {
        fprintf(stderr, "pc-gpu3d: gl refused -- a context would not come"
                        " up on that pixel format\n");
        gl_win_down();
        return -1;
    }

    p_glGetString = (const unsigned char *(GLCALL *)(unsigned))
        gl_sym("glGetString");
    version = p_glGetString != NULL ? p_glGetString(GL_VERSION) : NULL;
    if (version != NULL) {
        sscanf((const char *)version, "%d.%d", &major, &minor);
    }
    /* 3.3 is the floor the renderer is written to: framebuffer objects, two
     * colour attachments, integer textures, and the shading language the
     * shaders name. Under it is Microsoft's software renderer or a machine
     * whose driver never arrived, and both are a soft run, not a failure. */
    if (major * 100 + minor < 303) {
        fprintf(stderr, "pc-gpu3d: gl refused -- this machine's OpenGL is"
                        " \"%s\" and the renderer needs 3.3\n",
                version != NULL ? (const char *)version : "(none)");
        gl_win_down();
        return -1;
    }
    if (gl_sym_all() != 0) {
        gl_win_down();
        return -1;
    }
    /* wglGetProcAddress is not a promise the function works: some drivers
     * answer an address for a name their context does not implement. So
     * the invalidate is taken only where the context says it has it, 4.3
     * or the ARB extension, and a NULL is only a frame that stores its
     * depth (the immediate-mode desktop GPU this path runs on does not
     * care either way). */
    if (major * 100 + minor < 403) {
        const unsigned char *ex = p_glGetString(GL_EXTENSIONS);

        if (ex == NULL
            || strstr((const char *)ex, "GL_ARB_invalidate_subdata") == NULL) {
            p_glInvalidateFramebuffer = NULL;
        }
    }
    InitializeCriticalSection(&KeepLock);

    /* MIN and MAX have been blend equations in core OpenGL since 1.4, so a
     * context this file accepted has them; the extension string the other
     * host reads for it is an OpenGL ES spelling that desktop drivers do
     * not carry, and reading it here would take the DS's own alpha rule
     * away from every Windows player. */
    GlHaveMaxBlend = 1;
    renderer = p_glGetString(GL_RENDERER);
    fprintf(stderr, "pc-gpu3d: gl context up -- WGL, %s, %s\n",
            renderer != NULL ? (const char *)renderer : "(renderer unknown)",
            version != NULL ? (const char *)version : "(version unknown)");
    return 0;
}
#endif

static int gl_context_up(void)
{
#if defined(_WIN32)
    return gl_context_up_win();
#else
    EGLConfig cfg;
    EGLint ncfg = 0, major = 0, minor = 0;
    static const EGLint want[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
        EGL_NONE
    };
    static const EGLint ctxattr[] = { EGL_CONTEXT_CLIENT_VERSION, 3,
                                      EGL_NONE };
    static const EGLint pbattr[] = { EGL_WIDTH, 64, EGL_HEIGHT, 64,
                                     EGL_NONE };
    const unsigned char *renderer = NULL, *version = NULL;

#if defined(__ANDROID__)
    /*
     * A FLAT dlopen IS THE RIGHT ONE HERE, for the same reason the separate
     * namespace is right on the desktop. What makes interposition dangerous
     * above is that this binary EXPORTS the DS SDK's time(); the Android
     * build exports exactly one symbol, because pc/Makefile.android's
     * EXPORTS writes a version script whose local is `*` and an app names
     * only ANativeActivity_onCreate. The SDK's time() is not visible to
     * libEGL here, so there is nothing to isolate the driver from -- and
     * bionic has neither dlmopen nor dlinfo to do it with.
     */
    GlLibEgl = dlopen(GL_EGL_SONAME, RTLD_NOW | RTLD_LOCAL);
#else
    GlLibEgl = dlmopen(LM_ID_NEWLM, GL_EGL_SONAME, RTLD_NOW | RTLD_LOCAL);
#endif
    if (GlLibEgl == NULL) {
        fprintf(stderr, "pc-gpu3d: gl refused -- no %s for this"
                        " ABI (%s)\n", GL_EGL_SONAME, dlerror());
        return -1;
    }

    p_eglGetProcAddress = (void *(*)(const char *))
        dlsym(GlLibEgl, "eglGetProcAddress");
    p_eglGetDisplay = (EGLDisplay (*)(void *))
        dlsym(GlLibEgl, "eglGetDisplay");
    p_eglInitialize = (EGLBoolean (*)(EGLDisplay, EGLint *, EGLint *))
        dlsym(GlLibEgl, "eglInitialize");
    p_eglBindAPI = (EGLBoolean (*)(EGLenum))dlsym(GlLibEgl, "eglBindAPI");
    p_eglChooseConfig = (EGLBoolean (*)(EGLDisplay, const EGLint *,
                                        EGLConfig *, EGLint, EGLint *))
        dlsym(GlLibEgl, "eglChooseConfig");
    p_eglCreateContext = (EGLContext (*)(EGLDisplay, EGLConfig, EGLContext,
                                         const EGLint *))
        dlsym(GlLibEgl, "eglCreateContext");
    p_eglCreatePbufferSurface = (EGLSurface (*)(EGLDisplay, EGLConfig,
                                                const EGLint *))
        dlsym(GlLibEgl, "eglCreatePbufferSurface");
    p_eglMakeCurrent = (EGLBoolean (*)(EGLDisplay, EGLSurface, EGLSurface,
                                       EGLContext))
        dlsym(GlLibEgl, "eglMakeCurrent");
    p_eglTerminate = (EGLBoolean (*)(EGLDisplay))
        dlsym(GlLibEgl, "eglTerminate");
    p_eglQueryString = (const char *(*)(EGLDisplay, EGLint))
        dlsym(GlLibEgl, "eglQueryString");

    if (p_eglGetDisplay == NULL || p_eglInitialize == NULL
        || p_eglBindAPI == NULL || p_eglChooseConfig == NULL
        || p_eglCreateContext == NULL || p_eglMakeCurrent == NULL
        || p_eglTerminate == NULL) {
        fprintf(stderr, "pc-gpu3d: gl refused -- libEGL is missing core"
                        " entry points\n");
        return -1;
    }

    /* Mesa's surfaceless platform, and only Mesa's. Android's EGL answers
     * eglGetProcAddress for extensions it does not implement, so asking it
     * for a surfaceless display can hand back one that will not initialize
     * -- and the failure below returns rather than falling through to the
     * default display, which on that host is the one that works. */
#if !defined(__ANDROID__)
    if (p_eglGetProcAddress != NULL) {
        p_eglGetPlatformDisplayEXT =
            (EGLDisplay (*)(EGLenum, void *, const EGLint *))
            p_eglGetProcAddress("eglGetPlatformDisplayEXT");
    }
#endif
    if (p_eglGetPlatformDisplayEXT != NULL) {
        GlDpy = p_eglGetPlatformDisplayEXT(EGL_PLATFORM_SURFACELESS_MESA,
                                           NULL, NULL);
    }
    if (GlDpy == NULL) {
        GlDpy = p_eglGetDisplay(NULL);      /* EGL_DEFAULT_DISPLAY */
    }
    if (GlDpy == NULL || !p_eglInitialize(GlDpy, &major, &minor)) {
        fprintf(stderr, "pc-gpu3d: gl refused -- no EGL display would"
                        " initialize (surfaceless, then default)\n");
        GlDpy = NULL;
        return -1;
    }

    if (!p_eglBindAPI(EGL_OPENGL_ES_API)
        || !p_eglChooseConfig(GlDpy, want, &cfg, 1, &ncfg) || ncfg < 1
        || (GlCtx = p_eglCreateContext(GlDpy, cfg, NULL, ctxattr)) == NULL) {
        fprintf(stderr, "pc-gpu3d: gl refused -- EGL %d.%d is up but a"
                        " GLES3 context would not come\n", major, minor);
        p_eglTerminate(GlDpy);
        GlDpy = NULL;
        return -1;
    }

    /* Surfaceless first; a 64x64 pbuffer if the driver wants a surface.
     * The renderer draws to its own FBO either way. */
    if (!p_eglMakeCurrent(GlDpy, NULL, NULL, GlCtx)) {
        if (p_eglCreatePbufferSurface != NULL) {
            GlSurf = p_eglCreatePbufferSurface(GlDpy, cfg, pbattr);
        }
        if (GlSurf == NULL
            || !p_eglMakeCurrent(GlDpy, GlSurf, GlSurf, GlCtx)) {
            fprintf(stderr, "pc-gpu3d: gl refused -- the context would not"
                            " make current, surfaceless or pbuffer\n");
            p_eglTerminate(GlDpy);
            GlDpy = NULL;
            return -1;
        }
    }

#if defined(__ANDROID__)
    /* Flat again, and beside libEGL either way: bionic has one namespace,
     * and this is the same library the app's own window is already using. */
    GlLibGles = dlopen(GL_GLES_SONAME, RTLD_NOW | RTLD_LOCAL);
#else
    /* The SAME namespace as libEGL, found from its handle: glvnd
     * dispatches GLES calls to the current context through state the two
     * libraries share, and a copy in another namespace would not see it. */
    {
        Lmid_t lmid = 0;

        GlLibGles = dlinfo(GlLibEgl, RTLD_DI_LMID, &lmid) == 0
                  ? dlmopen(lmid, GL_GLES_SONAME, RTLD_NOW | RTLD_LOCAL)
                  : NULL;
    }
#endif
    if (GlLibGles == NULL || gl_sym_all() != 0) {
        if (GlLibGles == NULL) {
            fprintf(stderr, "pc-gpu3d: gl refused -- no %s in"
                            " the GL namespace\n", GL_GLES_SONAME);
        }
        p_eglMakeCurrent(GlDpy, NULL, NULL, NULL);
        p_eglTerminate(GlDpy);
        GlDpy = NULL;
        return -1;
    }

    renderer = p_glGetString(GL_RENDERER);
    version = p_glGetString(GL_VERSION);
    /* MIN and MAX are core blend equations from GLES 3.0 on, and a context
     * this path accepted is GLES3 (ctxattr asks for 3, the config for the
     * ES3 bit, and eglCreateContext refuses rather than hand back less), so
     * GL_EXT_blend_minmax is only the GLES2 spelling of something every
     * context here has. Reading it took the DS's alpha rule away on every
     * driver that no longer lists the old name -- the Windows path's
     * reasoning above, for the other API. */
    GlHaveMaxBlend = 1;
    fprintf(stderr, "pc-gpu3d: gl context up -- EGL %d.%d, %s, %s\n",
            major, minor,
            renderer != NULL ? (const char *)renderer : "(renderer unknown)",
            version != NULL ? (const char *)version : "(version unknown)");
    return 0;
#endif
}

/* ------------------------------------------------------------------ */
/* The renderer                                                        */
/* ------------------------------------------------------------------ */

static unsigned gl_shader(unsigned kind, const char *src)
{
    unsigned sh = p_glCreateShader(kind);
    int ok = 0;

    p_glShaderSource(sh, 1, &src, NULL);
    p_glCompileShader(sh);
    p_glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];

        p_glGetShaderInfoLog(sh, sizeof log, NULL, log);
        fprintf(stderr, "pc-gpu3d: gl shader did not compile: %s\n", log);
        return 0;
    }
    return sh;
}

/*
 * The main program: texture times vertex colour, both channels -- the survey
 * found modulation on 100%% of polygons in every scene, so the other three
 * shading modes are a per-frame refusal rather than shader variants
 * nobody measured. An untextured polygon binds the white texel, which
 * modulates to the vertex colour exactly. The discard is the DS's own
 * alpha-zero rule: an index-zero texel disappears rather than painting
 * black (the alpha TEST register never arms in this game -- surveyed).
 */
static int gl_program_up(void)
{
    static const char *kVert =
        GLSL_VERSION
        "in vec4 aPos;\n"
        "in vec4 aCol;\n"
        "in vec2 aTex;\n"
        "out vec4 vCol;\n"
        "out vec2 vTex;\n"
        "void main() {\n"
        "  gl_Position = aPos;\n"
        "  vCol = aCol;\n"
        "  vTex = aTex;\n"
        "}\n";
    /*
     * THE DS's OWN MODULATE, IN INTEGERS, because the float shortcut was
     * measured and it is not a shortcut: texture2D(...) * vCol left one
     * six-bit step on nearly every mid-tone pixel of every textured
     * surface -- 50 M pixels of the first diffed run, a dim green ocean
     * over the whole town -- since the DS computes ((t+1)*(v+1)-1)>>6
     * and float multiplication rounds the other way across the mid-range
     * (t = v = 32: DS 17, float 16). So the texel's six bits and the
     * ramp's nine are recovered, the DS's expression is evaluated as
     * written, and the result is expanded exactly the way the landing's
     * >>2 inverts. The vertex ramp arrives at its full nine bits
     * (FinalColor / 511) and is cut to six per PIXEL, matching the
     * software interpolator, which carries the ramp fine and truncates
     * at the pixel too. Alpha is the same shape in five bits, and the
     * discard is the DS's alpha-zero rule.
     *
     * Alpha leaves as (a5 + 1) / 32, not a5 / 31: the DS blends a
     * translucent pixel as (src * (a + 1) + dst * (31 - a)) >> 5, and
     * SRC_ALPHA / ONE_MINUS_SRC_ALPHA are exactly those weights only when
     * the alpha in the unit is (a + 1) / 32 -- a / 31 left every shadowed
     * pixel of the town two six-bit steps light. The pack pass and the
     * combine shader's texel3d() are the decode.
     *
     * The second output is the pixel's opaque polygon ID for the final
     * pass, uId.x, with uId.y the alpha the blend unit sees for it: 1 on
     * an opaque draw (written), 0 on a blended one (kept -- the DS's ID
     * under a translucent pixel is the opaque one beneath).
     */
    static const char *kFrag =
        GLSL_VERSION
        "precision highp float;\n"
        "in vec4 vCol;\n"
        "in vec2 vTex;\n"
        /* highp on every sampler whose texel is decoded as t * 255.0: the
         * GLSL ES default for a sampler is lowp, and a driver that takes it
         * at its word returns fewer bits than the byte the arithmetic
         * recovers (desktop GLSL accepts the qualifier and ignores it). */
        "uniform highp sampler2D uTex;\n"
        "uniform vec2 uId;\n"
        "uniform float uCut;\n"
        "layout(location = 0) out vec4 oCol;\n"
        "layout(location = 1) out vec4 oId;\n"
        "void main() {\n"
        "  vec4 t = texture(uTex, vTex);\n"
        "  vec3 t6 = floor(floor(t.rgb * 255.0 + 0.5) / 4.0 + 0.001);\n"
        "  vec3 v6 = floor(floor(vCol.rgb * 511.0 + 0.5) / 8.0 + 0.001);\n"
        "  vec3 c6 = floor(((t6 + 1.0) * (v6 + 1.0) - 1.0) / 64.0"
        " + 0.001);\n"
        "  float t5 = floor(floor(t.a * 255.0 + 0.5) / 8.0 + 0.001);\n"
        "  float p5 = floor(vCol.a * 31.0 + 0.5);\n"
        "  float a5 = floor(((t5 + 1.0) * (p5 + 1.0) - 1.0) / 32.0"
        " + 0.001);\n"
        "  if (a5 < 0.5 || t.a < uCut) discard;\n"
        "  vec3 rgb = (c6 * 4.0 + floor(c6 / 16.0 + 0.001)) / 255.0;\n"
        "  oCol = vec4(rgb, (a5 + 1.0) / 32.0);\n"
        "  oId = vec4(uId.x, 0.0, 0.0, uId.y);\n"
        "}\n";
    unsigned vs, fs;
    int ok = 0;

    vs = gl_shader(GL_VERTEX_SHADER, kVert);
    fs = gl_shader(GL_FRAGMENT_SHADER, kFrag);
    if (vs == 0 || fs == 0) {
        return -1;
    }
    Prog = p_glCreateProgram();
    p_glAttachShader(Prog, vs);
    p_glAttachShader(Prog, fs);
    p_glBindAttribLocation(Prog, 0, "aPos");
    p_glBindAttribLocation(Prog, 1, "aCol");
    p_glBindAttribLocation(Prog, 2, "aTex");
    p_glLinkProgram(Prog);
    p_glGetProgramiv(Prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512];

        p_glGetProgramInfoLog(Prog, sizeof log, NULL, log);
        fprintf(stderr, "pc-gpu3d: gl program did not link: %s\n", log);
        return -1;
    }
    p_glUseProgram(Prog);
    p_glUniform1i(p_glGetUniformLocation(Prog, "uTex"), 0);
    UId = p_glGetUniformLocation(Prog, "uId");
    p_glUniform2f(UId, 1.0f, 0.0f);
    UCut = p_glGetUniformLocation(Prog, "uCut");
    p_glUniform1f(UCut, 0.0f);
    return 0;
}

/*
 * EDGE MARKING AS THE DS's OWN FINAL PASS, over the planes the main pass
 * left: the DS marks a drawn pixel when any of its four neighbours holds
 * a different OPAQUE polygon ID and lies further away (pc_gpu3d_soft.c
 * scanline_final_pass_full), the border cells holding the clear's ID and
 * depth. Here that is one full-screen draw reading the picture, the ID
 * plane and the depth texture, writing the frame's target: the rule as
 * written, on the buffers the picture was really drawn into.
 *
 * It replaced the 3DS's neighbour-describing offset draw (the opaque
 * geometry slid one pixel over, four directions, depth and stencil, then
 * drawn again to test -- eight passes of the scene), which was most of
 * the producer's time at 4x and marked the polygon's inner boundary
 * rather than the edge pixel the DS fills (see the outline lines in the
 * frame walk).
 *
 * The marked pixel takes the table colour blended 17/32 into its own
 * when anti-aliasing is on (coverage 16, the value the DS's marking
 * leaves for the AA pass), flat when it is off. The DS blends against
 * the pixel UNDER the edge, which this producer never has; the diff's
 * blend class carries that.
 *
 * THE DS's FOG comes after the marking, as the hardware runs them
 * (scanline_final_pass_full): each pixel whose fog flag is set leans toward
 * the fog colour (or only its alpha, DISP3DCNT bit 6) by the density table
 * at its depth. The flag rides the ID plane in bit 6 -- an ID is six bits --
 * written by an opaque draw and kept through a blended one; the DS clears a
 * translucent pixel's flag when the polygon over it has none, which a blend
 * that keeps the plane cannot do, so a fogless translucent polygon over a
 * fogged pixel stays fogged here (none such measured in Snowpoint). The
 * depth is the DS's own value back from the depth plane: depth x 0xFFFFFF
 * on a Z frame, WNear / depth on a W frame (gl_vertex's two rules). The
 * clear's pixels take the clear's flag and depth (ClearAttr1 bit 15,
 * ClearAttr2), so a fogged frame's void is the fog, as on the DS.
 */
static int gl_post_up(void)
{
    static const char *kVert =
        GLSL_VERSION
        "layout(location = 0) in vec2 aPos;\n"
        "void main() { gl_Position = vec4(aPos, 0.0, 1.0); }\n";
    static const char *kFrag =
        GLSL_VERSION
        "precision highp float;\n"
        "precision highp int;\n"
        "uniform highp sampler2D uCol;\n"
        "uniform highp sampler2D uIdT;\n"
        "uniform highp sampler2D uDep;\n"
        "uniform vec3 uEdge[8];\n"
        "uniform int uClearId;\n"
        "uniform float uClearZ;\n"
        "uniform int uReversed;\n"
        "uniform float uMix;\n"
        "uniform int uMark;\n"
        "uniform int uGradeOn;\n"
        "uniform vec4 uGrade;\n"
        "uniform float uBand;\n"
        "uniform int uFogOn;\n"
        "uniform int uFogT[34];\n"
        "uniform int uFogOff;\n"
        "uniform int uFogShift;\n"
        "uniform vec4 uFogCol;\n"
        "uniform int uFogAlpha;\n"
        "uniform int uClearFog;\n"
        "uniform int uClearDs;\n"
        "uniform float uWNear;\n"
        "uniform int uGlowN;\n"
        "uniform vec4 uGlowP[" GL3D_STR(GL3D_LAMPS) "];\n"
        "uniform vec3 uGlowC[" GL3D_STR(GL3D_LAMPS) "];\n"
        "uniform float uGlowTap;\n"
        "uniform float uGlowGain;\n"
        "out vec4 oCol;\n"
        /* The plane's raw value: an ID in bits 0-5, the fog flag in bit 6,
         * 255 where only the clear stands. */
        "int rawAt(ivec2 g) {\n"
        "  return int(texelFetch(uIdT, g, 0).r * 255.0 + 0.5);\n"
        "}\n"
        "int idAt(ivec2 g) {\n"
        "  int r = rawAt(g);\n"
        "  return r == 255 ? 255 : (r & 63);\n"
        "}\n"
        /* The DS's depth value at a depth-plane sample. */
        "uint dsDepth(float z) {\n"
        "  if (uReversed != 0)\n"
        "    return z > 0.0 ? uint(min(uWNear / z, 16777215.0)) : 16777215u;\n"
        "  return uint(clamp(z, 0.0, 1.0) * 16777215.0 + 0.5);\n"
        "}\n"
        /* calculate_fog_density, whole: 0..128. */
        "float fogDensity(uint z) {\n"
        "  uint id = 0u, fr = 0u;\n"
        "  if (z >= uint(uFogOff)) {\n"
        "    z = ((z - uint(uFogOff)) >> 2) << uint(uFogShift);\n"
        "    id = z >> 17;\n"
        "    if (id >= 32u) { id = 32u; fr = 0u; } else fr = z & 0x1FFFFu;\n"
        "  }\n"
        "  uint d = (uint(uFogT[int(id)]) * (0x20000u - fr)"
        " + uint(uFogT[int(id) + 1]) * fr) >> 17;\n"
        "  return d >= 127u ? 128.0 : float(d);\n"
        "}\n"
        /* The blend on the colour (unless alpha-only) and on the five-bit
         * alpha, in the DS's own integers (six bits a channel, the sum
         * truncated by 128), leaving the plane as (a + 1) / 32. */
        "vec4 fogged(vec4 c, uint z) {\n"
        "  uint d = uint(fogDensity(z));\n"
        "  if (uFogAlpha == 0) {\n"
        "    uvec3 s6 = uvec3(c.rgb * 255.0 + 0.5) >> 2;\n"
        "    uvec3 o6 = (uvec3(uFogCol.rgb) * d + s6 * (128u - d)) >> 7;\n"
        "    c.rgb = vec3((o6 << 2) | (o6 >> 4)) / 255.0;\n"
        "  }\n"
        "  uint a5 = uint(max(floor(c.a * 32.0 + 0.5) - 1.0, 0.0));\n"
        "  a5 = (uint(uFogCol.a) * d + a5 * (128u - d)) >> 7;\n"
        "  c.a = float(a5 + 1u) / 32.0;\n"
        "  return c;\n"
        "}\n"
        /* The grade: a white balance whose gains are scaled back to the
         * pixel's own luma (so warm and cool move hue, not brightness),
         * saturation about that luma, then the lift toward white. */
        "vec3 grade(vec3 c) {\n"
        "  const vec3 Y = vec3(0.299, 0.587, 0.114);\n"
        "  vec3 w = vec3(1.0 + uGrade.x, 1.0 + uGrade.y, 1.0 - uGrade.x);\n"
        "  c *= w / dot(w, Y);\n"
        "  c = mix(vec3(dot(c, Y)), c, uGrade.z);\n"
        "  c += uGrade.w * (1.0 - c);\n"
        "  return clamp(c, 0.0, 1.0);\n"
        "}\n"
        /* The lamps' halos (GlowOn): each a soft disc of the lamp's colour
         * round its bulb, as much of it as five taps of the depth plane
         * round the bulb say is in sight, laid on as a screen so a lit
         * pixel saturates toward white rather than clipping. */
        "vec3 glowAt(vec2 f) {\n"
        "  vec3 add = vec3(0.0);\n"
        "  ivec2 sz = textureSize(uDep, 0) - 1;\n"
        "  for (int i = 0; i < uGlowN; i++) {\n"
        "    vec2 d = (f - uGlowP[i].xy) / uGlowP[i].w;\n"
        "    float r2 = dot(d, d);\n"
        "    if (r2 >= 1.0) continue;\n"
        "    float seen = 0.0;\n"
        "    for (int t = 0; t < 5; t++) {\n"
        "      vec2 o = t == 0 ? vec2(0.0) : t == 1 ? vec2(uGlowTap, 0.0)"
        " : t == 2 ? vec2(-uGlowTap, 0.0) : t == 3 ? vec2(0.0, uGlowTap)"
        " : vec2(0.0, -uGlowTap);\n"
        "      ivec2 q = clamp(ivec2(uGlowP[i].xy + o), ivec2(0), sz);\n"
        "      float z = texelFetch(uDep, q, 0).r;\n"
        "      seen += (uReversed != 0 ? z <= uGlowP[i].z : z >= uGlowP[i].z)"
        " ? 0.2 : 0.0;\n"
        "    }\n"
        "    float k = 1.0 - r2;\n"
        "    add += uGlowC[i] * (seen * k * k * (0.35 + 0.65 * k));\n"
        "  }\n"
        "  return add;\n"
        "}\n"
        "vec3 glowed(vec3 c) {\n"
        "  if (uGlowN == 0) return c;\n"
        "  vec3 a = clamp(glowAt(gl_FragCoord.xy) * uGlowGain, 0.0, 1.0);\n"
        "  return 1.0 - (1.0 - c) * (1.0 - a);\n"
        "}\n"
        "void main() {\n"
        "  ivec2 g = ivec2(gl_FragCoord.xy);\n"
        "  vec4 c = texelFetch(uCol, g, 0);\n"
        "  int raw = rawAt(g);\n"
        "  if (raw == 255) {\n"
        "    if (c.a > 0.0) c.rgb = glowed(c.rgb);\n"
        "    if (uFogOn != 0 && uClearFog != 0) c = fogged(c, uint(uClearDs));\n"
        "    oCol = c;\n"
        "    return;\n"
        "  }\n"
        "  int id = raw & 63;\n"
        "  float z = texelFetch(uDep, g, 0).r;\n"
        "  ivec2 sz = textureSize(uIdT, 0);\n"
        /* Each direction is walked to the first pixel of another ID, up
         * to the band; at a band of one that is the four neighbours, the
         * DS's rule exactly. */
        "  float cov = 0.0;\n"
        "  int reach = int(ceil(uBand));\n"
        "  for (int d = 0; d < 4 && uMark != 0; d++) {\n"
        "    ivec2 st = d == 0 ? ivec2(-1, 0) : d == 1 ? ivec2(1, 0)"
        " : d == 2 ? ivec2(0, -1) : ivec2(0, 1);\n"
        "    for (int k = 1; k <= 8 && k <= reach; k++) {\n"
        "      ivec2 n = g + st * k;\n"
        "      int nid; float nz;\n"
        "      if (n.x < 0 || n.y < 0 || n.x >= sz.x || n.y >= sz.y) {\n"
        "        nid = uClearId; nz = uClearZ;\n"
        "      } else {\n"
        "        nid = idAt(n); if (nid == 255) nid = uClearId;\n"
        "        nz = texelFetch(uDep, n, 0).r;\n"
        "      }\n"
        "      if (id != nid) {\n"
        "        if (uReversed != 0 ? z > nz : z < nz)\n"
        "          cov = max(cov, clamp(uBand - float(k - 1), 0.0, 1.0));\n"
        "        break;\n"
        "      }\n"
        "    }\n"
        "  }\n"
        "  if (cov > 0.0) c.rgb = mix(c.rgb, uEdge[id >> 3],"
        " cov < 1.0 ? uMix * cov : uMix);\n"
        "  c.rgb = glowed(c.rgb);\n"
        "  if (uFogOn != 0 && (raw & 64) != 0) c = fogged(c, dsDepth(z));\n"
        "  if (uGradeOn != 0) c.rgb = grade(c.rgb);\n"
        "  oCol = c;\n"
        "}\n";
    unsigned vs, fs;
    int ok = 0;

    vs = gl_shader(GL_VERTEX_SHADER, kVert);
    fs = gl_shader(GL_FRAGMENT_SHADER, kFrag);
    if (vs == 0 || fs == 0) {
        return -1;
    }
    PostProg = p_glCreateProgram();
    p_glAttachShader(PostProg, vs);
    p_glAttachShader(PostProg, fs);
    p_glLinkProgram(PostProg);
    p_glGetProgramiv(PostProg, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512];

        p_glGetProgramInfoLog(PostProg, sizeof log, NULL, log);
        fprintf(stderr, "pc-gpu3d: gl edge program did not link: %s\n",
                log);
        return -1;
    }
    p_glUseProgram(PostProg);
    p_glUniform1i(p_glGetUniformLocation(PostProg, "uCol"), 0);
    p_glUniform1i(p_glGetUniformLocation(PostProg, "uIdT"), 1);
    p_glUniform1i(p_glGetUniformLocation(PostProg, "uDep"), 2);
    UEdge = p_glGetUniformLocation(PostProg, "uEdge");
    UClearId = p_glGetUniformLocation(PostProg, "uClearId");
    UClearZ = p_glGetUniformLocation(PostProg, "uClearZ");
    UReversed = p_glGetUniformLocation(PostProg, "uReversed");
    UMix = p_glGetUniformLocation(PostProg, "uMix");
    UMark = p_glGetUniformLocation(PostProg, "uMark");
    UGradeOn = p_glGetUniformLocation(PostProg, "uGradeOn");
    UGrade = p_glGetUniformLocation(PostProg, "uGrade");
    UBand = p_glGetUniformLocation(PostProg, "uBand");
    UFogOn = p_glGetUniformLocation(PostProg, "uFogOn");
    UFogT = p_glGetUniformLocation(PostProg, "uFogT");
    UFogOff = p_glGetUniformLocation(PostProg, "uFogOff");
    UFogShift = p_glGetUniformLocation(PostProg, "uFogShift");
    UFogCol = p_glGetUniformLocation(PostProg, "uFogCol");
    UFogAlpha = p_glGetUniformLocation(PostProg, "uFogAlpha");
    UClearFog = p_glGetUniformLocation(PostProg, "uClearFog");
    UClearDs = p_glGetUniformLocation(PostProg, "uClearDs");
    UPostWNear = p_glGetUniformLocation(PostProg, "uWNear");
    UGlowN = p_glGetUniformLocation(PostProg, "uGlowN");
    UGlowP = p_glGetUniformLocation(PostProg, "uGlowP");
    UGlowC = p_glGetUniformLocation(PostProg, "uGlowC");
    UGlowTap = p_glGetUniformLocation(PostProg, "uGlowTap");
    UGlowGain = p_glGetUniformLocation(PostProg, "uGlowGain");
    p_glUniform1i(UGlowN, 0);
    p_glUniform1i(UMark, 1);
    p_glUniform1i(UGradeOn, 0);
    p_glUniform1f(UBand, 1.0f);
    p_glUniform1i(UFogOn, 0);
    p_glUseProgram(Prog);
    return 0;
}

/*
 * THE STORAGE AT THE GRID: the colour texture, the scratch picture, the ID
 * and depth-stencil planes and the readback buffer, all RndW x RndH, and
 * the viewport with them. Called for the first grid from gl_fbo_up() and
 * again from pc_gpu3d_gl_frame() every time the grid moves -- see the
 * note there for why it moves at all. The objects are made once; only
 * their storage is respecified here, which is what GL's resize is.
 *
 * Depth is a 24-bit texture with the stencil packed beside it (a GLES3
 * format, always there), because the final pass reads it.
 */
static int gl_grid_apply(void)
{
    unsigned status, err;
    int guard = 0;

    /* Whatever an earlier call left in the error flag is not this one's:
     * the frame's own check owns it. Cleared so the check after the
     * storage below answers for the storage alone. */
    while (p_glGetError() != GL_NO_ERROR && ++guard < 16) {
    }

    p_glBindTexture(GL_TEXTURE_2D, FboTex);
    p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, RndW, RndH, 0, GL_RGBA,
                   GL_UNSIGNED_BYTE, NULL);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    p_glBindTexture(GL_TEXTURE_2D, ScratchTex);
    p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, RndW, RndH, 0, GL_RGBA,
                   GL_UNSIGNED_BYTE, NULL);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    p_glBindTexture(GL_TEXTURE_2D, PackTex);
    p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, RndW, RndH, 0, GL_RGBA,
                   GL_UNSIGNED_BYTE, NULL);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    p_glBindTexture(GL_TEXTURE_2D, IdTex);
    p_glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, RndW, RndH, 0, GL_RED,
                   GL_UNSIGNED_BYTE, NULL);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    p_glBindTexture(GL_TEXTURE_2D, DepthTex);
    p_glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH24_STENCIL8_OES, RndW, RndH, 0,
                   GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, NULL);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    /* the water's copy of the depth plane, the same shape */
    p_glBindTexture(GL_TEXTURE_2D, WaterDepthTex);
    p_glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH24_STENCIL8_OES, RndW, RndH, 0,
                   GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, NULL);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    {
        static const unsigned kNone[1] = { GL_NONE };

        p_glBindFramebuffer(GL_FRAMEBUFFER, WaterFbo);
        p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT,
                                 GL_TEXTURE_2D, WaterDepthTex, 0);
        p_glDrawBuffers(1, kNone);
    }

    p_glBindFramebuffer(GL_FRAMEBUFFER, Fbo);
    p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                             GL_TEXTURE_2D, FboTex, 0);
    p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1,
                             GL_TEXTURE_2D, 0, 0);
    p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT,
                             GL_TEXTURE_2D, DepthTex, 0);
    FboEdge = -1;                       /* the next frame sets its mode */

    status = p_glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        fprintf(stderr, "pc-gpu3d: gl refused -- the framebuffer is"
                        " incomplete (0x%X) at %d x %d\n", status, RndW,
                        RndH);
        return -1;
    }
    /* A texture the driver could not find memory for is still complete to
     * look at -- it is the error flag that says so (GL_OUT_OF_MEMORY), and
     * left unread it would refuse every frame after as a gl-error. */
    err = p_glGetError();
    if (err != GL_NO_ERROR) {
        fprintf(stderr, "pc-gpu3d: gl refused -- the grid's storage did not"
                        " come (0x%X) at %d x %d\n", err, RndW, RndH);
        return -1;
    }
    p_glViewport(0, 0, RndW, RndH);
    return 0;
}

/*
 * THE KEPT RING AT A NEW GRID, after gl_grid_apply() has the rest of the
 * storage there: the bank the old grid's frames are not in is (re)made at
 * the new grid, and new frames go to it from now on. The old bank is left
 * standing -- its frames are what a presenter gets until the first frame at
 * the new grid is published -- and only a slot of the bank being remade,
 * if it is still the latest (two grids in a row with no frame between),
 * stops being acquirable; its storage goes with the respecification, and a
 * presenter that bound it keeps its own copy alive by itself.
 */
static void keep_grid(void)
{
    static const EGLint attrs[] = { EGL_GL_TEXTURE_LEVEL_KHR, 0, EGL_NONE };
    int b, i;

    if (!KeepOn) {
        return;
    }
    b = KeepBankLive[KeepBank] ? KeepBank ^ 1 : KeepBank;
    keep_lock();
    for (i = 0; i < KEEP_SLOTS; i++) {
        if (KeepSlotBank[i] == b && KeepDone[i] != NULL) {
            /* A frame of the bank about to be remade: nobody may take it. */
            KeepSlotSerial[i] = 0u;
            if (KeepLatest == i) {
                KeepLatest = -1;
            }
        }
    }
    keep_unlock();
    for (i = 0; i < KEEP_SLOTS; i++) {
        if (KeepImg[b][i] != NULL) {
            p_eglDestroyImageKHR(GlDpy, KeepImg[b][i]);
            KeepImg[b][i] = NULL;
        }
        if (KeepTex[b][i] == 0) {
            p_glGenTextures(1, &KeepTex[b][i]);
        }
        p_glBindTexture(GL_TEXTURE_2D, KeepTex[b][i]);
        p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, RndW, RndH, 0, GL_RGBA,
                       GL_UNSIGNED_BYTE, NULL);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        KeepImg[b][i] = p_eglCreateImageKHR(GlDpy, GlCtx,
                                            EGL_GL_TEXTURE_2D_KHR,
                                            (void *)(uintptr_t)KeepTex[b][i],
                                            attrs);
        if (KeepImg[b][i] == NULL) {
            fprintf(stderr, "pc-gpu3d: keep stood down -- no EGLImage"
                            " for a %d x %d slot; the run lands its"
                            " frames\n", RndW, RndH);
            keep_lock();
            KeepOn = 0;
            KeepLatest = -1;
            keep_unlock();
            return;
        }
    }
    keep_lock();
    KeepBank = b;
    KeepBankLive[b] = 1;
    KeepSerial++;
    if (KeepSerial == 0u) {
        KeepSerial = 1u;                /* 0 is "no frame" to the page */
    }
    KeepW = RndW;
    KeepH = RndH;
    keep_unlock();
}

/*
 * THE LANDING'S OWN PASS, and it is here because the landing used to be a
 * loop over every pixel on the CPU.
 *
 * A frame leaves the renderer as eight bits a channel and the rasterizer's
 * rows want the DS's six (and five of alpha), so something has to fold one
 * into the other. Doing it a pixel at a time cost 1.58 ms a frame at 4x on
 * a GTX 1050 Ti -- a third of everything the producer spent -- for
 * arithmetic a GPU does for nothing, in the pass it is already making. So
 * the fold is a full-screen draw into a target of its own and the read
 * lands the finished bytes straight in the rows, with no copy and no loop
 * between (glPixelStorei carries the rows' stride).
 *
 * The arithmetic is the shift and gl_a8()'s inverse, written out in GLSL:
 * an exact round trip, so the diff instrument's verdict is the same to
 * the pixel before and after (measured, twice). It is a pass of its own
 * rather than an output of the main or the final program because those two
 * also feed keep mode and the combine shader the presenter runs, and those
 * want the eight bits.
 */
static int gl_pack_up(void)
{
    static const char *kVert =
        GLSL_VERSION
        "layout(location = 0) in vec2 aPos;\n"
        "void main() { gl_Position = vec4(aPos, 0.0, 1.0); }\n";
    static const char *kFrag =
        GLSL_VERSION
        "precision highp float;\n"
        "uniform highp sampler2D uSrc;\n"
        "out vec4 oCol;\n"
        "void main() {\n"
        "  vec4 t = texelFetch(uSrc, ivec2(gl_FragCoord.xy), 0);\n"
        "  vec3 c6 = floor(floor(t.rgb * 255.0 + 0.5) / 4.0);\n"
        "  float a8 = floor(t.a * 255.0 + 0.5);\n"
        "  float a5 = max(floor((a8 * 32.0 + 127.0) / 255.0) - 1.0, 0.0);\n"
        "  oCol = vec4(c6 / 255.0, a5 / 255.0);\n"
        "}\n";
    unsigned vs, fs;
    int ok = 0;

    vs = gl_shader(GL_VERTEX_SHADER, kVert);
    fs = gl_shader(GL_FRAGMENT_SHADER, kFrag);
    if (vs == 0 || fs == 0) {
        return -1;
    }
    PackProg = p_glCreateProgram();
    p_glAttachShader(PackProg, vs);
    p_glAttachShader(PackProg, fs);
    p_glLinkProgram(PackProg);
    p_glGetProgramiv(PackProg, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512];

        p_glGetProgramInfoLog(PackProg, sizeof log, NULL, log);
        fprintf(stderr, "pc-gpu3d: the pack program did not link: %s\n", log);
        return -1;
    }
    p_glUseProgram(PackProg);
    p_glUniform1i(p_glGetUniformLocation(PackProg, "uSrc"), 0);
    return 0;
}

/* The FBO, built at the first frame on whatever grid the run has then;
 * gl_grid_apply() sizes it, and sizes it again when the grid moves. */
static int gl_fbo_up(void)
{
    RndW = pc_gpu3d_gl_grid_w();
    RndH = pc_gpu3d_gl_grid_h();

    /* Verts holds the fans and then the edge fill behind them (copied
     * in per frame, one set of attribute pointers): seven times the fan
     * limit, since a polygon of n vertices is n - 2 triangles and n
     * edges of six vertices each. */
    Verts = (float *)malloc(sizeof *Verts * GL3D_VF * GL3D_MAX_VERTS * 7u);
    FillVerts = (float *)malloc(sizeof *FillVerts * GL3D_VF * GL3D_MAX_VERTS
                                * 6u);
    TexScratch = (uint32_t *)malloc(sizeof *TexScratch
                                    * PC_GLTEX_MAX_TEXELS);
    if (Verts == NULL || FillVerts == NULL || TexScratch == NULL) {
        fprintf(stderr, "pc-gpu3d: gl refused -- no memory for the frame"
                        " buffers (%d x %d)\n", RndW, RndH);
        return -1;
    }

    p_glGenTextures(1, &FboTex);
    p_glGenTextures(1, &ScratchTex);
    p_glGenTextures(1, &PackTex);
    p_glGenFramebuffers(1, &PackFbo);
    p_glGenBuffers(1, &VertVbo);
    p_glGenBuffers(1, &CastVbo);
    p_glGenBuffers(2, PackPbo);
    PboFilled = 0;
    PboW = 0;
    PboH = 0;
    p_glGenTextures(1, &IdTex);
    p_glGenTextures(1, &DepthTex);
    p_glGenTextures(1, &WaterDepthTex);
    p_glGenFramebuffers(1, &Fbo);
    p_glGenFramebuffers(1, &PostFbo);
    p_glGenFramebuffers(1, &WaterFbo);
    if (gl_grid_apply() != 0) {
        return -1;
    }
    keep_grid();

    /* The white texel: an untextured polygon is its vertex colour, and
     * modulating by exact white is the identity. */
    {
        static const unsigned char kWhite[4] = { 255, 255, 255, 255 };

        p_glGenTextures(1, &WhiteTex);
        p_glBindTexture(GL_TEXTURE_2D, WhiteTex);
        p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA,
                       GL_UNSIGNED_BYTE, kWhite);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }

    if (gl_program_up() != 0 || gl_post_up() != 0 || gl_pack_up() != 0) {
        return -1;
    }
    {
        const char *fv = getenv("PC_GPU3D_FILTER");

        FilterOn = 0;
        if (fv != NULL && strcmp(fv, "world") == 0) {
            void *g = gl_sym("glGenerateMipmap");
            void *t = gl_sym("glTexParameterf");
            void *f = gl_sym("glGetFloatv");

            if (g == NULL || t == NULL || f == NULL) {
                fprintf(stderr, "pc-gpu3d: this host's GL has no %s; the"
                                " world's textures stay nearest\n",
                        g == NULL ? "glGenerateMipmap"
                        : t == NULL ? "glTexParameterf" : "glGetFloatv");
            } else {
                const unsigned char *exts = p_glGetString(GL_EXTENSIONS);

                memcpy(&p_glGenerateMipmap, &g, sizeof g);
                memcpy(&p_glTexParameterf, &t, sizeof t);
                memcpy(&p_glGetFloatv, &f, sizeof f);
                FilterAniso = 1.0f;
                if (exts != NULL
                    && strstr((const char *)exts,
                              "texture_filter_anisotropic") != NULL) {
                    p_glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT,
                                  &FilterAniso);
                    if (FilterAniso > 16.0f) FilterAniso = 16.0f;
                    if (FilterAniso < 1.0f) FilterAniso = 1.0f;
                }
                FilterOn = 1;
                fprintf(stderr, "pc-gpu3d: the world's textures are filtered"
                                " -- trilinear, anisotropy x%.0f; sprites stay"
                                " nearest (PC_GPU3D_FILTER=world)\n",
                        FilterAniso);
            }
        } else if (fv != NULL && fv[0] != '\0' && strcmp(fv, "off") != 0) {
            fprintf(stderr, "pc-gpu3d: PC_GPU3D_FILTER=%s is not off or world;"
                            " the textures stay nearest\n", fv);
        }
    }
    {
        const char *ov = getenv("PC_GPU3D_OUTLINE");
        float w = 0.0f;

        OutlineW = 0.0f;
        if (ov != NULL && strcmp(ov, "1") == 0) {
            OutlineW = 1.0f;
        } else if (ov != NULL && sscanf(ov, "%f", &w) == 1 && w >= 0.25f
                   && w <= 2.0f) {
            OutlineW = w;
        } else if (ov != NULL && ov[0] != '\0' && strcmp(ov, "0") != 0) {
            fprintf(stderr, "pc-gpu3d: PC_GPU3D_OUTLINE=%s is not 0, 1 or a"
                            " width 0.25..2; the outlines stay one pixel\n",
                    ov);
        }
        if (OutlineW > 0.0f) {
            fprintf(stderr, "pc-gpu3d: the game's outlines are %.2f of the"
                            " DS's pixel wide at every scale"
                            " (PC_GPU3D_OUTLINE)\n", OutlineW);
        }
    }
    {
        const char *lm = getenv("PC_GPU3D_LIGHT");

        LightMode = 0;
        if (lm != NULL && lm[0] != '\0' && strcmp(lm, "vanilla") != 0) {
            if (strcmp(lm, "soft") == 0) {
                LightMode = 1;
            } else if (strcmp(lm, "full") == 0) {
                LightMode = 2;
            } else {
                fprintf(stderr, "pc-gpu3d: PC_GPU3D_LIGHT=%s is not vanilla,"
                                " soft or full; drawing vanilla\n", lm);
            }
        }
        if (LightMode != 0 && gl_program_lit_up() != 0) {
            fprintf(stderr, "pc-gpu3d: the lit program is refused; drawing"
                            " vanilla\n");
            LightMode = 0;
        }
        if (LightMode == 2 && gl_shadow_up() != 0) {
            fprintf(stderr, "pc-gpu3d: the shadow map is refused; lighting"
                            " soft\n");
            LightMode = 1;
        }
        if (LightMode == 2) {
            const char *sv = getenv("PC_GPU3D_SUN");
            float x, y, z;

            if (sv != NULL && sscanf(sv, "%f,%f,%f", &x, &y, &z) == 3
                && x * x + y * y + z * z > 0.01f) {
                Sun[0] = x; Sun[1] = y; Sun[2] = z;
                SunFixed = 1;
            } else if (sv != NULL && sv[0] != '\0') {
                fprintf(stderr, "pc-gpu3d: PC_GPU3D_SUN=%s is not x,y,z;"
                                " the sun rides the clock\n", sv);
            }
        }
        if (LightMode != 0) {
            const char *dl = getenv("PC_GPU3D_DAYLIGHT");
            float a, s;

            if (dl != NULL && sscanf(dl, "%f,%f", &a, &s) == 2
                && a >= 0.0f && s >= 0.0f) {
                DayScale[0] = a;
                DayScale[1] = s;
            } else if (dl != NULL && dl[0] != '\0') {
                fprintf(stderr, "pc-gpu3d: PC_GPU3D_DAYLIGHT=%s is not A,S;"
                                " the table stands\n", dl);
            }
            {
                const char *lp = getenv("PC_GPU3D_LAMPS");

                LampsOn = !(lp != NULL && lp[0] == '0');
                lp = getenv("PC_GPU3D_GLOW");
                GlowOn = LampsOn && !(lp != NULL && lp[0] == '0');
                if (GlowOn && lp != NULL && lp[0] != '\0') {
                    float gg = (float)atof(lp);

                    if (gg > 0.0f && gg <= 4.0f) {
                        GlowGain = gg;
                    } else {
                        fprintf(stderr, "pc-gpu3d: PC_GPU3D_GLOW=%s is not 0"
                                        " or a strength to 4; %.2f stands\n",
                                lp, (double)GlowGain);
                    }
                }
                lp = getenv("PC_GPU3D_WATER");
                WaterOn = !(lp != NULL && lp[0] == '0');
                lp = getenv("PC_GPU3D_WEATHER");
                WeatherOn = !(lp != NULL && lp[0] == '0');
                lp = getenv("PC_GPU3D_RIM");
                RimOn = !(lp != NULL && lp[0] == '0');
                lp = getenv("PC_GPU3D_SOFTSHADOW");
                if (lp != NULL && lp[0] != '\0') {
                    SoftOn = lp[0] != '0';
                }
                lp = getenv("PC_GPU3D_FOAM");
                FoamOn = !(lp != NULL && lp[0] == '0');
                lp = getenv("PC_GPU3D_WIND");
                WindOn = !(lp != NULL && lp[0] == '0');
                lp = getenv("PC_GPU3D_CLOUDS");
                if (lp != NULL && lp[0] != '\0') {
                    float c, st;

                    if (sscanf(lp, "%f,%f", &c, &st) == 2 && c >= 0.0f
                        && c <= 1.0f && st >= 0.0f && st <= 1.0f) {
                        CloudCov = c;
                        CloudStr = st;
                    } else if (strcmp(lp, "0") == 0 || strcmp(lp, "1") == 0) {
                        CloudsOn = lp[0] == '1';
                    } else {
                        fprintf(stderr, "pc-gpu3d: PC_GPU3D_CLOUDS=%s is not"
                                        " 0, 1 or C,S; clouds stay on\n", lp);
                    }
                }
                lp = getenv("PC_LAMPS_VIEW");
                if (lp != NULL && atoi(lp) == 2) {
                    LampsOn = 0;        /* the atlas tags every material */
                }
                lp = getenv("PC_GPU3D_LAMPS_MAX");
                if (lp != NULL && lp[0] != '\0') {
                    int m = atoi(lp);

                    if (m >= 1 && m <= GL3D_LAMPS) {
                        LampsMax = m;
                        fprintf(stderr, "pc-gpu3d: at most %d lamp(s) a frame"
                                        " (PC_GPU3D_LAMPS_MAX)\n", m);
                    } else {
                        fprintf(stderr, "pc-gpu3d: PC_GPU3D_LAMPS_MAX=%s is not"
                                        " 1..%d; %d stands\n",
                                lp, GL3D_LAMPS, LampsMax);
                    }
                }
            }
            fprintf(stderr, "pc-gpu3d: lighting %s -- every lit polygon per"
                            " pixel from the game's own lights, and outdoors"
                            " the hour's daylight on every pixel (ambient x"
                            " %.2f, sun x %.2f); the map's lamps %s\n",
                    LightMode == 2 ? "full" : "soft", DayScale[0], DayScale[1],
                    LampsOn ? "light the night" : "are off (PC_GPU3D_LAMPS=0)");
            if (LampsOn) {
                fprintf(stderr, "pc-gpu3d: a lit lamp %s\n",
                        GlowOn ? "glows round its bulb (PC_GPU3D_GLOW=0 to"
                                 " compare)"
                               : "has no glow (PC_GPU3D_GLOW=0)");
            }
            if (LightMode == 2) {
                fprintf(stderr, "pc-gpu3d: the sun's shadows are %s\n",
                        SoftOn ? "crisp at the caster and softer as they fall"
                                 " (PC_GPU3D_SOFTSHADOW=0 for the 3x3 window)"
                               : "a 3x3 window (PC_GPU3D_SOFTSHADOW=1 to"
                                 " soften them by distance)");
            }
            fprintf(stderr, "pc-gpu3d: people %s\n",
                    RimOn ? "catch a rim of the sun's or a lamp's light from"
                            " dusk to dawn (PC_GPU3D_RIM=0 to compare)"
                          : "have no rim light (PC_GPU3D_RIM=0)");
            fprintf(stderr, "pc-gpu3d: the wind %s\n",
                    WindOn ? "moves the trees' crowns and the tall grass"
                             " (PC_GPU3D_WIND=0 to compare)"
                           : "is still (PC_GPU3D_WIND=0)");
            fprintf(stderr, "pc-gpu3d: the weather %s\n",
                    WeatherOn ? "lies on the ground: rain wets it, snow"
                                " whitens what faces up, sand tints it"
                                " (PC_GPU3D_WEATHER=0 to compare)"
                              : "stays in the sky (PC_GPU3D_WEATHER=0)");
            if (WaterOn) {
                fprintf(stderr, "pc-gpu3d: the water %s\n",
                        FoamOn ? "foams along its shores and throws the sun's"
                                 " lines on its shallows (PC_GPU3D_FOAM=0 to"
                                 " compare)"
                               : "has no foam (PC_GPU3D_FOAM=0)");
            }
            if (!WaterOn) {
                fprintf(stderr, "pc-gpu3d: the water is the DS's"
                                " (PC_GPU3D_WATER=0)\n");
            }
            if (CloudsOn) {
                fprintf(stderr, "pc-gpu3d: clouds -- %.0f%% of the sky, each"
                                " taking %.0f%% of the sun off the ground"
                                " under it\n",
                        CloudCov * 100.0f, CloudStr * 100.0f);
            } else {
                fprintf(stderr, "pc-gpu3d: no clouds (PC_GPU3D_CLOUDS=0)\n");
            }
            {
                const char *gv = getenv("PC_GPU3D_GRADE");
                float g[4];

                GradeOn = !(gv != NULL && strcmp(gv, "0") == 0);
                if (gv != NULL && sscanf(gv, "%f,%f,%f,%f", &g[0], &g[1],
                                         &g[2], &g[3]) == 4) {
                    memcpy(GradeFix, g, sizeof GradeFix);
                    GradeFixed = 1;
                    fprintf(stderr, "pc-gpu3d: the world's grade is fixed at"
                                    " temperature %+.3f, tint %+.3f,"
                                    " saturation %.3f, lift %.3f"
                                    " (PC_GPU3D_GRADE)\n",
                            g[0], g[1], g[2], g[3]);
                } else if (gv != NULL && gv[0] != '\0'
                           && strcmp(gv, "0") != 0 && strcmp(gv, "1") != 0) {
                    fprintf(stderr, "pc-gpu3d: PC_GPU3D_GRADE=%s is not 0, 1"
                                    " or T,G,S,L; the host's grade stands\n",
                            gv);
                } else if (!GradeOn) {
                    fprintf(stderr, "pc-gpu3d: the world is not graded"
                                    " (PC_GPU3D_GRADE=0)\n");
                }
            }
        }
        /* The geometry engine keeps its casters only for a shadow pass. */
        pc_gpu3d_casters(LightMode != 0);   /* the lamps need them too */
    }

    /* The standing state: no dither (the readback must be the arithmetic,
     * not a pattern), no culling (pc_gpu3d.c already applied the facing
     * bits when it built the polygon -- culling again removes an
     * arbitrary subset, the 3DS's ground-vanishing lesson), no scissor. */
    p_glDisable(GL_DITHER);
    p_glDisable(GL_CULL_FACE);
    p_glDisable(GL_SCISSOR_TEST);
    p_glViewport(0, 0, RndW, RndH);
    p_glActiveTexture(GL_TEXTURE0);
    return 0;
}

/*
 * A DS image as a GL texture object, decoded through the proved converter
 * and uploaded -- once per frame per image, the generation being the
 * frame's own latch. Returns the slot, or -1 (too big, or a frame past
 * the slot count).
 */
static int gl_texture(uint32_t texparam, uint32_t texpal)
{
    uint32_t key = texparam & PC_GLTEX_KEY_MASK;
    int i, slot = -1;

    for (i = 0; i < GL3D_TEX_SLOTS; i++) {
        if (TexCache[i].name != 0 && TexCache[i].key == key
            && TexCache[i].pal == texpal) {
            slot = i;
            break;
        }
        if (slot < 0 && (TexCache[i].name == 0 || TexCache[i].gen != TexGen)) {
            slot = i;
        }
    }
    if (slot < 0) {
        return -1;
    }
    if (TexCache[slot].name != 0 && TexCache[slot].key == key
        && TexCache[slot].pal == texpal && TexCache[slot].gen == TexGen) {
        return slot;                /* converted earlier this frame */
    }

    if (pc_gltex_convert(TexScratch, texparam, texpal) != 0) {
        return -1;
    }
    if (FilterOn) {
        /* A mip chain is a whole pass over the image, and the cache
         * converts every image every frame: an image that came out the same
         * as the one this slot already holds keeps its upload and its mips
         * (measured: llvmpipe could not finish a 3,200-frame station run in
         * five minutes regenerating them). */
        uint32_t h = 2166136261u;
        unsigned i, nt = pc_gltex_width(texparam) * pc_gltex_height(texparam);

        for (i = 0; i < nt; i++) h = (h ^ TexScratch[i]) * 16777619u;
        if (TexCache[slot].name != 0 && TexCache[slot].key == key
            && TexCache[slot].pal == texpal && TexCache[slot].sum == h) {
            TexCache[slot].gen = TexGen;
            return slot;
        }
        TexCache[slot].sum = h;
    }
    if (TexCache[slot].name == 0) {
        p_glGenTextures(1, &TexCache[slot].name);
    }
    TexCache[slot].key = key;
    TexCache[slot].pal = texpal;
    TexCache[slot].gen = TexGen;
    TexCache[slot].w = (int)pc_gltex_width(texparam);
    TexCache[slot].h = (int)pc_gltex_height(texparam);
    if (FilterOn) {
        pc_gltex_dilate(TexScratch, (unsigned)TexCache[slot].w,
                        (unsigned)TexCache[slot].h, 4);
    }
    p_glBindTexture(GL_TEXTURE_2D, TexCache[slot].name);
    p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, TexCache[slot].w,
                   TexCache[slot].h, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                   TexScratch);
    if (FilterOn) {
        p_glGenerateMipmap(GL_TEXTURE_2D);
    }
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    return slot;
}

static unsigned gl_wrap(int mode)
{
    return mode == PC_GLTEX_WRAP_CLAMP ? GL_CLAMP_TO_EDGE
         : mode == PC_GLTEX_WRAP_MIRROR ? GL_MIRRORED_REPEAT : GL_REPEAT;
}

/*
 * One vertex into the array -- 3ds_pica3d.c's transform, GL flavour. The
 * divide is undone before it happens: (ndc * w, z, w), so the GPU's own
 * divide recovers the screen position the DS computed and interpolates
 * every attribute against the same w the DS used.
 *
 * THE SAMPLE POINT IS +15/32 OF A PIXEL, NOT +1/2: the software
 * rasterizer evaluates a span at integer x and y, a GPU at the pixel's
 * centre, so the geometry slides to put the DS's sample under the centre
 * -- and exactly half would land every edge of this game's integer
 * vertices on a centre, a tie the two machines break opposite ways (the
 * pilot swept it: 15/32 is where the difference flattens).
 *
 * DS y stays DOWN: DS row 0 maps to GL's BOTTOM window row, so the
 * readback's row order is the DS's own and nothing flips anywhere.
 * Winding flips with it, and culling is off, so nothing cares.
 *
 * DEPTH IS TWO PROBLEMS AND THE POLYGON SAYS WHICH: a Z-buffer polygon's
 * FinalZ is screen-linear on both machines and goes out scaled to the
 * window; a W-buffer polygon's is the renormalized W, which no GPU
 * interpolates perspective-correctly on request -- but 1/W is
 * screen-linear, so 1/W is fed and the frame's test runs reversed
 * (GL_GREATER, clear at 0).
 */
static void gl_wind_offset(float *o, const PcGxVertex *v, double w);

static int gl_vertex(float *o, const PcGxPolygon *p, unsigned i, int texW,
                     int texH, double ox, double oy)
{
    const PcGxVertex *v = p->Vertices[i];
    double w, ndcx, ndcy, depth;
    uint32_t alpha;

    if (v == NULL) {
        return -1;
    }
    w = (double)p->FinalW[i];
    if (w == 0.0) {
        /* The geometry engine nails a zero-W corner to the top-left; a
         * triangle through it is not drawn (the 3DS rule). */
        return -1;
    }

    ndcx = (2.0 * ((double)v->FinalPosition[0] + SampleOff + ox)
            / (double)RndW) - 1.0;
    ndcy = (2.0 * ((double)v->FinalPosition[1] + SampleOff + oy)
            / (double)RndH) - 1.0;

    if (p->WBuffer) {
        double fw = (double)p->FinalZ[i];

        depth = fw > 0.0 ? WNear / fw : 1.0;
        if (depth > 1.0) {
            depth = 1.0;
        }
    } else {
        depth = (double)p->FinalZ[i] / 16777215.0;
    }

    o[0] = (float)(ndcx * w);
    o[1] = (float)(ndcy * w);
    o[2] = (float)((2.0 * depth - 1.0) * w);
    o[3] = (float)w;
    if (CurWind != 0) {
        gl_wind_offset(o, v, w);
    }

    /*
     * FinalColor is (c5 << 4) + 0xF -- a NINE-bit ramp, and it goes out
     * whole: the software interpolator carries all nine bits between
     * vertices and cuts to six at the pixel, so cutting here would ramp
     * coarser than the oracle (and dividing the raw field by 63 is the
     * pilot's largest finding: every lit surface saturates white). The
     * shader does the per-pixel >> 3. Alpha rides in the vertex so a
     * change of alpha is not a change of state; 0 is wireframe, which
     * this game never draws (surveyed), and is expressed opaque.
     */
    alpha = (p->Attr >> 16) & 0x1Fu;
    o[4] = (float)v->FinalColor[0] / 511.0f;
    o[5] = (float)v->FinalColor[1] / 511.0f;
    o[6] = (float)v->FinalColor[2] / 511.0f;
    o[7] = alpha == 0u ? 1.0f : (float)alpha / 31.0f;

    /* 1/16-texel units to a fraction of the image. Row 0 of the converted
     * image is DS texel row 0 and GL's v = 0 samples the first row
     * uploaded, so nothing flips here either. */
    o[8] = (float)v->TexCoords[0] / (16.0f * (float)texW);
    o[9] = (float)v->TexCoords[1] / (16.0f * (float)texH);

    /* The lighting pass's half, carried always (the vanilla program never
     * reads it): view position in the DS's units, the normal with its lit
     * flag, the material, and which light set and mask this polygon had. */
    o[10] = (float)v->ViewPos[0] / 4096.0f;
    o[11] = (float)v->ViewPos[1] / 4096.0f;
    o[12] = (float)v->ViewPos[2] / 4096.0f;
    if (CurFootOn) {
        /* A sprite is in shadow at its feet or not at all: a quad facing
         * the camera is edge-on to the sun, and tested pixel by pixel it
         * came out as a ring of light around a dark figure. */
        o[10] = CurFoot[0];
        o[11] = CurFoot[1];
        o[12] = CurFoot[2];
    }
    o[13] = (float)v->Normal[0] / 512.0f;
    o[14] = (float)v->Normal[1] / 512.0f;
    o[15] = (float)v->Normal[2] / 512.0f;
    o[16] = v->Lit ? 1.0f : 0.0f;
    o[17] = (float)p->MatDiffuse[0] / 31.0f;
    o[18] = (float)p->MatDiffuse[1] / 31.0f;
    o[19] = (float)p->MatDiffuse[2] / 31.0f;
    o[20] = (float)p->MatAmbient[0] / 31.0f;
    o[21] = (float)p->MatAmbient[1] / 31.0f;
    o[22] = (float)p->MatAmbient[2] / 31.0f;
    o[23] = (float)p->MatSpecular[0] / 31.0f;
    o[24] = (float)p->MatSpecular[1] / 31.0f;
    o[25] = (float)p->MatSpecular[2] / 31.0f;
    o[26] = (float)p->MatEmission[0] / 31.0f;
    o[27] = (float)p->MatEmission[1] / 31.0f;
    o[28] = (float)p->MatEmission[2] / 31.0f;
    o[29] = (float)CurLightSet;
    o[30] = (float)CurLightMask;
    /* a sprite (bit 0, lit from above) and the material's lamp kind or
     * atlas index (from bit 1) share the last float */
    o[31] = (CurBill ? 1.0f : 0.0f) + 2.0f * (float)p->Lamp;
    return 0;
}

/* The polygon's four lights as one of this frame's few distinct sets: the
 * field sets them once for the map, so a frame holds one or two. Past the
 * table the last set stands in, which is a wrong light on a polygon
 * rather than a refused frame. */
static int gl_light_set(const PcGxPolygon *p)
{
    float d[4][3], c[4][3];
    int i, k;

    for (i = 0; i < 4; i++) {
        for (k = 0; k < 3; k++) {
            d[i][k] = (float)p->LightDir[i][k] / 512.0f;
            c[i][k] = (float)p->LightColor[i][k] / 31.0f;
        }
    }
    for (i = 0; i < LightSetN; i++) {
        if (memcmp(LightDir[i], d, sizeof d) == 0
            && memcmp(LightCol[i], c, sizeof c) == 0) {
            return i;
        }
    }
    if (LightSetN >= GL3D_LIGHT_SETS) {
        return GL3D_LIGHT_SETS - 1;
    }
    memcpy(LightDir[LightSetN], d, sizeof d);
    memcpy(LightCol[LightSetN], c, sizeof c);
    return LightSetN++;
}

/*
 * The lit program. The DS's colour pipeline is kept exactly for an unlit
 * polygon (vCol modulates the texel as the vanilla shader does, in floats
 * here); a lit one recomputes the DS's own equation per pixel -- emission,
 * then per enabled light the diffuse against N.L, the ambient, and a
 * specular -- with a Blinn-Phong highlight in place of the shininess
 * table, the half vector against the DS's viewer at +z, and the light
 * vectors as the geometry engine stores them (pointing at the light).
 */
static int gl_program_lit_up(void)
{
    static const char *kVert =
        GLSL_VERSION
        "in vec4 aPos;\n"
        "in vec4 aCol;\n"
        "in vec2 aTex;\n"
        "in vec3 aView;\n"
        "in vec4 aNrm;\n"
        "in vec3 aMatD;\n"
        "in vec3 aMatA;\n"
        "in vec3 aMatS;\n"
        "in vec3 aMatE;\n"
        "in vec3 aLight;\n"
        "out vec4 vCol;\n"
        "out vec2 vTex;\n"
        "out vec3 vView;\n"
        "out vec4 vNrm;\n"
        "out vec3 vMatD;\n"
        "out vec3 vMatA;\n"
        "out vec3 vMatS;\n"
        "out vec3 vMatE;\n"
        "flat out vec3 vLight;\n"
        "void main() {\n"
        "  gl_Position = aPos;\n"
        "  vCol = aCol;\n"
        "  vTex = aTex;\n"
        "  vView = aView;\n"
        "  vNrm = aNrm;\n"
        "  vMatD = aMatD;\n"
        "  vMatA = aMatA;\n"
        "  vMatS = aMatS;\n"
        "  vMatE = aMatE;\n"
        "  vLight = aLight;\n"
        "}\n";
    static const char *kFrag =
        GLSL_VERSION
        "precision highp float;\n"
        "precision highp int;\n"
        "in vec4 vCol;\n"
        "in vec2 vTex;\n"
        "in vec3 vView;\n"
        "in vec4 vNrm;\n"
        "in vec3 vMatD;\n"
        "in vec3 vMatA;\n"
        "in vec3 vMatS;\n"
        "in vec3 vMatE;\n"
        "flat in vec3 vLight;\n"
        "uniform highp sampler2D uTex;\n"
        "uniform vec2 uId;\n"
        "uniform vec3 uLDir[32];\n"
        "uniform vec3 uLCol[32];\n"
        "uniform mat4 uSMat;\n"
        "uniform highp sampler2DShadow uShadow;\n"
        "uniform highp sampler2D uShadowRaw;\n"
        "uniform vec2 uShSoft;\n"
        "const vec2 kDisk[16] = vec2[16](\n"
        "  vec2(-0.942, -0.399), vec2(0.946, -0.769), vec2(-0.094, -0.929),"
        " vec2(0.345, 0.294),\n"
        "  vec2(-0.916, 0.458), vec2(-0.815, -0.879), vec2(-0.383, 0.277),"
        " vec2(0.975, 0.756),\n"
        "  vec2(0.443, -0.975), vec2(0.537, -0.474), vec2(-0.265, -0.419),"
        " vec2(0.792, 0.191),\n"
        "  vec2(-0.242, 0.997), vec2(-0.814, 0.914), vec2(0.200, 0.786),"
        " vec2(0.144, -0.141));\n"
        "uniform int uShOn;\n"
        /* One over the map's edge, a uniform rather than a constant in the
         * source because the map's size follows hd3d and the level moves
         * under a running game (PC_HD3D_DYNAMIC). */
        "uniform float uShTexel;\n"
        "uniform float uCut;\n"
        "uniform int uShView;\n"
        "uniform vec3 uAmb;\n"
        "uniform vec3 uSunCol;\n"
        "uniform vec3 uSunV;\n"
        "uniform vec4 uPL[" GL3D_STR(GL3D_LAMPS) "];\n"
        "uniform vec3 uPLCol[" GL3D_STR(GL3D_LAMPS) "];\n"
        "uniform int uPLN;\n"
        "uniform int uLampView;\n"
        "uniform highp sampler2D uWDep;\n"
        "uniform int uWDepOn;\n"
        "uniform float uWNear;\n"
        "uniform int uWaterOn;\n"
        "uniform vec4 uCloud;\n"
        "uniform mat4 uCloudM;\n"
        "uniform vec4 uWx;\n"
        "uniform vec2 uWind;\n"
        "uniform int uFoam;\n"
        "uniform float uRim;\n"
        "uniform float uWZa;\n"
        "uniform float uWZb;\n"
        "layout(location = 0) out vec4 oCol;\n"
        "layout(location = 1) out vec4 oId;\n"
        /* Value noise on an integer lattice that repeats every 64 cells of
         * the coarsest octave, so the wind's offset can wrap at exactly that
         * period without a seam, and the hash is integer arithmetic, exact
         * on any GPU. */
        "float cloudHash(ivec2 c, int m) {\n"
        "  uvec2 q = uvec2(c & ivec2(m));\n"
        "  uint h = q.x * 0x8da6b343u ^ q.y * 0xd8163841u;\n"
        "  h = (h ^ (h >> 13)) * 0x5bd1e995u;\n"
        "  return float((h ^ (h >> 15)) & 0xffffu) / 65535.0;\n"
        "}\n"
        "float cloudNoise(vec2 p, int m) {\n"
        "  vec2 i = floor(p);\n"
        "  vec2 f = p - i;\n"
        "  ivec2 c = ivec2(i);\n"
        "  f = f * f * (3.0 - 2.0 * f);\n"
        "  return mix(mix(cloudHash(c, m), cloudHash(c + ivec2(1, 0), m), f.x),\n"
        "             mix(cloudHash(c + ivec2(0, 1), m),"
        " cloudHash(c + ivec2(1, 1), m), f.x), f.y);\n"
        "}\n"
        /* The weather on a lit colour `c` (see WeatherOn): N the view-space
         * normal, `day` the light on it, `tag` the material's kind. */
        "vec3 weather(vec3 c, vec3 N, vec3 day, float tag) {\n"
        "  vec3 wn = mat3(uCloudM) * N;\n"
        "  float up = wn.y / max(length(wn), 1e-4);\n"
        "  vec2 w = (uCloudM * vec4(vView, 1.0)).xz;\n"
        "  float lum = clamp(dot(day, vec3(0.299, 0.587, 0.114)), 0.0, 1.3);\n"
        "  bool water = tag == 4.0;\n"
        "  if (uWx.x > 0.0) {\n"
        "    float fl = smoothstep(0.55, 0.9, up);\n"
        "    float pud = water ? 1.0"
        " : smoothstep(0.56, 0.68, cloudNoise(w / 36.0 + 23.0, 255)) * fl;\n"
        "    if (!water) {\n"
        "      c *= 1.0 - uWx.x * (0.08 + 0.06 * fl);\n"
        "      c = mix(c, vec3(0.6, 0.66, 0.78) * lum, 0.45 * pud * uWx.x);\n"
        "    }\n"
        "    vec2 g = w / 9.0;\n"
        "    vec2 cell = floor(g), f = g - cell;\n"
        "    float h1 = cloudHash(ivec2(cell), 1023);\n"
        "    float h2 = cloudHash(ivec2(cell) + ivec2(41, 17), 1023);\n"
        "    float ph = fract(uWx.w * 1.3 + h1 * 7.0);\n"
        "    float d = length(f - (vec2(0.3) + 0.4 * vec2(h1, h2)));\n"
        "    float ring = (1.0 - smoothstep(0.0, 0.05, abs(d - ph * 0.3)))"
        " * (1.0 - ph);\n"
        "    ring = max(ring, 0.0);\n"
        "    c += vec3(0.6, 0.65, 0.75) * lum * ring * 0.6 * uWx.x"
        " * max(pud, 0.3 * fl);\n"
        "  }\n"
        "  if (uWx.y > 0.0 && !water) {\n"
        "    float n = cloudNoise(w / 5.0, 1023);\n"
        "    float cover = smoothstep(0.6, 0.95, up + 0.15 * (n - 0.5))"
        " * uWx.y;\n"
        "    vec3 snow = vec3(0.9, 0.93, 0.98) * (0.94 + 0.06 * n) * lum;\n"
        "    c = mix(c, max(c, snow), cover * 0.45);\n"
        "  }\n"
        "  if (uWx.z > 0.0) {\n"
        "    float y = dot(c, vec3(0.299, 0.587, 0.114));\n"
        "    c = mix(c, y * vec3(1.14, 1.0, 0.74), 0.4 * uWx.z);\n"
        "  }\n"
        "  return c;\n"
        "}\n"
        "void main() {\n"
        /* the wind in tall grass (kind 6): the game draws it flat, so
         * nothing stands up to lean; its blades step a texel down the wind
         * and back as each gust runs through the patch */
        "  vec2 uv = vTex;\n"
        "  if (uWind.x > 0.0 && floor(vLight.z / 2.0 + 0.001) == 6.0) {\n"
        "    vec2 wp = (uCloudM * vec4(vView, 1.0)).xz;\n"
        "    float al = dot(wp, vec2(0.924, 0.381));\n"
        "    float g = sin(uWind.y * 2.4 - al * 0.09)"
        " * (0.6 + 0.4 * sin(al * 0.021 - uWind.y * 0.8));\n"
        "    uv.x += floor(g * 1.4 + 0.5) / float(textureSize(uTex, 0).x);\n"
        "  }\n"
        "  vec4 t = texture(uTex, uv);\n"
        "  /* the surface's tangents, taken before any branch: a derivative"
        " inside one is undefined */\n"
        "  vec3 dvx = dFdx(vView);\n"
        "  vec3 dvy = dFdy(vView);\n"
        "  vec2 tdx = dFdx(vTex), tdy = dFdy(vTex);\n"
        "  /* and the receiver's depth in the shadow map, for the bias: the"
        " shadow's test below is behind a discard and two branches, so its"
        " fwidth is taken here, where every pixel of the quad still runs */\n"
        "  float shzw = fwidth((uSMat * vec4(vView, 1.0)).z * 0.5);\n"
        "  float t5 = floor(floor(t.a * 255.0 + 0.5) / 8.0 + 0.001);\n"
        "  float p5 = floor(vCol.a * 31.0 + 0.5);\n"
        "  float a5 = floor(((t5 + 1.0) * (p5 + 1.0) - 1.0) / 32.0"
        " + 0.001);\n"
        "  if (a5 < 0.5 || t.a < uCut) discard;\n"
        "  float sh = 1.0;\n"
        "  if (uShOn == 1) {\n"
        "    vec4 sc = uSMat * vec4(vView, 1.0);\n"
        "    vec3 s3 = sc.xyz * 0.5 + 0.5;\n"
        "    if (s3.x > 0.0 && s3.x < 1.0 && s3.y > 0.0 && s3.y < 1.0"
        " && s3.z < 1.0) {\n"
        "      if (uShView >= 2) {\n"
        "        /* diagnostics: 2 the receiver's depth in the map's range, 3 the"
        " map itself (sampled plain; the compare is left off for the run) */\n"
        "        float g = uShView == 2 ? s3.z : texture(uShadowRaw, s3.xy).r;\n"
        "        oCol = vec4(vec3(g), 1.0);\n"
        "        oId = vec4(uId.x, 0.0, 0.0, uId.y);\n"
        "        return;\n"
        "      }\n"
        "      float ts = uShTexel;\n"
        "      float bias = 0.006 + shzw * 2.0;\n"
        "      /* the floor is measured against flat ground with the sun down"
        " the view axis; the map's depth range is held in 64-unit steps so"
        " it stays the same distance from frame to frame */\n"
        "      float ref = s3.z - bias;\n"
        "      float lit = 0.0;\n"
        "      if (uShSoft.x > 0.0) {\n"
        /* the blockers within the widest penumbra, by raw depth */
        "        float bs = 0.0, bn = 0.0;\n"
        "        for (int i = 0; i < 16; i++) {\n"
        "          float z = texture(uShadowRaw, s3.xy + kDisk[i] * uShSoft.y * ts).r;\n"
        "          if (z < ref) { bs += z; bn += 1.0; }\n"
        "        }\n"
        "        if (bn < 0.5) {\n"
        "          lit = 1.0;\n"
        "        } else {\n"
        "          float pen = clamp((ref - bs / bn) * uShSoft.x, 1.0, uShSoft.y);\n"
        "          for (int i = 0; i < 16; i++)\n"
        "            lit += texture(uShadow, vec3(s3.xy + kDisk[i] * pen * ts, ref));\n"
        "          lit /= 16.0;\n"
        "        }\n"
        "        sh = lit;\n"
        "      } else {\n"
        "      for (int y = -1; y <= 1; y++) {\n"
        "        for (int x = -1; x <= 1; x++) {\n"
        "          lit += texture(uShadow, vec3(s3.xy + vec2(x, y) * ts, ref));\n"
        "        }\n"
        "      }\n"
        "      sh = lit / 9.0;\n"
        "      }\n"
        "    }\n"
        "  }\n"
        "  if (uShView == 1) {\n"
        "    oCol = vec4(vec3(sh), 1.0);\n"
        "    oId = vec4(uId.x, 0.0, 0.0, uId.y);\n"
        "    return;\n"
        "  }\n"
        "  /* the clouds: two octaves over the ground plane, in world"
        " units from uCloudM, a soft edge round each one */\n"
        "  float cl = 1.0;\n"
        "  if (uCloud.w > 0.0) {\n"
        "    vec2 g = ((uCloudM * vec4(vView, 1.0)).xz + uCloud.xy)"
        " / " GL3D_STR(GL3D_CLOUD_CELL) ".0;\n"
        "    float n = cloudNoise(g, 63) * 0.7 + cloudNoise(g * 2.0, 127)"
        " * 0.3;\n"
        "    float e = 1.0 - uCloud.z;\n"
        "    cl = 1.0 - uCloud.w * smoothstep(e - 0.12, e + 0.12, n);\n"
        "  }\n"
        "  sh *= cl;\n"
        "  /* THE HOUR'S DAYLIGHT (DayTab). A sprite is lit from above"
        " whatever way the sun is; a lit polygon has the DS's normal; an"
        " unlit one is flat, so its normal is the plane its view positions"
        " lie in, turned to face the camera, which is the side that is"
        " drawn. Wrapped N.S, so a face away from the sun keeps half. */\n"
        "  float bill = mod(vLight.z, 2.0);\n"
        "  float tag = floor(vLight.z / 2.0 + 0.001);\n"
        "  if (uLampView == 2) {\n"
        "    /* the material atlas: the tag as two six-bit channels the 2D"
        " compose keeps, R the high six bits and G the low six */\n"
        "    oCol = vec4(floor(tag / 64.0) / 63.0, mod(tag, 64.0) / 63.0, 0.5, 1.0);\n"
        "    oId = vec4(uId.x, 0.0, 0.0, uId.y);\n"
        "    return;\n"
        "  }\n"
        "  vec3 day;\n"
        "  vec3 Nv = vec3(0.0, 0.0, 1.0);\n"
        "  if (bill > 0.5) {\n"
        "    day = uAmb + uSunCol * (0.85 * sh);\n"
        "  } else {\n"
        "    vec3 Nd;\n"
        "    if (vNrm.w > 0.5) {\n"
        "      Nd = normalize(vNrm.xyz);\n"
        "    } else {\n"
        "      Nd = cross(dvx, dvy);\n"
        "      float nl = length(Nd);\n"
        "      Nd = nl > 0.0 ? Nd / nl : vec3(0.0, 0.0, 1.0);\n"
        "      if (dot(Nd, vView) > 0.0) Nd = -Nd;\n"
        "    }\n"
        "    day = uAmb + uSunCol * ((dot(Nd, uSunV) * 0.5 + 0.5) * sh);\n"
        "    Nv = Nd;\n"
        "  }\n"
        "  /* the lamps: a pool of light falling off to its radius */\n"
        "  vec3 lamps = vec3(0.0);\n"
        "  for (int i = 0; i < uPLN; i++) {\n"
        "    vec3 dl = vView - uPL[i].xyz;\n"
        "    float a = clamp(1.0 - dot(dl, dl) / (uPL[i].w * uPL[i].w), 0.0, 1.0);\n"
        "    lamps += uPLCol[i] * (a * a);\n"
        "  }\n"
        "  if (uLampView == 1) {\n"
        "    oCol = vec4(lamps, 1.0);\n"
        "    oId = vec4(uId.x, 0.0, 0.0, uId.y);\n"
        "    return;\n"
        "  }\n"
        "  day += lamps;\n"
        "  vec3 v;\n"
        "  vec3 lig;\n"
        "  if (vNrm.w > 0.5) {\n"
        "    vec3 N = normalize(vNrm.xyz);\n"
        "    int s = int(vLight.x + 0.5) * 4;\n"
        "    int mask = int(vLight.y + 0.5);\n"
        "    v = vMatE;\n"
        "    for (int i = 0; i < 4; i++) {\n"
        "      if ((mask & (1 << i)) == 0) continue;\n"
        "      vec3 L = normalize(uLDir[s + i]);\n"
        "      vec3 C = uLCol[s + i];\n"
        "      float d = max(dot(N, L), 0.0);\n"
        "      vec3 H = normalize(L + vec3(0.0, 0.0, 1.0));\n"
        "      float sp = d > 0.0 ? pow(max(dot(N, H), 0.0), 16.0) : 0.0;\n"
        "      v += C * (vMatA + vMatD * d + vMatS * sp);\n"
        "    }\n"
        "    v = min(v, vec3(1.0));\n"
        "    oCol = vec4(t.rgb * v * day, (a5 + 1.0) / 32.0);\n"
        "    lig = v * day;\n"
        "  } else {\n"
        "    vec3 t6 = floor(floor(t.rgb * 255.0 + 0.5) / 4.0 + 0.001);\n"
        "    vec3 v6 = floor(floor(vCol.rgb * 511.0 + 0.5) / 8.0 + 0.001);\n"
        "    vec3 c6 = floor(((t6 + 1.0) * (v6 + 1.0) - 1.0) / 64.0"
        " + 0.001);\n"
        "    vec3 rgb = (c6 * 4.0 + floor(c6 / 16.0 + 0.001)) / 255.0;\n"
        "    oCol = vec4(rgb * day, (a5 + 1.0) / 32.0);\n"
        "    lig = min(floor(vCol.rgb * 511.0 + 0.5) / 504.0, vec3(1.0)) * day;\n"
        "  }\n"
        "  if (uRim > 0.0 && bill > 0.5) {\n"
        /* one texel along the screen's x and y, whichever way the sprite's
         * texture runs (a flipped sprite runs it backwards) */
        "    vec2 tsz = vec2(textureSize(uTex, 0));\n"
        "    vec2 sx = tdx / max(length(tdx * tsz), 1e-4);\n"
        "    vec2 sy = tdy / max(length(tdy * tsz), 1e-4);\n"
        "    vec2 n = vec2(0.0);\n"
        "    for (int k = 1; k <= 2; k++) {\n"
        "      float w = k == 1 ? 1.0 : 0.6;\n"
        "      n.x += w * (step(uCut + 0.01, texture(uTex, uv - sx * float(k)).a)"
        " - step(uCut + 0.01, texture(uTex, uv + sx * float(k)).a));\n"
        "      n.y += w * (step(uCut + 0.01, texture(uTex, uv - sy * float(k)).a)"
        " - step(uCut + 0.01, texture(uTex, uv + sy * float(k)).a));\n"
        "    }\n"
        "    if (dot(n, n) > 0.0) {\n"
        /* the light's way across the screen and its colour: the sun's
         * (window y is the view's y turned over), and every lamp reaching
         * this sprite by its strength here */
        "      vec2 L = vec2(uSunV.x, -uSunV.y) * 0.6;\n"
        "      vec3 lc = uSunCol * 0.6 + vec3(0.25, 0.27, 0.35) * uRim;\n"
        "      for (int i = 0; i < uPLN; i++) {\n"
        "        vec3 dl = uPL[i].xyz - vView;\n"
        "        float a = clamp(1.0 - dot(dl, dl) / (uPL[i].w * uPL[i].w), 0.0, 1.0);\n"
        "        if (a > 0.0) {\n"
        "          L += normalize(vec2(dl.x, -dl.y) + 1e-4)"
        " * a * a * 3.0 * dot(uPLCol[i], vec3(0.333));\n"
        "          lc += uPLCol[i] * a * a * 2.0;\n"
        "        }\n"
        "      }\n"
        "      float ll = length(L);\n"
        "      if (ll > 1e-3) {\n"
        "        float r = dot(normalize(n), L / ll) * min(ll, 1.0) * uRim;\n"
        "        if (r > 0.0) oCol.rgb += min(lc, vec3(1.0)) * (0.5 * r);\n"
        "        else oCol.rgb *= 1.0 + 0.35 * r;\n"
        "      }\n"
        "    }\n"
        "  }\n"
        "  if (uWx.x + uWx.y + uWx.z > 0.0 && bill < 0.5)\n"
        "    oCol.rgb = weather(oCol.rgb, Nv, lig, tag);\n"
        "  if (uWaterOn == 1 && tag == 4.0) {\n"
        "    /* the water: the sun's glint where the texture is light, a"
        " tint toward the sky, and a shore where the ground is near */\n"
        "    /* a mirror's glint never comes: the sun would have to stand"
        " north and nearly overhead for this camera. So the sparkle is the"
        " sun's height on the texture's own brightest ripples. */\n"
        "    vec3 Nw = vec3(0.0, 0.75, 0.66);\n"
        "    float ripple = clamp((t.r + t.g + t.b) / 3.0, 0.0, 1.0);\n"
        "    float high = max(dot(Nw, uSunV), 0.0);\n"
        "    vec3 sky = uAmb * 0.6 + uSunCol * 0.5;\n"
        "    oCol.rgb = mix(oCol.rgb, sky, 0.12)"
        " + uSunCol * pow(ripple, 3.0) * high * 0.8 * cl;\n"
        "    if (uWDepOn != 0) {\n"
        "      float sd = texelFetch(uWDep, ivec2(gl_FragCoord.xy), 0).r;\n"
        "      float fw = -vView.z;\n"
        "      float sw = uWDepOn == 1 ? uWNear / max(sd, 1e-6)"
        " : uWZb / min(sd - uWZa, -1e-6);\n"
        "      float shore = clamp((sw - fw) / 1.5, 0.0, 1.0);\n"
        "      oCol.a *= mix(0.3, 1.0, shore);\n"
        /* FOAM AND CAUSTICS (PC_GPU3D_FOAM): `d` is how far under the
         * surface the ground is along the view. A band of foam breathes
         * in and out along the shore, broken by noise that drifts; in the
         * shallows the sun throws moving lines of light on the bed, which
         * go with the sun and the clouds (sh) and are nothing indoors or
         * at night. Positions are the world's, so walking does not slide
         * them. */
        "      if (uFoam != 0) {\n"
        "        float d = max(sw - fw, 0.0);\n"
        "        vec2 wp = (uCloudM * vec4(vView, 1.0)).xz;\n"
        "        float tt = uWx.w;\n"
        "        float lum = clamp(dot(lig, vec3(0.299, 0.587, 0.114)), 0.0, 1.2);\n"
        "        float sc = float(textureSize(uWDep, 0).y) / 192.0;\n"
        "        float breathe = sin(tt * 1.1 + dot(wp, vec2(0.05, 0.031)));\n"
        /* the distance to the shore in DS pixels: the nearest of eight
         * directions out to six pixels in which the ground stands at the
         * water's level or above (the copy of the depth plane taken before
         * the water was drawn); a bed close under the surface counts as
         * shore too */
        "        float dist = d < 3.0 ? 0.0 : 7.0;\n"
        "        for (int k = 0; k < 8; k++) {\n"
        "          vec2 dir = vec2(cos(float(k) * 0.785398), sin(float(k) * 0.785398));\n"
        "          for (int r = 1; r <= 6; r++) {\n"
        "            if (float(r) >= dist) break;\n"
        "            ivec2 q = ivec2(gl_FragCoord.xy + dir * (float(r) * sc));\n"
        "            float qd = texelFetch(uWDep, clamp(q, ivec2(0),"
        " textureSize(uWDep, 0) - 1), 0).r;\n"
        "            float qs = uWDepOn == 1 ? uWNear / max(qd, 1e-6)"
        " : uWZb / min(qd - uWZa, -1e-6);\n"
        "            if (qs - fw < 3.0) { dist = float(r); break; }\n"
        "          }\n"
        "        }\n"
        "        float edge = 1.2 + 0.8 * breathe;\n"
        "        float line = 1.0 - smoothstep(0.0, 1.1, abs(dist - edge));\n"
        "        float trail = (1.0 - smoothstep(0.0, edge + 2.5, dist)) * 0.45;\n"
        "        float fn = cloudNoise(wp / 2.5 + vec2(tt * 0.35, tt * 0.2), 1023);\n"
        "        float foam = max(line, trail * smoothstep(0.4, 0.65, fn))"
        " * smoothstep(0.15, 0.4, fn + 0.25) * step(dist, 6.5);\n"
        "        oCol.rgb = mix(oCol.rgb, vec3(0.93, 0.97, 1.0) * lum, foam * 0.75);\n"
        "        oCol.a = max(oCol.a, foam * 0.85);\n"
        "        vec2 cp = wp / 11.0;\n"
        "        float c1 = cloudNoise(cp + vec2(tt * 0.11, tt * 0.06), 1023);\n"
        "        float c2 = cloudNoise(cp * 1.37 + vec2(5.3 - tt * 0.08, 2.1 - tt * 0.1), 1023);\n"
        "        float lines = pow(clamp(1.0 - abs(c1 - c2) * 3.0, 0.0, 1.0), 6.0);\n"
        "        float shallow = 1.0 - smoothstep(2.0, 28.0, d);\n"
        "        oCol.rgb += uSunCol * (sh * lines * shallow * 0.55);\n"
        "      }\n"
        "    }\n"
        "  }\n"
        "  oId = vec4(uId.x, 0.0, 0.0, uId.y);\n"
        "}\n";
    static const char *const kAttr[10] = {
        "aPos", "aCol", "aTex", "aView", "aNrm", "aMatD", "aMatA", "aMatS",
        "aMatE", "aLight"
    };
    unsigned vs, fs;
    int ok = 0, i;

    vs = gl_shader(GL_VERTEX_SHADER, kVert);
    fs = gl_shader(GL_FRAGMENT_SHADER, kFrag);
    if (vs == 0 || fs == 0) {
        return -1;
    }
    ProgLit = p_glCreateProgram();
    p_glAttachShader(ProgLit, vs);
    p_glAttachShader(ProgLit, fs);
    for (i = 0; i < 10; i++) {
        p_glBindAttribLocation(ProgLit, (unsigned)i, kAttr[i]);
    }
    p_glLinkProgram(ProgLit);
    p_glGetProgramiv(ProgLit, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512];

        p_glGetProgramInfoLog(ProgLit, sizeof log, NULL, log);
        fprintf(stderr, "pc-gpu3d: the lit program did not link: %s\n", log);
        return -1;
    }
    p_glUseProgram(ProgLit);
    p_glUniform1i(p_glGetUniformLocation(ProgLit, "uTex"), 0);
    UIdLit = p_glGetUniformLocation(ProgLit, "uId");
    ULDir = p_glGetUniformLocation(ProgLit, "uLDir");
    ULCol = p_glGetUniformLocation(ProgLit, "uLCol");
    UShMat = p_glGetUniformLocation(ProgLit, "uSMat");
    UShOn = p_glGetUniformLocation(ProgLit, "uShOn");
    UShTexel = p_glGetUniformLocation(ProgLit, "uShTexel");
    UShSoft = p_glGetUniformLocation(ProgLit, "uShSoft");
    UAmb = p_glGetUniformLocation(ProgLit, "uAmb");
    USunCol = p_glGetUniformLocation(ProgLit, "uSunCol");
    USunV = p_glGetUniformLocation(ProgLit, "uSunV");
    UPL = p_glGetUniformLocation(ProgLit, "uPL");
    UPLCol = p_glGetUniformLocation(ProgLit, "uPLCol");
    UPLN = p_glGetUniformLocation(ProgLit, "uPLN");
    p_glUniform1i(UPLN, 0);
    UWDep = p_glGetUniformLocation(ProgLit, "uWDep");
    p_glUniform1i(UWDep, 3);
    UWDepOn = p_glGetUniformLocation(ProgLit, "uWDepOn");
    UWNear = p_glGetUniformLocation(ProgLit, "uWNear");
    UWaterOn = p_glGetUniformLocation(ProgLit, "uWaterOn");
    UCloud = p_glGetUniformLocation(ProgLit, "uCloud");
    UCloudM = p_glGetUniformLocation(ProgLit, "uCloudM");
    UWx = p_glGetUniformLocation(ProgLit, "uWx");
    UWind = p_glGetUniformLocation(ProgLit, "uWind");
    UFoam = p_glGetUniformLocation(ProgLit, "uFoam");
    URim = p_glGetUniformLocation(ProgLit, "uRim");
    UWZa = p_glGetUniformLocation(ProgLit, "uWZa");
    UWZb = p_glGetUniformLocation(ProgLit, "uWZb");
    {
        const char *lv = getenv("PC_LAMPS_VIEW");

        p_glUniform1i(p_glGetUniformLocation(ProgLit, "uLampView"),
                      lv != NULL ? atoi(lv) : 0);
    }
    p_glUniform1i(p_glGetUniformLocation(ProgLit, "uShadow"), 1);
    p_glUniform1i(p_glGetUniformLocation(ProgLit, "uShadowRaw"), 2);
    p_glUniform1i(UShOn, 0);
    /* PC_GPU3D_SHADOW_VIEW=1 draws the shadow factor alone, grey, to see
     * where the map lands; a diagnostic, not a setting. */
    {
        const char *sv = getenv("PC_GPU3D_SHADOW_VIEW");

        p_glUniform1i(p_glGetUniformLocation(ProgLit, "uShView"),
                      sv != NULL ? atoi(sv) : 0);
    }
    p_glUniform2f(UIdLit, 1.0f, 0.0f);
    UCutLit = p_glGetUniformLocation(ProgLit, "uCut");
    p_glUniform1f(UCutLit, 0.0f);
    return 0;
}

/* The shadow pass's program: a caster's view position through the light's
 * matrix, the fragment only the DS's alpha test on the polygon's own
 * texture so a cutout casts its shape; half-transparent and below cast
 * nothing. */
static int gl_program_shadow_up(void)
{
    static const char *kVert =
        GLSL_VERSION
        "in vec3 aView;\n"
        "in vec2 aTex;\n"
        "in float aAlpha;\n"
        "uniform mat4 uM;\n"
        "out vec2 vTex;\n"
        "out float vAlpha;\n"
        "void main() {\n"
        "  gl_Position = uM * vec4(aView, 1.0);\n"
        "  vTex = aTex;\n"
        "  vAlpha = aAlpha;\n"
        "}\n";
    static const char *kFrag =
        GLSL_VERSION
        "precision highp float;\n"
        "in vec2 vTex;\n"
        "in float vAlpha;\n"
        "uniform highp sampler2D uTex;\n"
        "out vec4 oCol;\n"
        "void main() {\n"
        "  vec4 t = texture(uTex, vTex);\n"
        "  float t5 = floor(floor(t.a * 255.0 + 0.5) / 8.0 + 0.001);\n"
        "  float p5 = floor(vAlpha * 31.0 + 0.5);\n"
        "  float a5 = floor(((t5 + 1.0) * (p5 + 1.0) - 1.0) / 32.0"
        " + 0.001);\n"
        "  if (a5 < 15.5) discard;\n"
        "  oCol = vec4(0.0);\n"
        "}\n";
    static const char *const kAttr[3] = { "aView", "aTex", "aAlpha" };
    unsigned vs, fs;
    int ok = 0, i;

    vs = gl_shader(GL_VERTEX_SHADER, kVert);
    fs = gl_shader(GL_FRAGMENT_SHADER, kFrag);
    if (vs == 0 || fs == 0) {
        return -1;
    }
    ProgShadow = p_glCreateProgram();
    p_glAttachShader(ProgShadow, vs);
    p_glAttachShader(ProgShadow, fs);
    for (i = 0; i < 3; i++) {
        p_glBindAttribLocation(ProgShadow, (unsigned)i, kAttr[i]);
    }
    p_glLinkProgram(ProgShadow);
    p_glGetProgramiv(ProgShadow, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512];

        p_glGetProgramInfoLog(ProgShadow, sizeof log, NULL, log);
        fprintf(stderr, "pc-gpu3d: the shadow program did not link: %s\n", log);
        return -1;
    }
    p_glUseProgram(ProgShadow);
    p_glUniform1i(p_glGetUniformLocation(ProgShadow, "uTex"), 0);
    UShMatS = p_glGetUniformLocation(ProgShadow, "uM");
    return 0;
}

/* The shadow map: a square depth texture on a framebuffer of its own. */
static int gl_shadow_up(void)
{
    static const unsigned kNone[1] = { GL_NONE };

    if (gl_program_shadow_up() != 0) {
        return -1;
    }
    ShadowPx = shadow_px_for_hd(pc_gpu3d_hd_scale());
    p_glGenTextures(1, &ShadowTex);
    p_glBindTexture(GL_TEXTURE_2D, ShadowTex);
    p_glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, ShadowPx,
                   ShadowPx, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
    /* Sampled as a comparison: each tap answers how much of its 2 by 2
     * neighbourhood the reference passes, so the 3 by 3 window in the lit
     * program is a soft edge rather than a stair. That is LINEAR with the
     * compare on, and only then: NEAREST was set after it, on the same
     * bound texture, so every tap answered 0 or 1 and the window stepped in
     * ninths. The map's diagnostic view (PC_GPU3D_SHADOW_VIEW=3) samples raw
     * depth with the compare off, and a depth texture is not filterable
     * that way in GLES, so it alone stays NEAREST. The soft shadows' raw
     * search has its own NEAREST sampler object (gl_soft_bind). */
    {
        const char *sv = getenv("PC_GPU3D_SHADOW_VIEW");
        int raw = sv != NULL && atoi(sv) == 3;

        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                          raw ? GL_NEAREST : GL_LINEAR);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER,
                          raw ? GL_NEAREST : GL_LINEAR);
        if (!raw) {
            p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE,
                              GL_COMPARE_REF_TO_TEXTURE);
            p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
        }
    }
    CastVerts = (float *)malloc(sizeof *CastVerts * GL3D_CAST_VF
                                * GL3D_MAX_CAST_VERTS);
    if (CastVerts == NULL) {
        return -1;
    }
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    p_glGenFramebuffers(1, &ShadowFbo);
    p_glBindFramebuffer(GL_FRAMEBUFFER, ShadowFbo);
    p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D,
                             ShadowTex, 0);
    p_glDrawBuffers(1, kNone);
    if (p_glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        fprintf(stderr, "pc-gpu3d: the shadow map's framebuffer is incomplete\n");
        p_glBindFramebuffer(GL_FRAMEBUFFER, Fbo);
        return -1;
    }
    p_glBindFramebuffer(GL_FRAMEBUFFER, Fbo);
    return 0;
}

/* A sprite: a polygon whose corners share one view-space depth. Only a
 * billboard does -- a wall or a roof facing the camera still tilts
 * through the field's pitched view -- and the drop-shadow blobs and small
 * effects are kept out by the size. Answers the corners' extents. */
static int gl_sprite(const float (*v)[3], int n, float *xmin, float *xmax,
                     float *ymin, float *ymax)
{
    int k;

    *xmin = *xmax = v[0][0];
    *ymin = *ymax = v[0][1];
    for (k = 1; k < n; k++) {
        if (fabsf(v[k][2] - v[0][2]) > 0.05f) {
            return 0;
        }
        if (v[k][0] < *xmin) *xmin = v[k][0];
        if (v[k][0] > *xmax) *xmax = v[k][0];
        if (v[k][1] < *ymin) *ymin = v[k][1];
        if (v[k][1] > *ymax) *ymax = v[k][1];
    }
    return *xmax - *xmin > 4.0f && *ymax - *ymin > 4.0f;
}

/* The frame's casters into CastVerts, batched by image, a sprite stood
 * upright across the sun; the depth bounds along L grow to take them. */
static void gl_casters_build(const float *L, float *zlo, float *zhi,
                             int *sprites)
{
    static const float U[3] = { 0.0f, 0.75f, 0.66f };
    const PcGxCaster *cs;
    uint32_t n, i;
    float sunH[3], R[3], d, len;
    int k, last = -2;

    CastN = 0;
    CastBatchN = 0;
    CastNoTex = 0;
    *sprites = 0;
    cs = pc_gpu3d_render_casters(&n);
    if (cs == NULL) {
        return;
    }
    /* The sun's direction along the ground, and the axis across it: an
     * upright sprite spans R and stands along U. */
    d = L[0] * U[0] + L[1] * U[1] + L[2] * U[2];
    for (k = 0; k < 3; k++) {
        sunH[k] = L[k] - d * U[k];
    }
    len = sqrtf(sunH[0] * sunH[0] + sunH[1] * sunH[1] + sunH[2] * sunH[2]);
    if (len < 1e-3f) {
        sunH[0] = 1.0f; sunH[1] = 0.0f; sunH[2] = 0.0f;
    } else {
        for (k = 0; k < 3; k++) sunH[k] /= len;
    }
    R[0] = U[1] * sunH[2] - U[2] * sunH[1];
    R[1] = U[2] * sunH[0] - U[0] * sunH[2];
    R[2] = U[0] * sunH[1] - U[1] * sunH[0];
    len = sqrtf(R[0] * R[0] + R[1] * R[1] + R[2] * R[2]);
    for (k = 0; k < 3; k++) R[k] /= len;

    for (i = 0; i < n; i++) {
        const PcGxCaster *c = &cs[i];
        float v[4][3], xmin, xmax, ymin, ymax, alpha;
        unsigned a5 = (c->Attr >> 16) & 0x1Fu;
        int tex = -1, texW = 1, texH = 1, nv = c->N;

        if (a5 == 0u) a5 = 31u;
        /* A translucent polygon casts nothing: glass, water, the fog
         * planes and a person's drop-shadow blob. */
        if (a5 < 31u || (c->Attr & 0x30u) == 0x30u || nv < 3 || nv > 4) {
            continue;
        }
        if (FrameTextured && ((c->TexParam >> 26) & 7u) != 0u) {
            tex = gl_texture(c->TexParam, c->TexPalette);
            if (tex < 0) {
                /* No slot left: cast it whole rather than not at all. The
                 * texture is only here to punch the alpha-zero texels out
                 * of a cut-out, so this fills in a tree's gaps -- a shadow
                 * a little too solid, which is a thing a player can look
                 * at, where a shadow that is missing on one frame and
                 * back on the next is not. */
                CastNoTex++;
            } else {
                texW = TexCache[tex].w;
                texH = TexCache[tex].h;
            }
        }
        alpha = (float)a5 / 31.0f;
        for (k = 0; k < nv; k++) {
            v[k][0] = (float)c->ViewPos[k][0] / 4096.0f;
            v[k][1] = (float)c->ViewPos[k][1] / 4096.0f;
            v[k][2] = (float)c->ViewPos[k][2] / 4096.0f;
        }
        if (nv == 4 && gl_sprite(v, 4, &xmin, &xmax, &ymin, &ymax)) {
            float fx = (xmin + xmax) * 0.5f, fy = ymin, fz = v[0][2];

            for (k = 0; k < 4; k++) {
                float sx = v[k][0] - fx, sy = v[k][1] - fy;
                int j;

                for (j = 0; j < 3; j++) {
                    v[k][j] = (j == 0 ? fx : j == 1 ? fy : fz)
                            + R[j] * sx + U[j] * sy;
                }
            }
            (*sprites)++;
        }
        if (CastN + (nv - 2) * 3 > GL3D_MAX_CAST_VERTS) {
            break;
        }
        if (CastBatchN == 0 || tex != last) {
            if (CastBatchN >= GL3D_MAX_CAST_BATCH) {
                break;
            }
            CastBatch[CastBatchN].first = CastN;
            CastBatch[CastBatchN].count = 0;
            CastBatch[CastBatchN].tex = tex;
            CastBatchN++;
            last = tex;
        }
        for (k = 0; k < nv; k++) {
            float q = v[k][0] * L[0] + v[k][1] * L[1] + v[k][2] * L[2];

            if (q < *zlo) *zlo = q;
            if (q > *zhi) *zhi = q;
        }
        for (k = 1; k + 1 < nv; k++) {
            int idx[3], t;

            idx[0] = 0; idx[1] = k; idx[2] = k + 1;
            for (t = 0; t < 3; t++) {
                float *o = &CastVerts[(size_t)CastN * GL3D_CAST_VF];
                int m = idx[t];

                o[0] = v[m][0];
                o[1] = v[m][1];
                o[2] = v[m][2];
                o[3] = (float)c->Tex[m][0] / (16.0f * (float)texW);
                o[4] = (float)c->Tex[m][1] / (16.0f * (float)texH);
                o[5] = alpha;
                CastN++;
            }
            CastBatch[CastBatchN - 1].count += 3;
        }
    }
}

/*
 * The frame's sun and its matrix, then the depth pass over the casters.
 * The light's basis is built on the sun; the frame's fan vertices -- the
 * receivers -- are projected into that basis for the x and y bounds and
 * the casters widen the depth range; the orthographic matrix maps them to
 * clip space with the light-nearest depth at zero. Column-major, as GL
 * takes it.
 *
 * THE FIT HOLDS STILL. Fitted to each frame's own bounds, the map's texel
 * grid rescaled whenever a tall building entered the view and slid under
 * the world with every step the camera took, and the shadow edges crawled
 * and popped across the town as the player ran. The half-extents are
 * rounded up to 32-unit steps and kept until a smaller need has stood for
 * two seconds; the centre is snapped to whole texels against the frame's
 * anchor (pc_gpu3d.h), the world origin in view space, so a texel covers
 * the same ground from frame to frame.
 */
/* The frame's lamps into the lit program (which must be current). The
 * casters carry the lamp kind their material was named (pc_gpu3d.h); the
 * tagged corners are gathered into clusters by nearness, one lamp each,
 * and a light stands at the top of its cluster -- the bulb is the top of
 * the post. Weighed by the hour; the eight nearest the frame's centre go
 * out. Indoors only the always-on kind. */
/* Clustering runs before the cull, so a map with more lamps than this
 * drops the overflow in submit order rather than by what is on screen --
 * the very pop the cull exists to end. The most any Sinnoh station showed
 * was 73, in Jubilife; 256 is the headroom, and costs a walk of the list
 * per tagged polygon and 9 KB of stack. */
#define GL3D_LAMP_CLUSTERS 256
#define GL3D_LAMP_JOIN 48.0f          /* polygons this near are one lamp */

/*
 * A LAMP OUTLIVES THE FRAME THAT SUBMITTED IT, and that is what stops the
 * popping.
 *
 * Every lamp here is found in the frame's own casters, which are the
 * polygons the GAME chose to submit -- and that set changes as the camera
 * slides, a map chunk at a time. Measured walking one street in Jubilife
 * at 23:00: the clusters the frame knew about swung between 45 and 80, the
 * ones reaching the screen between 18 and 26, and a lamp switched on or
 * off roughly every dozen frames, three at once at worst. The cull by
 * radius is sound -- a lamp dropped there contributes exactly zero -- but
 * a lamp dropped because the game stopped drawing its post was lighting
 * the street when it went out.
 *
 * So the lamps are kept in a table of their own: a lamp that stops being
 * submitted holds its brightness for HOLD frames and then fades over FADE,
 * and one that arrives fades up over the same FADE rather than snapping
 * on. A chunk that flickers in and out under the player -- which is what
 * the measurement above is -- never reaches the fade at all.
 *
 * THE TABLE IS IN THE WORLD, NOT ON THE SCREEN. A cluster's position is in
 * view space, which slides under a walking camera, so a held lamp would
 * light the ground it used to be over. The render anchor is the world
 * origin in that same space (pc_gpu3d.h; the shadow fit snaps its texels
 * to it for the same reason), so the frame's change in the anchor IS the
 * camera's own step, and adding it to every held lamp keeps each one over
 * its own patch of street. A jump too big to be a step is a warp or a map
 * change, and empties the table.
 */
/* As many as the clustering can find, because the table holds what the
 * last few seconds showed as well as this frame: a street walked at
 * night put 80 clusters in front of the camera, and a table that filled
 * would start refusing new lamps, which is the pop again by another
 * road. */
#define GL3D_LAMP_HELD  GL3D_LAMP_CLUSTERS
/*
 * THE HOLD AND THE FADE ARE THE GAME'S FRAMES, not the producer's. The
 * field draws at half the vblank rate -- the 3D list was new on 145 of 300
 * rendered frames, measured walking Jubilife at 23:00 -- so a table ticked
 * once per picture ran its hold in one second and its fade in half of one,
 * half of what the numbers here say. pc_gpu3d_render_fresh() says which
 * frames are the game's, and the table moves on those.
 */
#define GL3D_LAMP_HOLD  60            /* game frames at full after it goes */
#define GL3D_LAMP_FADE  30            /* game frames to fade out, and in */
/*
 * WHAT MAKES IT THE SAME LAMP AGAIN, and it is not one distance. A lamp is
 * known by where it STANDS -- SAME across the ground, a tile -- and is
 * allowed to be anywhere up its own post, TALL. The two are apart because
 * the game stops drawing a post a chunk at a time: the highest corner it
 * submits slides a tile or more down the post while the post has not moved
 * an inch, and a single reach of a tile then failed to recognise a lamp the
 * table was already holding. The answer was a second entry fading up beside
 * the first fading out. Measured before the split, walking one street: a
 * recognised lamp's anchor moved up to 12 units between frames, near misses
 * ran two a window, and the table carried 75 entries for 73 lamps.
 */
#define GL3D_LAMP_SAME  16.0f         /* this near across the ground */
#define GL3D_LAMP_TALL  64.0f         /* and anywhere this far up the post */
#define GL3D_LAMP_WARP  256.0f        /* an anchor step this big is not one */
#define GL3D_LAMP_MERGE 4             /* passes joining clusters, at most */
static struct {
    float vp[3];
    int kind, age, live;
    float lvl;
    float prevRank;                 /* what it was drawn at last frame */
} Held[GL3D_LAMP_HELD];
/* How bright a lamp was on the frame before it stopped being drawn: one that
 * goes out at nothing is the cull doing its job, and one that goes out bright
 * is the flicker. Reported with the trace below. */
static float LampLost;
/* Entries the table gained and lost over the trace's window. A street walked
 * at night gains a lamp when one comes round a corner, so a handful in three
 * hundred frames is the walk; a dozen is the table failing to recognise a
 * lamp it is already holding, which reads as one pool fading up beside
 * another fading out. */
static int LampBorn, LampDied, LampMissed;
/* The furthest a lamp the table DID recognise moved between two frames, and
 * how often one was created with another of its own kind just outside the
 * reach that recognises it. Both are the same question -- whether a lamp's
 * anchor holds still while the game draws a different part of its post --
 * and a near miss is the one that shows, since it lights a second pool a
 * little way from the first and fades the first out. */
static float LampMoved;
static int HeldN;
static int32_t HeldAnchor[3];
static int HeldHaveAnchor;
static int32_t HeldCam[16];
static int HeldHaveCam;

/*
 * THE CAMERA'S OWN STEP, as a transform and not a slide. A held lamp is
 * kept in view space, which turns as well as slides under the player, and
 * the frame's change in the anchor is only the sliding half of that: on a
 * camera that turns, adding it leaves every held lamp lighting the street
 * it used to be over, and the lamp is then too far from where it is drawn
 * again to be recognised. The render camera is the matrix the frame's own
 * vertices were transformed by (pc_gpu3d.h), so where a lamp that stood
 * still in the world is now is M_new * M_old^-1 * p. A general inverse and
 * not a transpose: nothing here promises the camera carries no scale, and
 * a step wrong by a little drags every lamp off its street a little at a
 * time. Returns 0 if the old matrix cannot be inverted, which empties the
 * table rather than guessing.
 */
static int gl_lamp_step(const int32_t nm[16], const int32_t om[16],
                        float R[3][3], float t[3])
{
    float A[3][3], B[3][3], inv[3][3], ta[3], tb[3], det;
    int i, j;

    for (j = 0; j < 3; j++) {
        for (i = 0; i < 3; i++) {
            A[i][j] = (float)nm[4 * j + i] / 4096.0f;
            B[i][j] = (float)om[4 * j + i] / 4096.0f;
        }
    }
    for (i = 0; i < 3; i++) {
        ta[i] = (float)nm[12 + i] / 4096.0f;
        tb[i] = (float)om[12 + i] / 4096.0f;
    }
    det = B[0][0] * (B[1][1] * B[2][2] - B[1][2] * B[2][1])
        - B[0][1] * (B[1][0] * B[2][2] - B[1][2] * B[2][0])
        + B[0][2] * (B[1][0] * B[2][1] - B[1][1] * B[2][0]);
    if (det > -1.0e-6f && det < 1.0e-6f) {
        return 0;
    }
    inv[0][0] = (B[1][1] * B[2][2] - B[1][2] * B[2][1]) / det;
    inv[0][1] = (B[0][2] * B[2][1] - B[0][1] * B[2][2]) / det;
    inv[0][2] = (B[0][1] * B[1][2] - B[0][2] * B[1][1]) / det;
    inv[1][0] = (B[1][2] * B[2][0] - B[1][0] * B[2][2]) / det;
    inv[1][1] = (B[0][0] * B[2][2] - B[0][2] * B[2][0]) / det;
    inv[1][2] = (B[0][2] * B[1][0] - B[0][0] * B[1][2]) / det;
    inv[2][0] = (B[1][0] * B[2][1] - B[1][1] * B[2][0]) / det;
    inv[2][1] = (B[0][1] * B[2][0] - B[0][0] * B[2][1]) / det;
    inv[2][2] = (B[0][0] * B[1][1] - B[0][1] * B[1][0]) / det;
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            R[i][j] = A[i][0] * inv[0][j] + A[i][1] * inv[1][j]
                    + A[i][2] * inv[2][j];
        }
    }
    for (i = 0; i < 3; i++) {
        t[i] = ta[i] - (R[i][0] * tb[0] + R[i][1] * tb[1] + R[i][2] * tb[2]);
    }
    return 1;
}

/* Solves the 4x4 system A x = b in place by elimination with a partial
 * pivot, for `nb` right-hand sides side by side. Returns 0 if singular. */
static int gl_solve4(double A[4][4], double b[4][4], int nb)
{
    int i, j, k, r;

    for (i = 0; i < 4; i++) {
        double best = 0.0, t;

        for (r = -1, j = i; j < 4; j++) {
            if (fabs(A[j][i]) > best) {
                best = fabs(A[j][i]);
                r = j;
            }
        }
        if (r < 0 || best < 1e-9) {
            return 0;
        }
        for (k = 0; k < 4; k++) {
            t = A[i][k]; A[i][k] = A[r][k]; A[r][k] = t;
        }
        for (k = 0; k < nb; k++) {
            t = b[i][k]; b[i][k] = b[r][k]; b[r][k] = t;
        }
        for (j = 0; j < 4; j++) {
            double f;

            if (j == i) continue;
            f = A[j][i] / A[i][i];
            for (k = 0; k < 4; k++) A[j][k] -= f * A[i][k];
            for (k = 0; k < nb; k++) b[j][k] -= f * b[i][k];
        }
    }
    for (i = 0; i < 4; i++) {
        for (k = 0; k < nb; k++) b[i][k] /= A[i][i];
    }
    return 1;
}

/* The frame's projection, fitted from its own vertices (see GlowOn):
 * P maps a view position (x, y, z, 1) in the DS's units to the clip
 * position the geometry engine computed, and S the clip's x/w and y/w to
 * the grid pixel. Returns 0 when the frame has too little to fit or the
 * fit misses its own vertices by more than two DS pixels. */
#define GL3D_GLOW_SAMPLES 2048
static int gl_glow_fit(double P[4][4], double S[2][2])
{
    PcGxPolygon **ps;
    uint32_t np, i, k, total = 0, step, seen = 0;
    double A[4][4], b[4][4];
    double sx[2] = { 0, 0 }, sxx[2] = { 0, 0 }, sxy[2] = { 0, 0 };
    double sy[2] = { 0, 0 }, n = 0.0, err = 0.0, cnt = 0.0;
    int r, c, pass;

    ps = pc_gpu3d_render_polygons(&np);
    if (ps == NULL) {
        return 0;
    }
    for (i = 0; i < np; i++) {
        if (ps[i] != NULL && !ps[i]->Degenerate) total += ps[i]->NumVertices;
    }
    if (total < 16u) {
        return 0;
    }
    step = total / GL3D_GLOW_SAMPLES + 1u;
    memset(A, 0, sizeof A);
    memset(b, 0, sizeof b);
    /* Pass 0 fits P; pass 1 fits S from the real clip positions; pass 2
     * measures the whole fit against the pixels the frame drew. */
    for (pass = 0; pass < 3; pass++) {
        seen = 0;
        for (i = 0; i < np; i++) {
            const PcGxPolygon *p = ps[i];

            if (p == NULL || p->Degenerate) continue;
            for (k = 0; k < p->NumVertices; k++) {
                const PcGxVertex *v = p->Vertices[k];
                double u[4], w;

                if (seen++ % step != 0u || v == NULL) continue;
                u[0] = (double)v->ViewPos[0] / 4096.0;
                u[1] = (double)v->ViewPos[1] / 4096.0;
                u[2] = (double)v->ViewPos[2] / 4096.0;
                u[3] = 1.0;
                w = (double)v->Position[3];
                if (pass == 0) {
                    for (r = 0; r < 4; r++) {
                        for (c = 0; c < 4; c++) {
                            A[r][c] += u[r] * u[c];
                            b[r][c] += u[r] * (double)v->Position[c];
                        }
                    }
                } else if (pass == 1) {
                    if (w <= 0.0) continue;
                    for (r = 0; r < 2; r++) {
                        double t = (double)v->Position[r] / w;
                        double f = (double)v->FinalPosition[r];

                        sx[r] += t; sxx[r] += t * t;
                        sy[r] += f; sxy[r] += t * f;
                    }
                    n += 1.0;
                } else {
                    double q[4];

                    for (c = 0; c < 4; c++) {
                        q[c] = P[0][c] * u[0] + P[1][c] * u[1]
                             + P[2][c] * u[2] + P[3][c];
                    }
                    if (q[3] <= 0.0 || w <= 0.0) continue;
                    for (r = 0; r < 2; r++) {
                        double d = S[r][0] * q[r] / q[3] + S[r][1]
                                 - (double)v->FinalPosition[r];

                        err += d * d;
                    }
                    cnt += 1.0;
                }
            }
        }
        if (pass == 0) {
            /* P[row of u][clip component]: the solve's columns. */
            if (!gl_solve4(A, b, 4)) return 0;
            for (r = 0; r < 4; r++) {
                for (c = 0; c < 4; c++) P[r][c] = b[r][c];
            }
        } else if (pass == 1) {
            if (n < 16.0) return 0;
            for (r = 0; r < 2; r++) {
                double den = n * sxx[r] - sx[r] * sx[r];

                if (fabs(den) < 1e-12) return 0;
                S[r][0] = (n * sxy[r] - sx[r] * sy[r]) / den;
                S[r][1] = (sy[r] - S[r][0] * sx[r]) / n;
            }
        }
    }
    {
        double lim = 2.0 * (double)RndH / 192.0;

        return cnt > 0.0 && err / cnt <= lim * lim;
    }
}

/* The halos for the frame's drawn lamps (pl, pc, which held lamp each is
 * in ph), into GlowP / GlowC for the final pass. */
static void gl_glow_build(const float (*pl)[4], const float (*pc)[3],
                          const int *ph, int count, int sunlit)
{
    double P[4][4], S[2][2];
    int i, k;

    GlowN = 0;
    if (!GlowOn || count <= 0) {
        return;
    }
    if (!gl_glow_fit(P, S)) {
        GlowFitBad++;
        return;
    }
    for (i = 0; i < count; i++) {
        const int kind = Held[ph[i]].kind;
        /* How far the halo reaches round the bulb, in world units: a
         * street lamp's head about a tile and a half, a window's less. */
        const float reach = kind == 3 ? 26.0f : kind == 2 ? 32.0f : 40.0f;
        /* A lamp's bulb is inside its head, a few units behind the face
         * the camera sees; a window's centre is the middle of every lit
         * pane on a wall that may curve round a tower, so further in. */
        const double margin = kind == 3 ? 40.0 : 12.0;
        float w = kind == 2 && sunlit ? NightW : 1.0f;
        double v[3], q[4], qn[4], qr[4], len, nearf, gx, gy, gr, dn;

        if (w <= 0.0f) continue;
        for (k = 0; k < 3; k++) v[k] = (double)pl[i][k];
        len = sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (len < 1.0) continue;
        /* The near point stands a little toward the eye, so the lamp's
         * own head, which the bulb is inside, never hides it. */
        nearf = 1.0 - (len > 2.0 * margin ? margin / len : 0.5);
        for (k = 0; k < 4; k++) {
            q[k] = P[0][k] * v[0] + P[1][k] * v[1] + P[2][k] * v[2] + P[3][k];
            qn[k] = P[0][k] * v[0] * nearf + P[1][k] * v[1] * nearf
                  + P[2][k] * v[2] * nearf + P[3][k];
            qr[k] = P[0][k] * (v[0] + reach) + P[1][k] * v[1]
                  + P[2][k] * v[2] + P[3][k];
        }
        if (q[3] <= 0.0 || qn[3] <= 0.0 || qr[3] <= 0.0) continue;
        gx = S[0][0] * q[0] / q[3] + S[0][1] + SampleOff;
        gy = S[1][0] * q[1] / q[3] + S[1][1] + SampleOff;
        gr = fabs(S[0][0] * (qr[0] / qr[3] - q[0] / q[3]));
        if (gr < 2.0) continue;
        if (gx < -gr || gy < -gr || gx > RndW + gr || gy > RndH + gr) continue;
        /* The depth the plane would hold at the near point, by
         * gl_vertex's two rules. */
        if (GlowRev) {
            dn = WNear / qn[3];
            if (dn > 1.0) dn = 1.0;
        } else {
            double z = (qn[2] * 16384.0 / qn[3] + 16383.0) * 512.0;

            if (z < 0.0) z = 0.0;
            if (z > 16777215.0) z = 16777215.0;
            dn = z / 16777215.0;
        }
        GlowP[GlowN][0] = (float)gx;
        GlowP[GlowN][1] = (float)gy;
        GlowP[GlowN][2] = (float)dn;
        GlowP[GlowN][3] = (float)gr;
        for (k = 0; k < 3; k++) GlowC[GlowN][k] = pc[i][k] * w;
        GlowN++;
    }
}

/* The world position of a vertex's view position, by the frame's camera
 * (WindInv, WindT from gl_wind_frame). */
static void gl_wind_world(const float vp[3], float out[3])
{
    float d[3];
    int r;

    for (r = 0; r < 3; r++) d[r] = vp[r] - WindT[r];
    for (r = 0; r < 3; r++) {
        out[r] = WindInv[r][0] * d[0] + WindInv[r][1] * d[1]
               + WindInv[r][2] * d[2];
    }
}

static float gl_wind_height(const PcGxVertex *v)
{
    float vp[3], wp[3];

    vp[0] = (float)v->ViewPos[0] / 4096.0f;
    vp[1] = (float)v->ViewPos[1] / 4096.0f;
    vp[2] = (float)v->ViewPos[2] / 4096.0f;
    gl_wind_world(vp, wp);
    return wp[1];
}

/* Whether this frame sways, and what with: the camera and its inverse, the
 * projection fitted from the frame, and the clock. */
static void gl_wind_frame(void)
{
    int32_t cm[16];
    float det;
    float (*B)[3] = WindA;
    int i, j;

    WindFrame = 0;
    if (!WindOn || LightMode == 0 || !pc_gpu3d_scene_sunlit()
        || !pc_gpu3d_render_camera(cm)) {
        return;
    }
    for (j = 0; j < 3; j++) {
        for (i = 0; i < 3; i++) {
            B[i][j] = (float)cm[4 * j + i] / 4096.0f;
        }
        WindT[j] = (float)cm[12 + j] / 4096.0f;
    }
    det = B[0][0] * (B[1][1] * B[2][2] - B[1][2] * B[2][1])
        - B[0][1] * (B[1][0] * B[2][2] - B[1][2] * B[2][0])
        + B[0][2] * (B[1][0] * B[2][1] - B[1][1] * B[2][0]);
    if (det > -1.0e-6f && det < 1.0e-6f) {
        return;
    }
    WindInv[0][0] = (B[1][1] * B[2][2] - B[1][2] * B[2][1]) / det;
    WindInv[0][1] = (B[0][2] * B[2][1] - B[0][1] * B[2][2]) / det;
    WindInv[0][2] = (B[0][1] * B[1][2] - B[0][2] * B[1][1]) / det;
    WindInv[1][0] = (B[1][2] * B[2][0] - B[1][0] * B[2][2]) / det;
    WindInv[1][1] = (B[0][0] * B[2][2] - B[0][2] * B[2][0]) / det;
    WindInv[1][2] = (B[0][2] * B[1][0] - B[0][0] * B[1][2]) / det;
    WindInv[2][0] = (B[1][0] * B[2][1] - B[1][1] * B[2][0]) / det;
    WindInv[2][1] = (B[0][1] * B[2][0] - B[0][0] * B[2][1]) / det;
    WindInv[2][2] = (B[0][0] * B[1][1] - B[0][1] * B[1][0]) / det;
    if (!gl_glow_fit(WindP, WindS)) {
        return;
    }
    WindTime = fmod((double)pc_os_vblank_count / 60.0, 3600.0);
    WindFrame = 1;
    WindFrames++;
}

/* The grid-pixel position the frame's projection puts view point q at. */
static void gl_wind_px(const double q[3], double out[2])
{
    double c[4];
    int k;

    for (k = 0; k < 4; k++) {
        c[k] = WindP[0][k] * q[0] + WindP[1][k] * q[1] + WindP[2][k] * q[2]
             + WindP[3][k];
    }
    if (c[3] <= 0.0) c[3] = 1e-6;
    out[0] = WindS[0][0] * c[0] / c[3] + WindS[0][1];
    out[1] = WindS[1][0] * c[1] / c[3] + WindS[1][1];
}

static void gl_wind_offset(float *o, const PcGxVertex *v, double w)
{
    const int crown = CurWind == 5;
    const float reach = crown ? 24.0f : 8.0f;
    const float amp = crown ? 2.5f : 1.5f;
    float vp[3], wp[3], k, along, gust, lean, d, dw[3];
    double q0[3], q1[3], p0[2], p1[2];
    int r;

    vp[0] = (float)v->ViewPos[0] / 4096.0f;
    vp[1] = (float)v->ViewPos[1] / 4096.0f;
    vp[2] = (float)v->ViewPos[2] / 4096.0f;
    gl_wind_world(vp, wp);
    k = (wp[1] - CurWindMin) / reach;
    if (k <= 0.0f) {
        return;
    }
    if (k > 1.0f) k = 1.0f;
    along = wp[0] * GL3D_WIND_X + wp[2] * GL3D_WIND_Z;
    gust = 0.65f + 0.35f * (float)sin((double)along * 0.021
                                      - WindTime * 0.8);
    lean = 0.5f + 0.5f * (float)sin(WindTime * (crown ? 1.6 : 2.4)
                                    - (double)along * 0.08);
    d = amp * k * lean * gust;
    dw[0] = GL3D_WIND_X * d;
    dw[1] = 0.0f;
    dw[2] = GL3D_WIND_Z * d;
    for (r = 0; r < 3; r++) {
        q0[r] = vp[r];
        q1[r] = vp[r] + WindA[r][0] * dw[0] + WindA[r][1] * dw[1]
              + WindA[r][2] * dw[2];
    }
    gl_wind_px(q0, p0);
    gl_wind_px(q1, p1);
    o[0] += (float)(2.0 * (p1[0] - p0[0]) / (double)RndW * w);
    o[1] += (float)(2.0 * (p1[1] - p0[1]) / (double)RndH * w);
}

/* The soft shadows' uniforms and raw-depth sampler for this frame's lit
 * pass (on = the sun's shadow is drawn). The penumbra grows a twelfth of
 * the height between blocker and receiver, out to twelve map texels. */
static void gl_soft_bind(int on)
{
    float soft[2] = { 0.0f, 0.0f };

    if (on && SoftOn && p_glGenSamplers != NULL) {
        if (SoftSampler == 0u) {
            p_glGenSamplers(1, &SoftSampler);
            p_glSamplerParameteri(SoftSampler, GL_TEXTURE_COMPARE_MODE, 0);
            p_glSamplerParameteri(SoftSampler, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            p_glSamplerParameteri(SoftSampler, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            p_glSamplerParameteri(SoftSampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            p_glSamplerParameteri(SoftSampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }
        if (SoftSampler != 0u) {
            float texel = 2.0f * ShHalfW / (float)ShadowPx;

            p_glBindSampler(2u, SoftSampler);
            soft[0] = ShDepthR / 12.0f / (texel > 1e-6f ? texel : 1e-6f);
            soft[1] = 12.0f;
        }
    }
    p_glUniform2f(UShSoft, soft[0], soft[1]);
}

static void gl_lights_bind(int sunlit)
{
    static const float U[3] = { 0.0f, 0.75f, 0.66f };
    const PcGxCaster *cs;
    uint32_t n, i;
    float lo[3] = { 0.0f, 0.0f, 0.0f }, hi[3] = { 0.0f, 0.0f, 0.0f };
    float (*pl)[4] = LampPos, (*pc)[3] = LampCol;
    float pd[GL3D_LAMPS];
    int ph[GL3D_LAMPS];               /* which held lamp each slot carries */
    struct {
        float sum[3], top[3], topd;
        int cnt, kind;
    } cl[GL3D_LAMP_CLUSTERS];
    int ncl = 0, k, c, count = 0, v, pass, reach = 0, tied = 0, kept = 0;
    int fresh = pc_gpu3d_render_fresh();

    GlowN = 0;
    if (!LampsOn) {
        HeldN = 0;
        HeldHaveAnchor = 0;
        HeldHaveCam = 0;
        LampFrameN = 0;
        p_glUniform1i(UPLN, 0);
        return;
    }
    cs = pc_gpu3d_render_casters(&n);
    if (cs == NULL) {
        n = 0;
    }
    /*
     * THE TABLE MOVES ON THE GAME'S FRAMES, AND ON ALL OF THEM. What the
     * frame found used to be gathered first and the whole of the rest
     * abandoned the moment it found nothing -- no casters, no cluster, no
     * geometry on screen -- which put every pool out for that frame and lit
     * them all again at full on the next, with none of the fade below. A
     * frame the game draws no 3D into is exactly such a frame. And it ran
     * on every picture, so a fade the game had not moved for still advanced
     * (the field is half the vblank rate), which is the other half of why
     * the hold was worth less than it says.
     */
    if (fresh) {
        /* Each tagged polygon by its centre joins the nearest cluster of
         * ITS OWN KIND within reach, or starts one; the cluster's highest
         * corner is where its light will stand. The kind is part of the
         * test because a lit window sits a couple of tiles from the street
         * lamp outside it in half of Sinnoh, and a cluster used to take the
         * kind of whichever polygon happened to start it -- so the pair
         * read as a window on one frame and a lamp on the next as the
         * submit order moved, and the pool changed its colour, its radius
         * and where in the cluster it stood with it. */
        for (i = 0; i < n; i++) {
            const PcGxCaster *ca = &cs[i];
            float p[3] = { 0.0f, 0.0f, 0.0f }, best = 1e30f;
            int bc = -1;

            if (ca->Lamp == 0 || ca->Lamp >= 4 || ca->N == 0) {
                continue;
            }
            for (k = 0; k < ca->N; k++) {
                p[0] += (float)ca->ViewPos[k][0] / 4096.0f;
                p[1] += (float)ca->ViewPos[k][1] / 4096.0f;
                p[2] += (float)ca->ViewPos[k][2] / 4096.0f;
            }
            for (k = 0; k < 3; k++) {
                p[k] /= (float)ca->N;
            }
            for (c = 0; c < ncl; c++) {
                float m[3], d2;
                int j;

                if (cl[c].kind != (int)ca->Lamp) {
                    continue;
                }
                for (j = 0; j < 3; j++) {
                    m[j] = cl[c].sum[j] / (float)cl[c].cnt - p[j];
                }
                d2 = m[0] * m[0] + m[1] * m[1] + m[2] * m[2];
                if (d2 < GL3D_LAMP_JOIN * GL3D_LAMP_JOIN && d2 < best) {
                    best = d2;
                    bc = c;
                }
            }
            if (bc < 0) {
                if (ncl == GL3D_LAMP_CLUSTERS) {
                    continue;
                }
                memset(&cl[ncl], 0, sizeof cl[ncl]);
                cl[ncl].topd = -1e30f;
                cl[ncl].kind = ca->Lamp;
                bc = ncl++;
            }
            cl[bc].sum[0] += p[0];
            cl[bc].sum[1] += p[1];
            cl[bc].sum[2] += p[2];
            cl[bc].cnt++;
            for (k = 0; k < ca->N; k++) {
                float q[3], d;

                q[0] = (float)ca->ViewPos[k][0] / 4096.0f;
                q[1] = (float)ca->ViewPos[k][1] / 4096.0f;
                q[2] = (float)ca->ViewPos[k][2] / 4096.0f;
                d = q[0] * U[0] + q[1] * U[1] + q[2] * U[2];
                if (d > cl[bc].topd) {
                    cl[bc].topd = d;
                    cl[bc].top[0] = q[0];
                    cl[bc].top[1] = q[1];
                    cl[bc].top[2] = q[2];
                }
            }
        }
        /*
         * AND THE SPLIT THAT ONE PASS LEAVES BEHIND. Every polygon joined
         * the nearest cluster that existed WHEN IT ARRIVED, so a post whose
         * polygons come in from both ends starts two clusters and the third
         * polygon joins whichever of them the submit order put first -- one
         * lamp on one frame and two, a tile apart, on the next. Clusters of
         * one kind that end up within reach of each other are joined until
         * none are, which is an answer the order cannot change. The passes
         * are capped: each one either joins something or is the last.
         */
        for (pass = 0; pass < GL3D_LAMP_MERGE; pass++) {
            int joined = 0;

            for (c = 0; c < ncl; c++) {
                int d;

                for (d = c + 1; d < ncl; d++) {
                    float m[3], d2;

                    if (cl[d].kind != cl[c].kind) {
                        continue;
                    }
                    for (k = 0; k < 3; k++) {
                        m[k] = cl[c].sum[k] / (float)cl[c].cnt
                             - cl[d].sum[k] / (float)cl[d].cnt;
                    }
                    d2 = m[0] * m[0] + m[1] * m[1] + m[2] * m[2];
                    if (d2 >= GL3D_LAMP_JOIN * GL3D_LAMP_JOIN) {
                        continue;
                    }
                    for (k = 0; k < 3; k++) {
                        cl[c].sum[k] += cl[d].sum[k];
                    }
                    cl[c].cnt += cl[d].cnt;
                    if (cl[d].topd > cl[c].topd) {
                        cl[c].topd = cl[d].topd;
                        for (k = 0; k < 3; k++) {
                            cl[c].top[k] = cl[d].top[k];
                        }
                    }
                    cl[d] = cl[--ncl];
                    d--;
                    joined = 1;
                }
            }
            if (!joined) {
                break;
            }
        }
        /*
         * INTO THE TABLE, and the table is what gets drawn. The camera's
         * step carries every held lamp with the street it stands on
         * (gl_lamp_step); a step too big to be one empties the table (a
         * warp, a map), which is still read off the anchor because that is
         * the distance the number was measured against.
         */
        {
            int32_t an[3], cm[16];
            float R[3][3], t[3];
            int h, stepped = 0;

            if (pc_gpu3d_render_anchor(an) && pc_gpu3d_render_camera(cm)) {
                if (HeldHaveAnchor && HeldHaveCam) {
                    float d[3], far2 = 0.0f;

                    for (k = 0; k < 3; k++) {
                        d[k] = (float)(an[k] - HeldAnchor[k]) / 4096.0f;
                        far2 += d[k] * d[k];
                    }
                    if (far2 > GL3D_LAMP_WARP * GL3D_LAMP_WARP) {
                        HeldN = 0;
                    } else {
                        stepped = gl_lamp_step(cm, HeldCam, R, t);
                        if (!stepped) {
                            HeldN = 0;  /* no step to be sure of */
                        }
                    }
                }
                for (h = 0; stepped && h < HeldN; h++) {
                    float q[3];

                    for (k = 0; k < 3; k++) {
                        q[k] = R[k][0] * Held[h].vp[0]
                             + R[k][1] * Held[h].vp[1]
                             + R[k][2] * Held[h].vp[2] + t[k];
                    }
                    for (k = 0; k < 3; k++) {
                        Held[h].vp[k] = q[k];
                    }
                }
                for (k = 0; k < 3; k++) {
                    HeldAnchor[k] = an[k];
                }
                memcpy(HeldCam, cm, sizeof HeldCam);
                HeldHaveAnchor = 1;
                HeldHaveCam = 1;
            } else {
                HeldN = 0;              /* no camera, no world to hold in */
                HeldHaveAnchor = 0;
                HeldHaveCam = 0;
            }
            for (h = 0; h < HeldN; h++) {
                Held[h].live = 0;
            }
        }
        for (c = 0; c < ncl; c++) {
            float vp[3], hor[3], up;
            int h, at = -1;
            float best = GL3D_LAMP_SAME * GL3D_LAMP_SAME;
            float nearest = 1e30f;

            /* WHERE THE LAMP STANDS, which is not where its highest corner
             * is. The post's own middle is the cluster's centre across the
             * ground, and that hardly moves when the game stops drawing the
             * top of the post; the corner does, by a tile. So the bulb is
             * the centre of the cluster carried up to a little under the
             * top -- a window's glow stays at the window's own middle. */
            up = cl[c].topd - 3.0f;
            for (k = 0; k < 3; k++) {
                hor[k] = cl[c].sum[k] / (float)cl[c].cnt;
            }
            if (cl[c].kind != 3) {
                float h0 = hor[0] * U[0] + hor[1] * U[1] + hor[2] * U[2];

                for (k = 0; k < 3; k++) {
                    vp[k] = hor[k] + U[k] * (up - h0);
                }
            } else {
                for (k = 0; k < 3; k++) {
                    vp[k] = hor[k];
                }
            }
            for (h = 0; h < HeldN; h++) {
                float m[3], d2h, mu;

                if (Held[h].kind != cl[c].kind || Held[h].live) {
                    continue;           /* one entry answers for one lamp */
                }
                for (k = 0; k < 3; k++) {
                    m[k] = Held[h].vp[k] - vp[k];
                }
                mu = m[0] * U[0] + m[1] * U[1] + m[2] * U[2];
                d2h = m[0] * m[0] + m[1] * m[1] + m[2] * m[2] - mu * mu;
                if (d2h < 0.0f) {
                    d2h = 0.0f;         /* the same point, rounded */
                }
                if (d2h < nearest) {
                    nearest = d2h;
                }
                if (mu > GL3D_LAMP_TALL || mu < -GL3D_LAMP_TALL) {
                    continue;           /* not this post */
                }
                if (d2h < best) {
                    best = d2h;
                    at = h;
                }
            }
            if (at >= 0) {
                if (best > LampMoved * LampMoved) {
                    LampMoved = (float)sqrt((double)best);
                }
            } else if (nearest < 16.0f * GL3D_LAMP_SAME * GL3D_LAMP_SAME) {
                LampMissed++;          /* one of its own kind, just too far */
            }
            if (at < 0) {
                if (HeldN == GL3D_LAMP_HELD) {
                    continue;           /* the table is full this frame */
                }
                at = HeldN++;
                Held[at].kind = cl[c].kind;
                Held[at].lvl = 0.0f;    /* a new lamp fades up */
                Held[at].prevRank = 0.0f;
                LampBorn++;
            } else if (cl[c].kind != 3) {
                /* AND IT KEEPS THE HIGHEST BULB IT HAS SEEN. The chunk
                 * carrying the top of the post goes before the chunk
                 * carrying its foot, so the corner this frame found can be
                 * most of a post lower than the one the frame before did.
                 * Standing the pool where the bulb was keeps the light on
                 * the same patch of street; the reach above bounds how far
                 * up it can be, so this can never climb a building. */
                float uo = vp[0] * U[0] + vp[1] * U[1] + vp[2] * U[2];
                float uh = Held[at].vp[0] * U[0] + Held[at].vp[1] * U[1]
                         + Held[at].vp[2] * U[2];

                if (uh > uo) {
                    for (k = 0; k < 3; k++) {
                        vp[k] += U[k] * (uh - uo);
                    }
                }
            }
            for (k = 0; k < 3; k++) {
                Held[at].vp[k] = vp[k];
            }
            Held[at].age = 0;
            Held[at].live = 1;
        }
        /* What each one is drawn at: full while it is submitted and for the
         * hold after it stops, then down over the fade; up over the same
         * fade when it arrives. A lamp at zero leaves the table. */
        {
            int h, w2 = 0;

            for (h = 0; h < HeldN; h++) {
                float want;

                if (!Held[h].live && ++Held[h].age > GL3D_LAMP_HOLD) {
                    want = 1.0f - (float)(Held[h].age - GL3D_LAMP_HOLD)
                                  / (float)GL3D_LAMP_FADE;
                    if (want < 0.0f) {
                        want = 0.0f;
                    }
                    Held[h].lvl = want < Held[h].lvl ? want : Held[h].lvl;
                } else if (Held[h].live && Held[h].lvl < 1.0f) {
                    Held[h].lvl += 1.0f / (float)GL3D_LAMP_FADE;
                    if (Held[h].lvl > 1.0f) {
                        Held[h].lvl = 1.0f;
                    }
                }
                if (Held[h].lvl > 0.0f) {
                    if (w2 != h) {
                        Held[w2] = Held[h];
                    }
                    w2++;
                } else {
                    LampDied++;
                }
            }
            HeldN = w2;
        }
    }
    if (HeldN == 0 || VertN == 0) {
        LampFrameN = 0;
        p_glUniform1i(UPLN, 0);
        return;
    }
    /* The box the drawn geometry fills, in view space. Verts holds what
     * survived the frustum, so this is the part of the world on screen,
     * and a pool that does not reach the box lights no pixel of it. */
    for (k = 0; k < 3; k++) {
        lo[k] = 1e30f;
        hi[k] = -1e30f;
    }
    for (v = 0; v < VertN; v++) {
        const float *p = &Verts[(size_t)v * GL3D_VF + 10u];

        for (k = 0; k < 3; k++) {
            if (p[k] < lo[k]) lo[k] = p[k];
            if (p[k] > hi[k]) hi[k] = p[k];
        }
    }
    for (c = 0; c < HeldN; c++) {
        float w = Held[c].kind == 2 ? 1.0f : NightW;
        float vp[3], col[3], r, d2, rank;
        int slot;

        if (w <= 0.0f || (!sunlit && Held[c].kind != 2)) {
            Held[c].prevRank = 0.0f;
            continue;
        }
        w *= Held[c].lvl;
        for (k = 0; k < 3; k++) {
            vp[k] = Held[c].vp[k];
        }
        /* The bulb stands two or three tiles up, so the radius reaches
         * the ground with most of its strength left: a pool four tiles
         * across under a street lamp, warmer and tighter for a cave's. */
        if (Held[c].kind == 2) {
            r = 80.0f;
            col[0] = 0.85f; col[1] = 0.62f; col[2] = 0.40f;
        } else if (Held[c].kind == 3) {
            /* a window: a glow on its own wall and the ground under it */
            r = 48.0f;
            col[0] = 0.70f; col[1] = 0.62f; col[2] = 0.40f;
        } else {
            r = 96.0f;
            col[0] = 0.85f; col[1] = 0.72f; col[2] = 0.50f;
        }
        /* How far the pool is from the nearest drawn pixel: the distance
         * from the bulb to the scene's box, which is zero while the pool
         * stands over geometry that is on screen. Past the radius the
         * shader's falloff is exactly nothing, so such a lamp is dropped
         * without changing a pixel -- that is the whole of the cull, and
         * why a lamp never switches on as the player walks up to it. */
        d2 = 0.0f;
        for (k = 0; k < 3; k++) {
            float m = vp[k] < lo[k] ? lo[k] - vp[k]
                    : vp[k] > hi[k] ? vp[k] - hi[k] : 0.0f;

            d2 += m * m;
        }
        if (d2 >= r * r) {
            if (Held[c].prevRank > LampLost) {
                LampLost = Held[c].prevRank;
            }
            Held[c].prevRank = 0.0f;
            continue;
        }
        reach++;
        if (d2 <= 0.0f) {
            tied++;                     /* standing over the drawn scene */
        }
        if (!Held[c].live) {
            kept++;                     /* alight, and not submitted */
        }
        /* Ranked by the strength it would add where it lands, so if more
         * lamps reach the screen than the program holds, the ones that go
         * are the faintest. Weakest first at the end of the list. */
        rank = 1.0f - d2 / (r * r);
        rank *= rank * w;
        /*
         * AND A TIE IS BROKEN BY DISTANCE, because without it nearly every
         * rank in a town is the SAME NUMBER. The distance above is to the
         * box the drawn geometry fills, and a lamp standing anywhere inside
         * that box scores exactly 1: at the ceiling the order among them is
         * then the order the game happened to submit them in, which changes
         * as the camera slides, so the lamp that goes is a different one
         * each frame. Nearer the eye wins, by at most a thousandth, so it
         * only ever separates lamps that were already equal -- and it moves
         * smoothly with the camera, which is what makes the set that is
         * drawn hold still.
         */
        {
            float dc = vp[0] * vp[0] + vp[1] * vp[1] + vp[2] * vp[2];

            dc = dc / (dc + 4.0e6f);    /* 0 at the eye, ->1 far away */
            rank *= 1.0f - 0.001f * dc;
        }
        if (count == LampsMax && rank <= pd[count - 1]) {
            if (Held[c].prevRank > LampLost) {
                LampLost = Held[c].prevRank;
            }
            Held[c].prevRank = 0.0f;
            continue;
        }
        /* It goes in, and if the list is full the weakest goes out -- and
         * says so, because a lamp pushed off the end by a brighter one goes
         * out as abruptly as one the cull drops, and only the loss it is
         * charged with tells the two apart in the trace. */
        if (count == LampsMax) {
            int out = ph[LampsMax - 1];

            if (Held[out].prevRank > LampLost) {
                LampLost = Held[out].prevRank;
            }
            Held[out].prevRank = 0.0f;
        }
        Held[c].prevRank = rank;
        slot = count < LampsMax ? count++ : LampsMax - 1;
        while (slot > 0 && pd[slot - 1] < rank) {
            memcpy(pl[slot], pl[slot - 1], sizeof pl[slot]);
            memcpy(pc[slot], pc[slot - 1], sizeof pc[slot]);
            pd[slot] = pd[slot - 1];
            ph[slot] = ph[slot - 1];
            slot--;
        }
        pl[slot][0] = vp[0];
        pl[slot][1] = vp[1];
        pl[slot][2] = vp[2];
        pl[slot][3] = r;
        for (k = 0; k < 3; k++) {
            pc[slot][k] = col[k] * w * GL3D_LAMP_STRENGTH;
        }
        pd[slot] = rank;
        ph[slot] = c;
    }
    p_glUniform1i(UPLN, count);
    /*
     * AND WHICH OF THEM EACH BATCH CAN SEE. The loop above picked the frame's
     * lamps against the box ALL the drawn geometry fills; this picks each
     * batch's own, against the box that batch fills, by the nearest point of
     * the box to the lamp. The box is grown by a pixel band's worth first,
     * because a polygon's edge fill is drawn with the batch and reaches a
     * hair outside its vertices.
     */
    {
        int bi;

        LampPerBatch = 0;
        for (bi = 0; bi < BatchN; bi++) {
            struct gl3d_batch *b = &Batch[bi];
            int li;

            b->lampN = 0;
            if (b->count == 0 || b->bmax[0] < b->bmin[0]) {
                continue;
            }
            for (li = 0; li < count; li++) {
                float d2 = 0.0f;
                int k;

                for (k = 0; k < 3; k++) {
                    float lo = b->bmin[k] - 1.0f, hi = b->bmax[k] + 1.0f;
                    float c = pl[li][k];
                    float e = c < lo ? lo - c : (c > hi ? c - hi : 0.0f);

                    d2 += e * e;
                }
                if (d2 < pl[li][3] * pl[li][3]) {
                    b->lamp[b->lampN++] = (uint8_t)li;
                }
            }
            LampPerBatch += b->lampN;
        }
    }
    if (fresh) {
        /* PC_LAMPS_TRACE, every 300 of the GAME's frames: what pops is what
         * MOVES, and a line at the first lit frame cannot show movement.
         * `tied` is how many reaching lamps stood INSIDE the box the drawn
         * geometry fills, where the cull's distance is zero and every rank
         * is the same number -- so the top N among them is submit order. */
        static unsigned win;
        static int mincl, maxcl, minrc, maxrc, minc, maxc, capped, ties;
        static int lastc = -1, jump, jumps, held, born, died, missed;
        static float lost, moved;

        if (lastc >= 0) {
            int d = count - lastc;

            if (d < 0) d = -d;
            if (d > jump) jump = d;
            if (d > 0) jumps++;
        }
        lastc = count;
        if (win == 0) {
            mincl = maxcl = ncl; minrc = maxrc = reach; minc = maxc = count;
            capped = 0; ties = 0; jump = 0; jumps = 0; held = 0;
            born = 0; died = 0; missed = 0;
            lost = 0.0f; moved = 0.0f;
        }
        born += LampBorn;
        died += LampDied;
        missed += LampMissed;
        if (LampMoved > moved) moved = LampMoved;
        LampBorn = 0;
        LampDied = 0;
        LampMissed = 0;
        LampMoved = 0.0f;
        if (LampLost > lost) lost = LampLost;
        LampLost = 0.0f;
        if (kept > held) held = kept;
        if (ncl < mincl) mincl = ncl;
        if (ncl > maxcl) maxcl = ncl;
        if (reach < minrc) minrc = reach;
        if (reach > maxrc) maxrc = reach;
        if (count < minc) minc = count;
        if (count > maxc) maxc = count;
        if (count == LampsMax) capped++;
        if (tied > ties) ties = tied;
        if (++win == 300u) {
            win = 0;
            if (getenv("PC_LAMPS_TRACE") != NULL) {
                fprintf(stderr, "pc-gpu3d: lamps over 300 frames -- on the"
                                " map %d..%d, reaching %d..%d, drawn %d..%d,"
                                " capped on %d frame(s), most tied %d, the"
                                " count moved on %d frame(s), worst %d at"
                                " once, most held alight %d, table %d of"
                                " %d, %d new and %d gone, %d near miss(es),"
                                " furthest a lamp moved %.1f, worst lamp lost"
                                " at %.2f\n",
                        mincl, maxcl, minrc, maxrc, minc, maxc, capped, ties,
                        jumps, jump, held, HeldN, GL3D_LAMP_HELD, born, died,
                        missed, (double)moved, (double)lost);
                fflush(stderr);
            }
        }
    }
    LampFrameN = count;
    gl_glow_build((const float (*)[4])pl, (const float (*)[3])pc, ph, count,
                  sunlit);
    if (count > 0) {
        p_glUniform4fv(UPL, count, &pl[0][0]);
        p_glUniform3fv(UPLCol, count, &pc[0][0]);
        if (!LampsSaid && fresh) {
            LampsSaid = 1;
            fprintf(stderr, "pc-gpu3d: lamps -- %d on the map, %d reaching"
                            " the screen, %d drawn this frame, the brightest"
                            " at (%.0f %.0f %.0f) in view, night weight"
                            " %.2f\n",
                    ncl, reach, count, pl[0][0], pl[0][1], pl[0][2], NightW);
            if (getenv("PC_LAMPS_TRACE") != NULL) {
                for (c = 0; c < ncl; c++) {
                    fprintf(stderr, "pc-gpu3d: lamp %d kind %d, %d polygons,"
                                    " top (%.0f %.0f %.0f) in view\n",
                            c, cl[c].kind, cl[c].cnt, cl[c].top[0],
                            cl[c].top[1], cl[c].top[2]);
                }
            }
        }
    }
}

static void gl_shadow_pass(void)
{
    float L[3], X[3], Y[3], up[3], len, lo[3], hi[3], c[3], h[3], zr;
    int i, v, sprites = 0;
    int32_t an[3];

    ShadowOn = 0;
    /* The field says whether an outdoor map is up (pc_gpu3d_scene). Before
     * it did, a room was lit by a sun through its walls, a cave had a moon
     * and a battle backdrop carried the field's noon. */
    if (VertN == 0 || !pc_gpu3d_scene_sunlit()) {
        return;
    }
    gl_sun_now();
    if (ShadowDim > 0.995f) {
        return;                         /* faded out through the switch */
    }
    len = (float)sqrt((double)(Sun[0] * Sun[0] + Sun[1] * Sun[1]
                             + Sun[2] * Sun[2]));
    for (i = 0; i < 3; i++) {
        L[i] = Sun[i] / len;
    }
    up[0] = 0.0f; up[1] = 1.0f; up[2] = 0.0f;
    if (L[1] > 0.99f || L[1] < -0.99f) {
        up[1] = 0.0f; up[2] = 1.0f;
    }
    /* X = up x L, Y = L x X */
    X[0] = up[1] * L[2] - up[2] * L[1];
    X[1] = up[2] * L[0] - up[0] * L[2];
    X[2] = up[0] * L[1] - up[1] * L[0];
    len = (float)sqrt((double)(X[0] * X[0] + X[1] * X[1] + X[2] * X[2]));
    for (i = 0; i < 3; i++) {
        X[i] /= len;
    }
    Y[0] = L[1] * X[2] - L[2] * X[1];
    Y[1] = L[2] * X[0] - L[0] * X[2];
    Y[2] = L[0] * X[1] - L[1] * X[0];

    for (v = 0; v < VertN; v++) {
        const float *p = &Verts[(size_t)v * GL3D_VF + 10u];
        float q[3];

        q[0] = p[0] * X[0] + p[1] * X[1] + p[2] * X[2];
        q[1] = p[0] * Y[0] + p[1] * Y[1] + p[2] * Y[2];
        q[2] = p[0] * L[0] + p[1] * L[1] + p[2] * L[2];
        for (i = 0; i < 3; i++) {
            if (v == 0 || q[i] < lo[i]) lo[i] = q[i];
            if (v == 0 || q[i] > hi[i]) hi[i] = q[i];
        }
    }
    gl_casters_build(L, &lo[2], &hi[2], &sprites);
    if (CastN == 0) {
        return;
    }
    /*
     * The level can move under a running game, so the map follows it here
     * rather than at the context: one texture respecified on the frame a list
     * projected at the new scale arrives, which is what the grid itself does
     * (gl_land). Before the fit below, because the fit snaps the frame's
     * centre to a whole texel of this map and a texel is what just changed.
     */
    {
        int want = shadow_px_for_hd(pc_gpu3d_render_hd());

        if (ShadowTex != 0 && want != ShadowPx) {
            ShadowPx = want;
            p_glBindTexture(GL_TEXTURE_2D, ShadowTex);
            p_glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, ShadowPx,
                           ShadowPx, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT,
                           NULL);
            fprintf(stderr, "pc-gpu3d: the sun's shadow map is %d square now,"
                            " for hd3d %d\n", ShadowPx, pc_gpu3d_render_hd());
        }
    }
    {
        /* PC_LAMPS_TRACE again: how much the set of things that cast moves
         * between frames, and how often the fit under them has to grow. A
         * caster the game stopped submitting takes its shadow with it. */
        static unsigned win;
        static int minc, maxc, jump, jumps, last = -1, notex;

        if (last >= 0) {
            int d = CastBatchN - last;

            if (d < 0) d = -d;
            if (d > jump) jump = d;
            if (d > 0) jumps++;
        }
        last = CastBatchN;
        if (win == 0) {
            minc = maxc = CastBatchN;
            jump = 0; jumps = 0; notex = 0;
        }
        if (CastNoTex > notex) notex = CastNoTex;
        if (CastBatchN < minc) minc = CastBatchN;
        if (CastBatchN > maxc) maxc = CastBatchN;
        if (++win == 300u) {
            win = 0;
            if (getenv("PC_LAMPS_TRACE") != NULL) {
                fprintf(stderr, "pc-gpu3d: casters over 300 frames -- %d..%d"
                                " batches, moved on %d frame(s), worst %d,"
                                " fit %.0f %.0f %.0f,"
                                " no texture for %d\n",
                        minc, maxc, jumps, jump, HoldH[0], HoldH[1], HoldH[2],
                        notex);
                fflush(stderr);
            }
        }
    }
    for (i = 0; i < 3; i++) {
        float need = (hi[i] - lo[i]) * 0.5f * 1.02f + 4.0f;
        long steps = (long)(need / 32.0f);
        float hq;

        if ((float)steps * 32.0f < need) {
            steps++;
        }
        hq = (float)steps * 32.0f;

        c[i] = (lo[i] + hi[i]) * 0.5f;
        if (hq > HoldH[i]) {
            HoldH[i] = hq;
            HoldSlack[i] = 0;
        } else if (hq <= HoldH[i] - 32.0f) {
            if (++HoldSlack[i] >= 120) {
                HoldH[i] -= 32.0f;
                HoldSlack[i] = 0;
            }
        } else {
            HoldSlack[i] = 0;
        }
        h[i] = HoldH[i];
    }
    if (pc_gpu3d_render_anchor(an)) {
        float af[3], al[2];

        for (i = 0; i < 3; i++) {
            af[i] = (float)an[i] / 4096.0f;
        }
        al[0] = af[0] * X[0] + af[1] * X[1] + af[2] * X[2];
        al[1] = af[0] * Y[0] + af[1] * Y[1] + af[2] * Y[2];
        for (i = 0; i < 2; i++) {
            float texel = 2.0f * h[i] / (float)ShadowPx;
            float t = (c[i] - al[i]) / texel;

            /* to the nearest whole texel, by truncation (no libm name) */
            t = (float)(long)(t + (t >= 0.0f ? 0.5f : -0.5f));
            c[i] = al[i] + t * texel;
        }
    }
    {
        /* Under the mask diagnostic, the anchor and the fit for the first
         * frames: the anchor should step with the camera and the fit hold. */
        static int shown, passes;
        static int32_t lastan[3];
        const char *sv = getenv("PC_GPU3D_SHADOW_VIEW");

        passes++;
        if (sv != NULL && atoi(sv) != 0 && shown < 60 && passes < 2000
            && pc_gpu3d_render_anchor(an) && memcmp(an, lastan, sizeof lastan) != 0) {
            shown++;
            memcpy(lastan, an, sizeof lastan);
            fprintf(stderr, "pc-gpu3d: shadow anchor %s(%d %d %d) centre %.2f"
                            " %.2f %.2f held %.0f %.0f %.0f\n",
                    pc_gpu3d_render_anchor(an) ? "" : "none ",
                    an[0] / 4096, an[1] / 4096, an[2] / 4096,
                    c[0], c[1], c[2], h[0], h[1], h[2]);
        }
    }
    zr = h[2] * 2.0f;
    ShHalfW = h[0];
    ShDepthR = zr;
    /* clip.x = (q.x - c.x) / h.x, clip.y likewise, clip.z = (zmax - q.z) / zr * 2 - 1 */
    for (i = 0; i < 3; i++) {
        ShadowMat[i * 4 + 0] = X[i] / h[0];
        ShadowMat[i * 4 + 1] = Y[i] / h[1];
        ShadowMat[i * 4 + 2] = -L[i] * 2.0f / zr;
        ShadowMat[i * 4 + 3] = 0.0f;
    }
    ShadowMat[12] = -c[0] / h[0];
    ShadowMat[13] = -c[1] / h[1];
    ShadowMat[14] = 2.0f * (c[2] + h[2]) / zr - 1.0f;
    ShadowMat[15] = 1.0f;
    {
        static int said;

        if (!said) {
            said = 1;
            fprintf(stderr, "pc-gpu3d: shadow sun (%.2f %.2f %.2f)%s, tone"
                            " %.2f; the first frame's fit x %.0f..%.0f y"
                            " %.0f..%.0f z %.0f..%.0f held at %.0f %.0f %.0f"
                            " over %d receivers, %d caster vertices (%d"
                            " sprites)%s\n",
                    L[0], L[1], L[2], SunFixed ? " (fixed)" : " by the clock",
                    ShadowDim, lo[0], hi[0], lo[1], hi[1], lo[2], hi[2],
                    h[0], h[1], h[2], VertN, CastN, sprites,
                    pc_gpu3d_render_anchor(an) ? "" : ", no anchor");
            /* A tone near one is a shadow nobody can see, and it is the
             * hour rather than a fault: the sun's direction turns right
             * round at six and at eighteen, and the shadow fades out and
             * back across the switch so it never swings. Said in words
             * because "tone 0.97" read as a missing feature once. */
            if (ShadowDim > 0.95f) {
                fprintf(stderr, "pc-gpu3d: ...which is no shadow worth"
                                " seeing: this is the hour the sun turns"
                                " round (six and eighteen), and it fades"
                                " out and back across it. An hour either"
                                " side has one.\n");
            }
        }
    }

    p_glBindFramebuffer(GL_FRAMEBUFFER, ShadowFbo);
    p_glViewport(0, 0, ShadowPx, ShadowPx);
    p_glColorMask(0, 0, 0, 0);
    /* The mask first: a clear writes depth only through it, and the last
     * batch of the frame before may have been a translucent one that
     * left it off. */
    p_glDepthMask(1);
    p_glClearDepthf(1.0f);
    p_glClear(GL_DEPTH_BUFFER_BIT);
    p_glEnable(GL_DEPTH_TEST);
    p_glDepthFunc(GL_LESS);
    p_glDisable(GL_BLEND);
    p_glDisable(GL_STENCIL_TEST);
    p_glUseProgram(ProgShadow);
    p_glUniformMatrix4fv(UShMatS, 1, 0, ShadowMat);
    {
        const int stride = GL3D_CAST_VF * (int)sizeof(float);

        /* The frame's casters go up once, and each draw is an offset into
         * them rather than a fresh copy of the lot. */
        p_glBindBuffer(GL_ARRAY_BUFFER, CastVbo);
        p_glBufferData(GL_ARRAY_BUFFER,
                       (long)((size_t)CastN * GL3D_CAST_VF * sizeof(float)),
                       CastVerts, GL_STREAM_DRAW);
        p_glVertexAttribPointer(0, 3, GL_FLOAT, 0, stride, (const void *)0);
        p_glVertexAttribPointer(1, 2, GL_FLOAT, 0, stride,
                                (const void *)(3u * sizeof(float)));
        p_glVertexAttribPointer(2, 1, GL_FLOAT, 0, stride,
                                (const void *)(5u * sizeof(float)));
        p_glEnableVertexAttribArray(0);
        p_glEnableVertexAttribArray(1);
        p_glEnableVertexAttribArray(2);
    }
    /*
     * ONE BIND PER IMAGE, NOT ONE PER BATCH. A batch opens on every texture
     * change in submit order, so a town's casters come out as ~128 batches
     * over ~28 images and the same image is bound over and over. This pass
     * writes depth through a closed colour mask, and a depth test is a
     * minimum, so the order the draws happen in cannot change what it
     * leaves: the batches are free to be walked image by image.
     */
    {
        static unsigned char drawn[GL3D_MAX_CAST_BATCH];

        memset(drawn, 0, (size_t)CastBatchN);
        for (i = 0; i < CastBatchN; i++) {
            int j, tex;

            if (drawn[i] || CastBatch[i].count == 0) {
                continue;
            }
            tex = CastBatch[i].tex;
            p_glBindTexture(GL_TEXTURE_2D,
                            tex >= 0 ? TexCache[tex].name : WhiteTex);
            for (j = i; j < CastBatchN; j++) {
                if (drawn[j] || CastBatch[j].count == 0
                    || CastBatch[j].tex != tex) {
                    continue;
                }
                drawn[j] = 1;
                p_glDrawArrays(GL_TRIANGLES, CastBatch[j].first,
                               CastBatch[j].count);
            }
        }
    }
    p_glDisable(GL_DEPTH_TEST);
    p_glColorMask(1, 1, 1, 1);
    p_glViewport(0, 0, RndW, RndH);
    ShadowOn = 1;
}

static int gl_emit(const PcGxPolygon *p, unsigned i, int texW, int texH)
{
    float *v = &Verts[(size_t)VertN * GL3D_VF];

    if (gl_vertex(v, p, i, texW, texH, 0.0, 0.0) != 0) {
        return -1;
    }
    if (BatchN > 0) {
        struct gl3d_batch *b = &Batch[BatchN - 1];
        int k;

        /* aView, attribute 3, three floats at 10 (the pointer setup below) */
        for (k = 0; k < 3; k++) {
            if (v[10 + k] < b->bmin[k]) b->bmin[k] = v[10 + k];
            if (v[10 + k] > b->bmax[k]) b->bmax[k] = v[10 + k];
        }
    }
    VertN++;
    return 0;
}

/*
 * THE EDGE FILL, AS BANDS. The DS fills the pixel an edge crosses (a
 * span's xstart and xend pixels, whole runs of them on an x-major edge)
 * when anti-aliasing or edge marking is on, which is every frame of this
 * game; a point-sampled rasterizer covers that pixel only when the sample
 * falls inside, so the software picture is one pixel fatter along every
 * silhouette, and its edge marking lands on that pixel. Each polygon's
 * edges go out again as a one-pixel band sheared along the edge's minor
 * axis, drawn with the polygon's own state, to put those pixels back.
 *
 * WHICH PIXELS IS THE ORACLE'S ARITHMETIC (pc_gpu3d_soft.c slope_setup,
 * slope_xval, slope_edge_params_xmajor), worked through for both sides
 * and both directions, and it comes out to two rules:
 *
 *   y-major   at row y the pixel floor(xe(y)) on a rightward or vertical
 *             left edge, ceil(xe(y)) - 1 on a leftward or vertical right
 *             edge (dx starts at one pixel for a leftward slope; xend--
 *             for a vertical right one), xe taken at the row's top.
 *   x-major   at column x the row ceil(ye(x + 1/2)) - 1 -- the run on
 *             every side and in either direction is the columns whose
 *             half-pixel mark the edge crosses within the row.
 *
 * A GL pixel samples, after the SampleOff slide, at DS (x + 1/4, y + 1/4)
 * and a band's window is open on the far side, so each rule is an edge
 * slid to put the DS's evaluation point under the sample and a window
 * three quarters behind, a quarter ahead -- a hair one way or the other
 * so the integer vertices this game has everywhere tie the DS's way. The
 * DS walks every edge downward and steps x by an 18-bit increment made
 * from a truncated 1/ylen, so the band is walked downward too and its
 * lower end sits where that increment lands, not at the vertex -- the
 * two differ by a pixel wherever the true edge crosses a half-pixel mark
 * exactly. A horizontal edge is no slope on the DS and contributes
 * nothing. The 3DS never had this pass.
 */
static int gl_emit_fill(const PcGxPolygon *p, unsigned i, unsigned j,
                        double cx, double cy, int texW, int texH)
{
    const PcGxVertex *a = p->Vertices[i], *b = p->Vertices[j];
    const double hair = 1.0 / 256.0;
    double dx, dy, len, nx, ny, h, xlen, ylen, inc, land;
    double ox[4], oy[4];
    static const unsigned kTri[6] = { 0, 1, 2, 0, 2, 3 };
    unsigned k;

    if (a == NULL || b == NULL) {
        return -1;
    }
    if (b->FinalPosition[1] < a->FinalPosition[1]) {
        /* Downward, as the DS walks it. */
        const PcGxVertex *t = a;
        unsigned u = i;

        a = b; b = t;
        i = j; j = u;
    }
    dx = (double)(b->FinalPosition[0] - a->FinalPosition[0]);
    dy = (double)(b->FinalPosition[1] - a->FinalPosition[1]);
    if (dy == 0.0) {
        return 1;                       /* no slope, nothing to fill */
    }
    len = sqrt(dx * dx + dy * dy);
    /* The interior's side, from the centroid: which side a vertical
     * edge is on. */
    nx = -dy / len;
    ny = dx / len;
    if (nx * (cx - (double)a->FinalPosition[0])
        + ny * (cy - (double)a->FinalPosition[1]) < 0.0) {
        nx = -nx;
        ny = -ny;
    }
    /* The DS's increment: x per row, from a truncated 18-bit 1/ylen (a
     * 45-degree edge is exactly one). The band's lower end lands where
     * ylen of those steps land, short of the vertex by the truncation. */
    xlen = fabs(dx);
    ylen = dy;
    if (ylen == xlen && xlen != 1.0) {
        inc = 1.0;
    } else {
        inc = xlen * floor(262144.0 / ylen) / 262144.0;
    }
    land = (dx < 0.0 ? -1.0 : 1.0) * ylen * inc - dx;   /* b's x offset */
    if (fabs(dx) <= fabs(dy)) {
        /* Y-major: the window in x, the edge a quarter down so the row's
         * top sits under the sample. */
        h = (dx > 0.0 || (dx == 0.0 && nx > 0.0)) ? hair : -hair;
        ox[0] = h - 0.75; oy[0] = 0.25;
        ox[1] = h + 0.25; oy[1] = 0.25;
        ox[2] = h + 0.25 + land; oy[2] = 0.25;
        ox[3] = h - 0.75 + land; oy[3] = 0.25;
    } else {
        /* X-major: the window in y, the edge a quarter left so the
         * column's half-pixel mark sits under the sample. */
        ox[0] = -0.25; oy[0] = -0.75 - hair;
        ox[1] = -0.25; oy[1] = 0.25 - hair;
        ox[2] = -0.25 + land; oy[2] = 0.25 - hair;
        ox[3] = -0.25 + land; oy[3] = -0.75 - hair;
    }
    for (k = 0; k < 6u; k++) {
        unsigned c = kTri[k];

        if (gl_vertex(&FillVerts[(size_t)(FillN + (int)k) * GL3D_VF], p,
                      c < 2u ? i : j, texW, texH, ox[c], oy[c]) != 0) {
            return -1;
        }
    }
    FillN += 6;
    return 0;
}

/* The frame's clear, exact by construction: five bits to six the DS's own
 * way (c * 2, + 1 if nonzero), six to eight replicating the top two --
 * and the landing's >> 2 inverts that exactly, so an untouched pixel
 * round-trips byte-equal, which is the diff's exact class. */
/* Five bits of alpha as the framebuffer carries them -- (a + 1) / 32 in
 * eight bits, the shader's own encoding. Every value 0..31 round-trips;
 * the decode is the pack pass's, in GLSL (gl_pack_up). */
static uint32_t gl_a8(uint32_t a5)
{
    return ((a5 + 1u) * 255u + 16u) / 32u;
}

static void gl_clear(const PcGxRenderRegs *r, int reversed)
{
    uint32_t c = r->ClearAttr1;
    uint32_t red = (c & 0x1Fu) * 2u;
    uint32_t green = ((c >> 5) & 0x1Fu) * 2u;
    uint32_t blue = ((c >> 10) & 0x1Fu) * 2u;
    uint32_t a5 = (c >> 16) & 0x1Fu;
    uint32_t a8 = gl_a8(a5);

    if (red) red++;
    if (green) green++;
    if (blue) blue++;
    red = (red << 2) | (red >> 4);
    green = (green << 2) | (green >> 4);
    blue = (blue << 2) | (blue >> 4);

    p_glDepthMask(1);
    p_glClearColor((float)red / 255.0f, (float)green / 255.0f,
                   (float)blue / 255.0f, (float)a8 / 255.0f);
    p_glClearDepthf(reversed ? 0.0f : 1.0f);
    /* The DS does not blend a translucent polygon against an EMPTY pixel
     * -- empty meaning destination alpha zero -- and occupancy lives in
     * the stencil: a rear plane with alpha is already occupied. */
    p_glClearStencil(a5 != 0u ? 1 : 0);
    p_glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT
              | GL_STENCIL_BUFFER_BIT);
}

/* EdgeTable's colour for a polygon group: five bits to six the DS's own
 * way, six to eight replicating -- the expansions the landing inverts. */
static void gl_edge_colour(const PcGxRenderRegs *r, unsigned polyid,
                           float *out)
{
    unsigned c = r->EdgeTable[(polyid >> 3) & 7u];
    unsigned red = (c << 1) & 0x3Eu;
    unsigned green = (c >> 4) & 0x3Eu;
    unsigned blue = (c >> 9) & 0x3Eu;

    if (red) red++;
    if (green) green++;
    if (blue) blue++;
    out[0] = (float)((red << 2) | (red >> 4)) / 255.0f;
    out[1] = (float)((green << 2) | (green >> 4)) / 255.0f;
    out[2] = (float)((blue << 2) | (blue >> 4)) / 255.0f;
}

/* This frame's grade (GradeOn): the host's, as the list was taken, or the
 * fixed one for the eye; 0 when there is none or it would change nothing. */
static int gl_grade_now(float g[4])
{
    int spoke = 0, host, i;

    if (!GradeOn) {
        return 0;
    }
    host = pc_gpu3d_render_grade(g, &spoke);
    if (GradeFixed && (host || (!spoke && pc_gpu3d_scene_sunlit()))) {
        memcpy(g, GradeFix, sizeof GradeFix);
        host = 1;
    }
    if (!host) {
        return 0;
    }
    for (i = 0; i < 4; i++) {
        float d = g[i] - (i == 2 ? 1.0f : 0.0f);

        if (d > 0.001f || d < -0.001f) {
            return 1;
        }
    }
    return 0;
}

/* The main pass's targets for this frame: the picture straight into
 * `final` when edge marking is off; into the scratch picture with the ID
 * plane beside it when on, gl_post() then writing `final`. The second
 * attachment and the draw-buffer list move only when the mode does. */
static void gl_target(int edge, unsigned final)
{
    static const unsigned kOne[1] = { GL_COLOR_ATTACHMENT0 };
    static const unsigned kTwo[2] = { GL_COLOR_ATTACHMENT0,
                                      GL_COLOR_ATTACHMENT1 };

    p_glBindFramebuffer(GL_FRAMEBUFFER, Fbo);
    p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                             GL_TEXTURE_2D, edge ? ScratchTex : final, 0);
    if (FboEdge != edge) {
        p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1,
                                 GL_TEXTURE_2D, edge ? IdTex : 0u, 0);
        p_glDrawBuffers(edge ? 2 : 1, edge ? kTwo : kOne);
        FboEdge = edge;
    }
}

/*
 * The main framebuffer's planes this frame is done with, told to the driver
 * (p_glInvalidateFramebuffer) after their last use. Without edge marking that
 * is depth and stencil, right after the last batch: nothing reads them again,
 * and on a tiled GPU this is what spares the store of both at every tile. With
 * it the final pass has just read the scratch picture, the ID plane and depth,
 * and all three go; their store already happened for that read, so the saving
 * there is the driver's to find, not a promise. Binds the main framebuffer and
 * leaves `rebind` bound after.
 */
static void gl_discard(int edge, unsigned rebind)
{
    static const unsigned kDepth[1] = { GL_DEPTH_STENCIL_ATTACHMENT };
    static const unsigned kAll[3] = { GL_COLOR_ATTACHMENT0,
                                      GL_COLOR_ATTACHMENT1,
                                      GL_DEPTH_STENCIL_ATTACHMENT };

    if (p_glInvalidateFramebuffer == NULL) {
        return;
    }
    p_glBindFramebuffer(GL_FRAMEBUFFER, Fbo);
    p_glInvalidateFramebuffer(GL_FRAMEBUFFER, edge ? 3 : 1,
                              edge ? kAll : kDepth);
    if (rebind != Fbo) {
        p_glBindFramebuffer(GL_FRAMEBUFFER, rebind);
    }
}

/*
 * THE SHORE'S COPY ON A TILED GPU. The water reads the depth plane as it
 * stands after the opaque batches, and taking that copy in the middle of the
 * pass is, on a phone, the whole pass written out to memory and read back
 * in: the colour and depth of every tile at the grid, twice, for one effect.
 * At hd3d 3 and up that is the most expensive single thing a frame with water
 * does there, so on Android at those levels the copy is not taken and the
 * water keeps its glint and its sky but not its shore fade, foam or caustics
 * (uWDepOn stays 0, which the lit program already answers). Below 3 the grid
 * is small enough to pay for it, and on the desktop the copy is a blit an
 * immediate-mode GPU does for nothing. PC_GPU3D_SHORE=1 takes the copy
 * everywhere, =0 nowhere.
 */
static int gl_shore_now(void)
{
    static int knob = -2;               /* -1 default, 0 off, 1 on */
    static int said;

    if (knob == -2) {
        const char *e = getenv("PC_GPU3D_SHORE");

        knob = (e == NULL || e[0] == '\0') ? -1 : e[0] != '0';
    }
    if (knob >= 0) {
        return knob;
    }
#if defined(__ANDROID__)
    if (pc_gpu3d_render_hd() >= 3) {
        if (!said) {
            said = 1;
            fprintf(stderr, "pc-gpu3d: water -- no shore at hd3d %d on this"
                            " GPU (the mid-pass depth copy is a whole tile"
                            " flush; PC_GPU3D_SHORE=1 takes it)\n",
                    pc_gpu3d_render_hd());
        }
        return 0;
    }
#endif
    (void)said;
    return 1;
}

/* The final pass (see gl_post_up): the picture, marked when the game
 * marks (in a band `band` grid pixels wide), fogged the DS's way when
 * `fog`, and graded when `grade` is not NULL, into `final`. Leaves PostFbo bound -- the
 * landing reads whatever is bound. */
static void gl_post(const PcGxRenderRegs *r, int reversed, unsigned final,
                    int mark, const float *grade, int fog, float band)
{
    static const float quad[] = { -1.f, -1.f, 1.f, -1.f, -1.f, 1.f,
                                  1.f, 1.f };
    float edge[24];
    unsigned g;

    for (g = 0; g < 8u; g++) {
        gl_edge_colour(r, g << 3, &edge[g * 3u]);
    }
    p_glBindFramebuffer(GL_FRAMEBUFFER, PostFbo);
    p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                             GL_TEXTURE_2D, final, 0);
    p_glUseProgram(PostProg);
    p_glActiveTexture(GL_TEXTURE0 + 1u);
    p_glBindTexture(GL_TEXTURE_2D, IdTex);
    p_glActiveTexture(GL_TEXTURE0 + 2u);
    p_glBindTexture(GL_TEXTURE_2D, DepthTex);
    p_glActiveTexture(GL_TEXTURE0);
    p_glBindTexture(GL_TEXTURE_2D, ScratchTex);
    p_glUniform3fv(UEdge, 8, edge);
    p_glUniform1i(UClearId, (int)((r->ClearAttr1 >> 24) & 0x3Fu));
    p_glUniform1f(UClearZ, reversed ? 0.0f : 1.0f);
    p_glUniform1i(UReversed, reversed);
    p_glUniform1f(UMix, (r->DispCnt & (1u << 4)) ? 17.0f / 32.0f : 1.0f);
    p_glUniform1i(UMark, mark);
    p_glUniform1i(UGradeOn, grade != NULL);
    if (grade != NULL) {
        p_glUniform4fv(UGrade, 1, grade);
    }
    p_glUniform1f(UBand, band);
    p_glUniform1i(UFogOn, fog);
    p_glUniform1i(UGlowN, GlowN);
    if (GlowN > 0) {
        p_glUniform4fv(UGlowP, GlowN, &GlowP[0][0]);
        p_glUniform3fv(UGlowC, GlowN, &GlowC[0][0]);
        /* the taps a DS pixel and a half from the bulb, at any scale */
        p_glUniform1f(UGlowTap, 1.5f * (float)RndH / 192.0f);
        p_glUniform1f(UGlowGain, GlowGain);
    }
    if (fog) {
        int t[34];
        unsigned k, c = r->FogColor;
        unsigned red = (c << 1) & 0x3Eu, green = (c >> 4) & 0x3Eu;
        unsigned blue = (c >> 9) & 0x3Eu, cz = r->ClearAttr2 & 0x7FFFu;

        for (k = 0; k < 34u; k++) {
            t[k] = r->FogDensityTable[k];
        }
        if (red) red++;
        if (green) green++;
        if (blue) blue++;
        p_glUniform1iv(UFogT, 34, t);
        p_glUniform1i(UFogOff, (int)r->FogOffset);
        p_glUniform1i(UFogShift, (int)r->FogShift);
        p_glUniform4f(UFogCol, (float)red, (float)green, (float)blue,
                      (float)((c >> 16) & 0x1Fu));
        p_glUniform1i(UFogAlpha, (r->DispCnt & (1u << 6)) != 0);
        p_glUniform1i(UClearFog, (r->ClearAttr1 & (1u << 15)) != 0);
        p_glUniform1i(UClearDs, (int)(cz * 0x200u + 0x1FFu));
        p_glUniform1f(UPostWNear, (float)WNear);
    }
    p_glDisable(GL_BLEND);
    /* Client-side: the frame's buffer is not this draw's. */
    p_glBindBuffer(GL_ARRAY_BUFFER, 0);
    p_glVertexAttribPointer(0, 2, GL_FLOAT, 0, 2 * (int)sizeof(float), quad);
    p_glEnableVertexAttribArray(0);
    p_glDisableVertexAttribArray(1);
    p_glDisableVertexAttribArray(2);
    p_glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    /* The depth plane is the main pass's attachment again next frame:
     * off every unit before then. */
    p_glActiveTexture(GL_TEXTURE0 + 1u);
    p_glBindTexture(GL_TEXTURE_2D, 0);
    p_glActiveTexture(GL_TEXTURE0 + 2u);
    p_glBindTexture(GL_TEXTURE_2D, 0);
    p_glActiveTexture(GL_TEXTURE0);
    p_glUseProgram(Prog);
}

/* ------------------------------------------------------------------ */
/* Keep mode                                                           */
/* ------------------------------------------------------------------ */

static int keep_ext(const char *exts, const char *name)
{
    return exts != NULL && strstr(exts, name) != NULL;
}

/* After the context is up: whether the display can keep, and the entry
 * points if so. Says why when it cannot, and the run lands its frames. */
static void keep_up(void)
{
    const char *exts;
    const char *diff = getenv("PC_GPU3D_DIFF");

    if (!KeepWanted) {
        return;
    }
    if (diff != NULL && diff[0] != '\0') {
        fprintf(stderr, "pc-gpu3d: keep refused -- the diff instrument"
                        " needs the rows\n");
        return;
    }
    exts = p_eglQueryString != NULL ? p_eglQueryString(GlDpy, EGL_EXTENSIONS)
                                    : NULL;
    if (!keep_ext(exts, "EGL_KHR_image_base")
        || !keep_ext(exts, "EGL_KHR_gl_texture_2D_image")
        || !keep_ext(exts, "EGL_KHR_fence_sync")
        || !keep_ext(exts, "EGL_KHR_wait_sync") || p_eglGetProcAddress == NULL) {
        fprintf(stderr, "pc-gpu3d: keep refused -- the display lacks the"
                        " image or sync extensions\n");
        return;
    }
    p_eglCreateImageKHR = (EGLImageKHR (*)(EGLDisplay, EGLContext, EGLenum,
                                           void *, const EGLint *))
        p_eglGetProcAddress("eglCreateImageKHR");
    p_eglDestroyImageKHR = (EGLBoolean (*)(EGLDisplay, EGLImageKHR))
        p_eglGetProcAddress("eglDestroyImageKHR");
    p_eglCreateSyncKHR = (EGLSyncKHR (*)(EGLDisplay, EGLenum, const EGLint *))
        p_eglGetProcAddress("eglCreateSyncKHR");
    p_eglDestroySyncKHR = (EGLBoolean (*)(EGLDisplay, EGLSyncKHR))
        p_eglGetProcAddress("eglDestroySyncKHR");
    p_eglWaitSyncKHR = (EGLint (*)(EGLDisplay, EGLSyncKHR, EGLint))
        p_eglGetProcAddress("eglWaitSyncKHR");
    if (p_eglCreateImageKHR == NULL || p_eglDestroyImageKHR == NULL
        || p_eglCreateSyncKHR == NULL || p_eglDestroySyncKHR == NULL
        || p_eglWaitSyncKHR == NULL) {
        fprintf(stderr, "pc-gpu3d: keep refused -- the image or sync entry"
                        " points are missing\n");
        return;
    }
    KeepOn = 1;
    fprintf(stderr, "pc-gpu3d: keep -- frames stay on the GPU for the"
                    " presenter in this process\n");
}

/* The slot this frame draws into: neither the latest published nor the
 * one the presenter holds, and only after the presenter's last use of it
 * is complete -- its fence, waited server-side, so the GPU orders the two
 * and this thread never does. */
static int keep_pick(void)
{
    EGLSyncKHR gate = NULL;
    int s, pick = -1;

    keep_lock();
    for (s = 0; s < KEEP_SLOTS; s++) {
        if (s != KeepLatest && s != KeepHeld) {
            pick = s;
            break;
        }
    }
    if (pick >= 0) {
        gate = KeepFree[pick];
        KeepFree[pick] = NULL;
    }
    KeepDrawing = pick;
    keep_unlock();
    if (gate != NULL) {
        p_eglWaitSyncKHR(GlDpy, gate, 0);
        p_eglDestroySyncKHR(GlDpy, gate);
    }
    return pick;
}

/* The frame is drawn: a fence behind it, flushed so it can ever signal,
 * and the slot becomes the latest. The slot's previous fence goes after
 * the swap, never while a presenter could still be about to wait on it --
 * it cannot be: a slot is only drawn into while it is neither latest nor
 * held, and a presenter only waits on the latest, which it holds. */
/*
 * The bank the ring left behind at a grid change, let go once a frame of the
 * new bank is the latest and the presenter holds none of the old: its images
 * destroyed, its textures cut to a texel so the memory comes back (a phone's
 * 4x wide grid is 4 MB a slot). A presenter that bound one of them keeps its
 * own copy of the storage until it binds the slot's new image, which it does
 * the first time it is handed that slot again.
 */
static void keep_bank_drop(void)
{
    int old = KeepBank ^ 1, i, busy = 0;

    if (!KeepBankLive[old]) {
        return;
    }
    keep_lock();
    for (i = 0; i < KEEP_SLOTS; i++) {
        if (KeepSlotBank[i] == old && KeepSlotSerial[i] != 0u
            && (i == KeepLatest || i == KeepHeld)) {
            busy = 1;
        }
    }
    if (!busy) {
        for (i = 0; i < KEEP_SLOTS; i++) {
            if (KeepSlotBank[i] == old) {
                KeepSlotSerial[i] = 0u;     /* nobody may name it now */
            }
        }
    }
    keep_unlock();
    if (busy) {
        return;
    }
    for (i = 0; i < KEEP_SLOTS; i++) {
        if (KeepImg[old][i] != NULL) {
            p_eglDestroyImageKHR(GlDpy, KeepImg[old][i]);
            KeepImg[old][i] = NULL;
        }
        if (KeepTex[old][i] != 0) {
            p_glBindTexture(GL_TEXTURE_2D, KeepTex[old][i]);
            p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA,
                           GL_UNSIGNED_BYTE, NULL);
        }
    }
    KeepBankLive[old] = 0;
}

static void keep_publish(int slot)
{
    EGLSyncKHR done = p_eglCreateSyncKHR(GlDpy, EGL_SYNC_FENCE_KHR, NULL);
    EGLSyncKHR old;

    p_glFlush();
    keep_lock();
    old = KeepDone[slot];
    KeepDone[slot] = done;
    KeepLatest = slot;
    KeepFrame[slot] = ++KeepPublished;
    /* The frame's own grid, bank and serial: a presenter is told what THIS
     * frame is, whatever the ring has moved on to since. */
    KeepSlotBank[slot] = KeepBank;
    KeepSlotW[slot] = KeepW;
    KeepSlotH[slot] = KeepH;
    KeepSlotSerial[slot] = KeepSerial;
    keep_unlock();
    if (old != NULL) {
        p_eglDestroySyncKHR(GlDpy, old);
    }
    keep_bank_drop();
}

int pc_gpu3d_gl_keep(int on)
{
    KeepWanted = on ? 1 : 0;
    return KeepWanted;
}

int pc_gpu3d_gl_kept(void)
{
    return GlActive ? KeptThis : -1;
}

unsigned pc_gpu3d_gl_kept_serial(void)
{
    unsigned serial = 0u;

    if (GlActive && KeptThis >= 0) {
        keep_lock();
        serial = KeepSlotSerial[KeptThis];
        keep_unlock();
    }
    return serial;
}

/* What a slot holds, for either acquire; the lock is held. */
static void keep_fill(int slot, struct pc_gpu3d_gl_kept *out)
{
    out->slot = slot;
    out->w = KeepSlotW[slot];
    out->h = KeepSlotH[slot];
    out->image = KeepImg[KeepSlotBank[slot]][slot];
    out->fence = KeepDone[slot];
    out->serial = KeepSlotSerial[slot];
    out->frame = KeepFrame[slot];
}

int pc_gpu3d_gl_acquire(struct pc_gpu3d_gl_kept *out)
{
    keep_lock();
    if (!KeepOn || KeepLatest < 0 || out == NULL
        || KeepSlotSerial[KeepLatest] == 0u) {
        keep_unlock();
        return 0;
    }
    KeepHeld = KeepLatest;
    keep_fill(KeepHeld, out);
    keep_unlock();
    return 1;
}

/*
 * THE SLOT THE PAGE NAMES, NOT THE LATEST. The page a presenter copies
 * was published with one frame's 3D in one slot; by the time the
 * presenter gets to the 3D the producer may have published the next
 * frame's, and "the latest" is then a map one frame ahead of the sprites
 * over it -- a judder in every run across town, at a frame count the
 * pace and the compositor both call perfect (the RG556, 2026-09-13). A
 * named slot is handed out when it is still that frame: published, not
 * the one being drawn into, and of the ring the page saw. Otherwise 0,
 * and the caller takes the latest as before.
 */
int pc_gpu3d_gl_acquire_slot(int slot, unsigned serial,
                             struct pc_gpu3d_gl_kept *out)
{
    keep_lock();
    if (!KeepOn || out == NULL || slot < 0 || slot >= KEEP_SLOTS
        || KeepSlotSerial[slot] == 0u || serial != KeepSlotSerial[slot]
        || KeepDone[slot] == NULL
        || (slot != KeepLatest && slot == KeepDrawing)) {
        keep_unlock();
        return 0;
    }
    KeepHeld = slot;
    keep_fill(slot, out);
    keep_unlock();
    return 1;
}

void pc_gpu3d_gl_release(int slot, void *fence)
{
    EGLSyncKHR old = NULL;

    keep_lock();
    if (slot >= 0 && slot < KEEP_SLOTS) {
        old = KeepFree[slot];
        KeepFree[slot] = (EGLSyncKHR)fence;
    }
    if (KeepHeld == slot) {
        KeepHeld = -1;
    }
    keep_unlock();
    if (old != NULL && p_eglDestroySyncKHR != NULL) {
        p_eglDestroySyncKHR(GlDpy, old);
    }
}

void *pc_gpu3d_gl_display(void)
{
    return GlDpy;
}

int pc_gpu3d_gl_kept_landed(void)
{
    return KeepOn && KeepCheck;
}

#include "pc_gpu3d_combine.h"

/* The check's objects, once: the program, an RGBA target at the grid, and
 * the six input textures the presenter would bind. */
static int chk_up(void)
{
    unsigned vs, fs;
    int ok = 0;

    p_glUniform1ui = (void (GLCALL *)(int, unsigned))
        gl_sym("glUniform1ui");
    if (p_glUniform1ui == NULL) {
        fprintf(stderr, "pc-gpu3d: keep check refused -- no glUniform1ui"
                        " (a GLES3 context is needed)\n");
        return -1;
    }
    vs = gl_shader(GL_VERTEX_SHADER, pc_gpu3d_combine_vs);
    fs = gl_shader(GL_FRAGMENT_SHADER, pc_gpu3d_combine_fs);
    if (vs == 0 || fs == 0) {
        return -1;
    }
    ChkProg = p_glCreateProgram();
    p_glAttachShader(ChkProg, vs);
    p_glAttachShader(ChkProg, fs);
    p_glBindAttribLocation(ChkProg, 0, "a_pos");
    p_glBindAttribLocation(ChkProg, 1, "a_uv");
    p_glLinkProgram(ChkProg);
    p_glGetProgramiv(ChkProg, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512];

        p_glGetProgramInfoLog(ChkProg, sizeof log, NULL, log);
        fprintf(stderr, "pc-gpu3d: keep check refused -- the combine program"
                        " did not link: %s\n", log);
        return -1;
    }
    p_glGenTextures(1, &ChkTex);
    p_glGenFramebuffers(1, &ChkFbo);
    p_glGenTextures(6, ChkIn);
    return 0;
}

static void chk_tex(int unit, unsigned tex, int ifmt, int w, int h,
                    unsigned fmt, unsigned type, const void *data)
{
    p_glActiveTexture(GL_TEXTURE0 + (unsigned)unit);
    p_glBindTexture(GL_TEXTURE_2D, tex);
    p_glTexImage2D(GL_TEXTURE_2D, 0, ifmt, w, h, 0, fmt, type, data);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

static void chk_report(void)
{
    fprintf(stderr, "pc-gpu3d-keep-check: frames %llu pixels %llu differ %llu"
                    " (%llu under the 3D layer, %llu elsewhere), worst frame"
                    " %llu\n", ChkFrames, ChkPixels, ChkBad, ChkBadUnder,
            ChkBad - ChkBadUnder, ChkWorst);
    fflush(stderr);
}

void pc_gpu3d_gl_combine_check(const uint32_t *pix, unsigned pw,
                               const uint32_t *u1, const uint32_t *u2,
                               const uint8_t *st, const uint32_t *bl,
                               const uint32_t *ofs, unsigned mb,
                               const uint32_t *oracle)
{
    static const float quad[] = { -1.f, -1.f, 0.f, 0.f,  1.f, -1.f, 1.f, 0.f,
                                  -1.f,  1.f, 0.f, 1.f,  1.f,  1.f, 1.f, 1.f };
    static int refused;
    unsigned rs;
    int x, y;
    unsigned long long bad = 0, under = 0;

    if (!KeepOn || !KeepCheck || KeptThis < 0 || refused || pw == 0
        || pix == NULL || oracle == NULL) {
        return;
    }
    if (ChkProg == 0 && chk_up() != 0) {
        refused = 1;
        return;
    }
    rs = (unsigned)RndW / pw;
    if (rs < 1u || (int)(pw * rs) != RndW) {
        return;                         /* a grid the page does not describe */
    }
    if (ChkW != RndW || ChkH != RndH) {
        free(ChkBuf);
        ChkBuf = (unsigned char *)malloc((size_t)RndW * (size_t)RndH * 4u);
        if (ChkBuf == NULL) {
            refused = 1;
            return;
        }
        chk_tex(0, ChkTex, GL_RGBA, RndW, RndH, GL_RGBA, GL_UNSIGNED_BYTE,
                NULL);
        p_glBindFramebuffer(GL_FRAMEBUFFER, ChkFbo);
        p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                                 GL_TEXTURE_2D, ChkTex, 0);
        ChkW = RndW;
        ChkH = RndH;
    }

    /* The presenter's inputs, exactly as the page carries them. */
    chk_tex(0, ChkIn[0], GL_RGBA, (int)pw, 192, GL_RGBA, GL_UNSIGNED_BYTE,
            pix);
    chk_tex(1, ChkIn[1], GL_RGBA8UI, 256, 192, GL_RGBA_INTEGER,
            GL_UNSIGNED_BYTE, u1);
    chk_tex(2, ChkIn[2], GL_RGBA8UI, 256, 192, GL_RGBA_INTEGER,
            GL_UNSIGNED_BYTE, u2);
    chk_tex(3, ChkIn[3], GL_R8UI, 256, 192, GL_RED_INTEGER, GL_UNSIGNED_BYTE,
            st);
    chk_tex(4, ChkIn[4], GL_RGBA32UI, 192, 1, GL_RGBA_INTEGER, GL_UNSIGNED_INT,
            bl);
    chk_tex(5, ChkIn[5], GL_R32UI, 192, 1, GL_RED_INTEGER, GL_UNSIGNED_INT,
            ofs);
    p_glActiveTexture(GL_TEXTURE0 + 6u);
    p_glBindTexture(GL_TEXTURE_2D, KeepTex[KeepSlotBank[KeptThis]][KeptThis]);
    p_glActiveTexture(GL_TEXTURE0);

    p_glBindFramebuffer(GL_FRAMEBUFFER, ChkFbo);
    p_glViewport(0, 0, RndW, RndH);
    p_glDisable(GL_DEPTH_TEST);
    p_glDisable(GL_STENCIL_TEST);
    p_glDisable(GL_BLEND);
    p_glUseProgram(ChkProg);
    p_glUniform1i(p_glGetUniformLocation(ChkProg, "u_pix"), 0);
    p_glUniform1i(p_glGetUniformLocation(ChkProg, "u_u1"), 1);
    p_glUniform1i(p_glGetUniformLocation(ChkProg, "u_u2"), 2);
    p_glUniform1i(p_glGetUniformLocation(ChkProg, "u_st"), 3);
    p_glUniform1i(p_glGetUniformLocation(ChkProg, "u_bl"), 4);
    p_glUniform1i(p_glGetUniformLocation(ChkProg, "u_ofs"), 5);
    p_glUniform1i(p_glGetUniformLocation(ChkProg, "u_tex"), 6);
    p_glUniform1ui(p_glGetUniformLocation(ChkProg, "u_mb"), mb);
    p_glUniform1ui(p_glGetUniformLocation(ChkProg, "u_pw"), pw);
    p_glUniform1ui(p_glGetUniformLocation(ChkProg, "u_rs"), rs);
    /* Client-side: the frame's buffer is not this draw's. */
    p_glBindBuffer(GL_ARRAY_BUFFER, 0);
    p_glVertexAttribPointer(0, 2, GL_FLOAT, 0, 4 * (int)sizeof(float), quad);
    p_glVertexAttribPointer(1, 2, GL_FLOAT, 0, 4 * (int)sizeof(float),
                            quad + 2);
    p_glEnableVertexAttribArray(0);
    p_glEnableVertexAttribArray(1);
    p_glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    p_glReadPixels(0, 0, RndW, RndH, GL_RGBA, GL_UNSIGNED_BYTE, ChkBuf);
    /* Back to the producer's own state for the next frame. */
    p_glBindFramebuffer(GL_FRAMEBUFFER, Fbo);
    p_glUseProgram(Prog);
    p_glViewport(0, 0, RndW, RndH);

    for (y = 0; y < RndH; y++) {
        const unsigned char *got = &ChkBuf[(size_t)y * (size_t)RndW * 4u];
        const uint32_t *want = &oracle[(size_t)y * (size_t)RndW];
        const unsigned margin = (pw - 256u) / 2u;

        for (x = 0; x < RndW; x++) {
            uint32_t w = want[x];

            if (got[0] != ((w >> 16) & 0xFFu) || got[1] != ((w >> 8) & 0xFFu)
                || got[2] != (w & 0xFFu)) {
                unsigned nx = (unsigned)x / rs;

                if (KeepCheckFrames && bad < 4u) {
                    fprintf(stderr, "pc-gpu3d-keep-check-px: frame %llu (%d,%d)"
                                    " got %02X%02X%02X want %06X st %u\n",
                            ChkFrames, x, y, got[0], got[1], got[2],
                            w & 0xFFFFFFu,
                            (nx >= margin && nx < margin + 256u)
                                ? st[((unsigned)y / rs) * 256u + (nx - margin)]
                                : 255u);
                }
                bad++;
                if (nx >= margin && nx < margin + 256u
                    && (st[((unsigned)y / rs) * 256u + (nx - margin)] & 1u)) {
                    under++;
                }
            }
            got += 4;
        }
    }
    if (ChkFrames == 0) {
        atexit(chk_report);
    }
    ChkFrames++;
    ChkPixels += (unsigned long long)RndW * (unsigned long long)RndH;
    ChkBad += bad;
    ChkBadUnder += under;
    if (bad > ChkWorst) ChkWorst = bad;
    /* Which frames, beside the brightness word they were presented with, so
     * a fade's frames can be told from a steady one's. */
    if (KeepCheckFrames) {
        fprintf(stderr, "pc-gpu3d-keep-check-frame: %llu differ %llu under %llu"
                        " mb 0x%08X\n", ChkFrames, bad, under, mb);
    }
    if (ChkFrames % 300u == 0u) {
        chk_report();
    }
    {
        unsigned err = p_glGetError();

        if (err != GL_NO_ERROR) {
            fprintf(stderr, "pc-gpu3d: keep check stood down -- gl error"
                            " 0x%X\n", err);
            refused = 1;
        }
    }
}

/* The picture out of the FBO and into the rasterizer's own rows, eight
 * bits back down to the DS's six (and five of alpha) -- the exact inverse
 * of every expansion on the way in, done in the pass above and read
 * straight into the rows at their own stride. */
static void gl_land(unsigned final)
{
    static const float quad[] = { -1.f, -1.f, 1.f, -1.f, -1.f, 1.f,
                                  1.f, 1.f };
    uint32_t *row = pc_gpu3d_gl_row(0);
    int stride = (int)(pc_gpu3d_gl_row(1) - row);
    PC_BENCH_BEGIN(t0);

    p_glBindFramebuffer(GL_FRAMEBUFFER, PackFbo);
    p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                             GL_TEXTURE_2D, PackTex, 0);
    p_glUseProgram(PackProg);
    p_glActiveTexture(GL_TEXTURE0);
    p_glBindTexture(GL_TEXTURE_2D, final);
    p_glDisable(GL_BLEND);
    p_glDisable(GL_DEPTH_TEST);
    p_glDisable(GL_STENCIL_TEST);
    p_glColorMask(1, 1, 1, 1);
    /* Client-side: the frame's buffer is not this draw's. */
    p_glBindBuffer(GL_ARRAY_BUFFER, 0);
    p_glVertexAttribPointer(0, 2, GL_FLOAT, 0, 2 * (int)sizeof(float), quad);
    p_glEnableVertexAttribArray(0);
    p_glDisableVertexAttribArray(1);
    p_glDisableVertexAttribArray(2);
    p_glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    p_glUseProgram(Prog);
    if (pc_bench_on) {
        unsigned long long t1 = pc_bench_enter();

        GlNsPack += t1 - t0;
        t0 = t1;
    }

    /*
     * THE READ IS WHERE THE CPU USED TO STAND STILL. A plain glReadPixels
     * into memory finishes everything the card has queued before it
     * returns, so every millisecond of drawing -- the shadow, the lamps,
     * the daylight -- was being ADDED to the frame instead of running
     * beside it. Measured on the owner's GTX 1050 Ti: 2.5 ms with nothing
     * on, 4.8 ms with the map's lamps lit, for a transfer that needs about
     * 0.35 of one. The rest was waiting.
     *
     * So the read goes into a buffer object, which returns at once, and
     * the frame collected is the one ISSUED LAST TIME, which the card
     * finished long ago. The picture is a frame behind the 2D layers
     * composed around it; at sixty a second that is under seventeen
     * milliseconds of the world lagging the interface, and PC_GPU3D_ASYNC=0
     * takes the old path back for anyone who can see it.
     */
    if (gl_async_on() && PackPbo[0] != 0) {
        int i;

        if (PboW != RndW || PboH != RndH) {
            /* A grid that moved: the frame in flight is the wrong shape. */
            for (i = 0; i < 2; i++) {
                p_glBindBuffer(GL_PIXEL_PACK_BUFFER, PackPbo[i]);
                p_glBufferData(GL_PIXEL_PACK_BUFFER,
                               (long)((size_t)RndW * RndH * 4u), NULL,
                               GL_STREAM_READ);
            }
            PboW = RndW;
            PboH = RndH;
            PboFilled = 0;
        }
        p_glPixelStorei(GL_PACK_ROW_LENGTH, 0);
        p_glBindBuffer(GL_PIXEL_PACK_BUFFER, PackPbo[PboCur]);
        p_glReadPixels(0, 0, RndW, RndH, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        if (PboFilled) {
            const unsigned char *src;

            p_glBindBuffer(GL_PIXEL_PACK_BUFFER, PackPbo[PboCur ^ 1]);
            src = (const unsigned char *)p_glMapBufferRange(
                      GL_PIXEL_PACK_BUFFER, 0,
                      (long)((size_t)RndW * RndH * 4u), GL_MAP_READ_BIT);
            if (src != NULL) {
                /* Row by row: the destination is strided and the margins
                 * between its rows are the software rasterizer's, not
                 * ours to overwrite. */
                for (i = 0; i < RndH; i++) {
                    memcpy(row + (size_t)i * stride,
                           src + (size_t)i * RndW * 4u, (size_t)RndW * 4u);
                }
                p_glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
            }
        } else {
            /* Nothing in flight yet, and a first frame still owes a
             * picture: take this one the slow way so no frame is blank. */
            p_glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
            p_glPixelStorei(GL_PACK_ROW_LENGTH, stride);
            p_glReadPixels(0, 0, RndW, RndH, GL_RGBA, GL_UNSIGNED_BYTE, row);
            p_glPixelStorei(GL_PACK_ROW_LENGTH, 0);
        }
        p_glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        PboCur ^= 1;
        PboFilled = 1;
    } else {
        /* Straight into the rasterizer's rows. They are strided (the margins
         * the soft renderer's spans write into), which is what PACK_ROW_LENGTH
         * is for, and the byte order of an RGBA8 read is exactly the order the
         * row's uint32_t wants on every host this builds for. */
        p_glPixelStorei(GL_PACK_ROW_LENGTH, stride);
        p_glReadPixels(0, 0, RndW, RndH, GL_RGBA, GL_UNSIGNED_BYTE, row);
        p_glPixelStorei(GL_PACK_ROW_LENGTH, 0);
    }
    if (pc_bench_on) {
        GlNsRead += pc_bench_enter() - t0;
    }
}

int pc_gpu3d_gl_frame(struct PcGxPolygon **polys, int npolys)
{
    const PcGxRenderRegs *r = pc_gpu3d_render_regs();
    int reversed = 0, haveMode = 0, textured, fill, drawn = 0;
    int i, edge, mark, graded, dsfog, glow, lineBase;
    unsigned final;
    float grade[4];
    struct gl3d_batch *b;
    PC_BENCH_BEGIN(tdraw);

    if (!GlActive) {
        return -1;
    }
    KeptThis = -1;                      /* until this frame lands somewhere */
    /*
     * IN THE BACKGROUND (pc_gpu3d_gl_set_background) the frame is answered and
     * not drawn: 0 polygons, so the software rasterizer does not pick the
     * work up on the CPU, and no shadow pass, no draw, no landing and no
     * publish. In keep mode the frame names the last published slot, so a
     * presenter back before the next real frame shows the last picture; the
     * rows otherwise keep whatever they last held. Read once, here: a store
     * mid-frame takes effect on the next one.
     */
    if (__atomic_load_n(&GlBackground, __ATOMIC_RELAXED)) {
        GlBgFrames++;
        if (KeepOn && !KeepCheck) {
            keep_lock();
            if (KeepLatest >= 0 && KeepSlotSerial[KeepLatest] != 0u) {
                KeptThis = KeepLatest;
            }
            keep_unlock();
        }
        return 0;
    }
    /*
     * THE REFUSALS AS THEY HAPPEN, not at exit: an app the OS force-stops
     * never reaches gl_report(), and a run whose overworld frames fall back
     * to soft every few frames LOOKS like a defect -- two rasterizers' edges
     * alternating -- while every counter above says the producer is fine.
     * Every 300 calls, this window's deltas, and only when there were any.
     */
    {
        static unsigned long long calls, said[8];

        if (++calls % 300u == 0u) {
            int any = 0;

            for (i = 0; i < 8; i++) {
                if (GlRefused[i] != said[i]) any = 1;
            }
            if (any) {
                fprintf(stderr, "pc-gpu3d-gl: of the last 300 frames,"
                                " refused");
                for (i = 0; i < 8; i++) {
                    if (GlRefused[i] != said[i]) {
                        fprintf(stderr, " %s %llu", kRefusedName[i],
                                GlRefused[i] - said[i]);
                        said[i] = GlRefused[i];
                    }
                }
                fprintf(stderr, "\n");
                fflush(stderr);
            }
        }
    }
    if (r->DispCnt & (1u << 14)) {
        GlRefused[REF_CLEARIMG]++;
        return -1;
    }
    if (Fbo == 0 && gl_fbo_up() != 0) {
        /* The grid could not be built; nothing about the next frame will
         * differ, so the producer stands down for the run and says so. */
        GlActive = 0;
        fprintf(stderr, "pc-gpu3d: gl stood down -- the run continues on"
                        " soft\n");
        return -1;
    }
    /*
     * THE GRID MOVES, AND THIS PRODUCER USED TO BE SIZED ONCE. The soft
     * rasterizer's width follows the window: pc_view's view_retune_aspect()
     * widens it for a wide layout as soon as the viewer asks, frames into
     * the run, and its buffers are laid out for the maximum so RW simply
     * changes. This FBO and readback were sized at the first frame and
     * never again, so on a wide run gl_land() filled the first RndW
     * columns of every wider row and left the rest -- a world that stops
     * three quarters of the way across the panel, drawn with a frustum the
     * geometry engine had already widened (the owner's RG556, 2026-09-12).
     * A grid that moved is a frame's worth of storage to respecify, which
     * is nothing, and a producer that could not is a frame on soft.
     */
    if (pc_gpu3d_gl_grid_w() != RndW || pc_gpu3d_gl_grid_h() != RndH) {
        /*
         * AND A GRID THAT WOULD NOT COME IS ONE FRAME, NOT THE RUN. It used
         * to stand the producer down for the session, so one allocation the
         * driver refused at a wide layout put a phone on the CPU rasterizer
         * until the app was restarted. Now the storage goes back to the last
         * grid that worked (the kept ring was never touched -- keep_grid runs
         * only on success), the frame is the software rasterizer's, and the
         * new grid is tried again after a pause so a size that cannot be had
         * does not cost two respecifications every frame. Said once; a grid
         * the old size will not come back at either is the old stand-down.
         */
        static int failW, failH, failWait, failSaid;
        const int oldW = RndW, oldH = RndH;
        const int newW = pc_gpu3d_gl_grid_w(), newH = pc_gpu3d_gl_grid_h();

        if (newW == failW && newH == failH && failWait > 0) {
            failWait--;
            GlRefused[REF_ROOM]++;
            return -1;
        }
        RndW = newW;
        RndH = newH;
        if (gl_grid_apply() != 0) {
            RndW = oldW;
            RndH = oldH;
            failW = newW;
            failH = newH;
            failWait = 120;
            GlRefused[REF_ROOM]++;
            if (gl_grid_apply() != 0) {
                GlActive = 0;
                fprintf(stderr, "pc-gpu3d: gl stood down -- %d x %d would not"
                                " come and %d x %d would not come back; the run"
                                " continues on soft\n", newW, newH, oldW, oldH);
                return -1;
            }
            if (!failSaid) {
                failSaid = 1;
                fprintf(stderr, "pc-gpu3d: gl grid %d x %d would not come --"
                                " kept at %d x %d, frames at the new grid on"
                                " soft, tried again every 120 (said once)\n",
                        newW, newH, oldW, oldH);
            }
            return -1;
        }
        failW = failH = 0;
        failWait = 0;
        keep_grid();
        fprintf(stderr, "pc-gpu3d: gl grid now %d x %d\n", RndW, RndH);
    }
    textured = (r->DispCnt & 1u) != 0;
    FrameTextured = textured;
    FrameWater = 0;
    WaterCopied = 0;
    /* The DS fills the pixel an edge crosses on every row when
     * anti-aliasing or edge marking is on (pc_gpu3d_soft.c's l_filledge
     * and r_filledge), a pixel a point-sampled rasterizer leaves; the
     * edges go out as bands then (gl_emit_fill). */
    fill = (r->DispCnt & 0x30u) != 0;

    /* Build: one walk over the published list, in order -- the order IS
     * the picture for the translucent half. A new batch only when the
     * state or the image changes. */
    TexGen++;
    VertN = 0;
    FillN = 0;
    BatchN = 0;
    WNear = 0.0;
    LightSetN = 0;
    CurLightSet = 0;
    CurLightMask = 0;
    memset(LightSetUse, 0, sizeof LightSetUse);
    for (i = 0; i < npolys; i++) {
        const PcGxPolygon *p = polys[i];
        unsigned k;

        if (p->Degenerate || p->NumVertices < 3 || !p->WBuffer) {
            continue;
        }
        for (k = 0; k < p->NumVertices; k++) {
            double fw = (double)p->FinalZ[k];

            if (fw > 0.0 && (WNear == 0.0 || fw < WNear)) {
                WNear = fw;
            }
        }
    }
    if (WNear == 0.0) {
        WNear = 1.0;
    }
    gl_wind_frame();
    CurWind = 0;
    for (i = 0; i < npolys; i++) {
        const PcGxPolygon *p = polys[i];
        int tex = -1, texW = 1, texH = 1;
        uint8_t blend, depthWrite, depthEqual, filt;
        unsigned n, k;

        if (p->Degenerate || p->NumVertices < 3) {
            continue;
        }
        if (p->IsShadowMask || p->IsShadow) {
            GlRefused[REF_SHADOW]++;
            return -1;
        }
        if (((p->Attr >> 4) & 3u) != 0u) {
            GlRefused[REF_SHADING]++;
            return -1;
        }
        if (!haveMode) {
            reversed = p->WBuffer != 0;
            haveMode = 1;
        } else if ((p->WBuffer != 0) != reversed) {
            GlRefused[REF_MIXED]++;
            return -1;
        }

        if (textured && ((p->TexParam >> 26) & 7u) != 0u) {
            tex = gl_texture(p->TexParam, p->TexPalette);
            if (tex < 0) {
                GlRefused[REF_TEXTURE]++;
                return -1;
            }
            texW = TexCache[tex].w;
            texH = TexCache[tex].h;
        }

        blend = p->Translucent;
        /* An opaque polygon always writes depth; a translucent one only
         * with Attr bit 11 -- the DS's own rule, and the reason two
         * translucent surfaces behind each other both show. */
        depthWrite = p->Translucent ? (uint8_t)((p->Attr >> 11) & 1u) : 1u;
        depthEqual = (uint8_t)((p->Attr >> 14) & 1u);

        n = p->NumVertices;
        if (VertN + (int)(n - 2u) * 3 > GL3D_MAX_VERTS
            || FillN + (int)n * 6 > GL3D_MAX_VERTS * 6) {
            GlRefused[REF_ROOM]++;
            return -1;
        }
        filt = 0;
        if (FilterOn && tex >= 0) {
            /* A sprite is a polygon whose corners share a view depth -- the
             * same test gl_sprite() makes of a caster. */
            unsigned k;
            int32_t z0 = p->Vertices[0] != NULL ? p->Vertices[0]->ViewPos[2] : 0;

            filt = 0;
            for (k = 1; k < n; k++) {
                int32_t dz;

                if (p->Vertices[k] == NULL) break;
                dz = p->Vertices[k]->ViewPos[2] - z0;
                if (dz > 205 || dz < -205) {
                    filt = 1;           /* 0.05 units in 1/4096ths */
                    break;
                }
            }
        }
        if (BatchN == 0 || Batch[BatchN - 1].tex != tex
            || Batch[BatchN - 1].filt != filt
            || Batch[BatchN - 1].texparam != p->TexParam
            || Batch[BatchN - 1].blend != blend
            || Batch[BatchN - 1].depthWrite != depthWrite
            || Batch[BatchN - 1].depthEqual != depthEqual
            || Batch[BatchN - 1].polyid != (uint8_t)((p->Attr >> 24) & 0x3Fu)
            || Batch[BatchN - 1].fog != (uint8_t)((p->Attr >> 15) & 1u)) {
            if (BatchN >= GL3D_MAX_BATCH) {
                GlRefused[REF_ROOM]++;
                return -1;
            }
            b = &Batch[BatchN++];
            b->first = VertN;
            b->count = 0;
            b->tex = tex;
            b->filt = filt;
            b->texparam = p->TexParam;
            b->blend = blend;
            b->depthWrite = depthWrite;
            b->depthEqual = depthEqual;
            b->polyid = (uint8_t)((p->Attr >> 24) & 0x3Fu);
            b->fog = (uint8_t)((p->Attr >> 15) & 1u);
            b->ffirst = FillN;
            b->fcount = 0;
            b->bmin[0] = b->bmin[1] = b->bmin[2] = 1e30f;
            b->bmax[0] = b->bmax[1] = b->bmax[2] = -1e30f;
            b->lampN = 0;
        }

        if (LightMode != 0) {
            if (p->Lamp == 4) {
                if (!FrameWater && !p->WBuffer) {
                    unsigned a, bb;
                    float w1 = 0.0f, w2 = 0.0f, d1 = 0.0f, d2 = 0.0f;

                    for (a = 0; a < n; a++) {
                        if (p->Vertices[a] == NULL) break;
                        for (bb = a + 1; bb < n; bb++) {
                            if (p->Vertices[bb] == NULL) break;
                            w1 = -(float)p->Vertices[a]->ViewPos[2] / 4096.0f;
                            w2 = -(float)p->Vertices[bb]->ViewPos[2] / 4096.0f;
                            if (w1 > 1.0f && w2 > 1.0f && fabsf(w1 - w2) > 4.0f) {
                                d1 = (float)((double)p->FinalZ[a] / 16777215.0);
                                d2 = (float)((double)p->FinalZ[bb] / 16777215.0);
                                WaterZb = (d1 - d2) / (1.0f / w1 - 1.0f / w2);
                                WaterZa = d1 - WaterZb / w1;
                                FrameWater = 1;
                                break;
                            }
                        }
                        if (FrameWater) break;
                    }
                }
                if (p->WBuffer) {
                    FrameWater = 1;
                }
            }
            CurLightSet = gl_light_set(p);
            CurLightMask = p->Attr & 0xFu;
            LightSetUse[CurLightSet]++;
            CurFootOn = 0;
            CurBill = 0;
            CurWind = 0;
            if (WindFrame && (p->Lamp == 5 || p->Lamp == 6)) {
                float lo = 1e30f;

                for (k = 0; k < n; k++) {
                    float h;

                    if (p->Vertices[k] == NULL) {
                        break;
                    }
                    h = gl_wind_height(p->Vertices[k]);
                    if (h < lo) lo = h;
                }
                if (k == n) {
                    CurWind = p->Lamp;
                    CurWindMin = lo;
                }
            }
            if (n <= 10u) {
                float sv[10][3], xmin, xmax, ymin, ymax, sl;

                for (k = 0; k < n; k++) {
                    if (p->Vertices[k] == NULL) {
                        break;
                    }
                    sv[k][0] = (float)p->Vertices[k]->ViewPos[0] / 4096.0f;
                    sv[k][1] = (float)p->Vertices[k]->ViewPos[1] / 4096.0f;
                    sv[k][2] = (float)p->Vertices[k]->ViewPos[2] / 4096.0f;
                }
                sl = (float)sqrt((double)(Sun[0] * Sun[0] + Sun[1] * Sun[1]
                                        + Sun[2] * Sun[2]));
                if (k == n && gl_sprite(sv, (int)n, &xmin, &xmax, &ymin, &ymax)) {
                    CurBill = 1;
                    if (LightMode == 2) {
                        /* the feet, lifted a little toward the sun so the
                         * sprite's own upright caster does not shade them */
                        CurFootOn = 1;
                        CurFoot[0] = (xmin + xmax) * 0.5f;
                        CurFoot[1] = ymin;
                        CurFoot[2] = sv[0][2];
                        if (sl > 0.0f) {
                            CurFoot[0] += Sun[0] / sl * 3.0f;
                            CurFoot[1] += Sun[1] / sl * 3.0f;
                            CurFoot[2] += Sun[2] / sl * 3.0f;
                        }
                    }
                }
            }
        }
        /* A fan: (0, k, k+1); a quad is the n = 4 case with no branch. */
        for (k = 1; k + 1 < n; k++) {
            if (gl_emit(p, 0, texW, texH) != 0
                || gl_emit(p, k, texW, texH) != 0
                || gl_emit(p, k + 1, texW, texH) != 0) {
                VertN = Batch[BatchN - 1].first + Batch[BatchN - 1].count;
                break;
            }
            Batch[BatchN - 1].count += 3;
        }
        /* The edge fill, opaque only: a translucent one would blend its
         * own interior a second time, which the DS's same-ID skip
         * forbids, and a translucent edge is soft either way. */
        if (fill && !blend) {
            double cx = 0.0, cy = 0.0;

            for (k = 0; k < n; k++) {
                cx += (double)p->Vertices[k]->FinalPosition[0];
                cy += (double)p->Vertices[k]->FinalPosition[1];
            }
            cx /= (double)n;
            cy /= (double)n;
            for (k = 0; k < n; k++) {
                int e = gl_emit_fill(p, k, (k + 1u) % n, cx, cy, texW,
                                     texH);

                if (e < 0) {
                    FillN = Batch[BatchN - 1].ffirst
                          + Batch[BatchN - 1].fcount;
                    break;
                }
                if (e == 0) {
                    Batch[BatchN - 1].fcount += 6;
                }
            }
        }
        drawn++;
    }
    /* The edge fill behind the fans, one array for one set of pointers. */
    lineBase = VertN;
    if (FillN > 0) {
        memcpy(&Verts[(size_t)lineBase * GL3D_VF], FillVerts,
               (size_t)FillN * GL3D_VF * sizeof *Verts);
    }

    /* Draw. The clear happens whether or not there are polygons: an empty
     * list is the rear plane, never the previous frame. */
    /* Where the frame lands: a kept slot for the presenter, or the FBO's
     * own texture and then the rows. A frame DISPCAPCNT captures goes to
     * the rows whatever keep says -- the capture reads the native 3D line
     * (pc_gpu2d.c do_capture), and a fade that captured an empty layer
     * would wipe the world off the screen. */
    if (LightMode == 2) {
        gl_shadow_pass();
    }
    if (KeepOn && !((*(volatile uint32_t *)0x04000064u) & 0x80000000u)) {
        KeptThis = keep_pick();
    }
    final = KeptThis >= 0 ? KeepTex[KeepBank][KeptThis] : FboTex;
    /* Edge marking is a final pass over the drawn planes; a frame with
     * nothing drawn marks nothing and is the clear, straight to `final`.
     * The world's grade rides the same pass. */
    mark = (r->DispCnt & (1u << 5)) != 0;
    graded = gl_grade_now(grade);
    dsfog = (r->DispCnt & (1u << 7)) != 0;
    /* The glow rides the final pass too. Whether a lamp is lit is only
     * known once the lamps are bound, which is after the target is chosen,
     * so the pass is taken whenever the table holds any (an empty glow is
     * the pass copying the picture). */
    GlowRev = reversed;
    glow = GlowOn && LampsOn && LightMode != 0 && HeldN > 0
           && (NightW > 0.0f || !pc_gpu3d_scene_sunlit());
    edge = (mark || graded || dsfog || glow) && VertN > 0;
    gl_target(edge, final);
    gl_clear(r, reversed);
    if (edge) {
        static const float kNoId[4] = { 1.0f, 0.0f, 0.0f, 0.0f };

        p_glClearBufferfv(GL_COLOR, 1, kNoId);
    }

    if (VertN > 0) {
        const int stride = GL3D_VF * (int)sizeof(float);
        const size_t vf = sizeof(float);
        int uid = LightMode != 0 ? UIdLit : UId;

        p_glUseProgram(LightMode != 0 ? ProgLit : Prog);
        p_glBindBuffer(GL_ARRAY_BUFFER, VertVbo);
        p_glBufferData(GL_ARRAY_BUFFER,
                       (long)((size_t)(lineBase + FillN) * GL3D_VF * vf),
                       Verts, GL_STREAM_DRAW);
        p_glVertexAttribPointer(0, 4, GL_FLOAT, 0, stride, (const void *)0);
        p_glVertexAttribPointer(1, 4, GL_FLOAT, 0, stride,
                                (const void *)(4u * vf));
        p_glVertexAttribPointer(2, 2, GL_FLOAT, 0, stride,
                                (const void *)(8u * vf));
        p_glEnableVertexAttribArray(0);
        p_glEnableVertexAttribArray(1);
        p_glEnableVertexAttribArray(2);
        if (LightMode != 0) {
            static const int kWidth[7] = { 3, 4, 3, 3, 3, 3, 3 };
            static const int kAt[7] = { 10, 13, 17, 20, 23, 26, 29 };

            for (i = 0; i < 7; i++) {
                p_glVertexAttribPointer((unsigned)(3 + i), kWidth[i], GL_FLOAT,
                                        0, stride,
                                        (const void *)((size_t)kAt[i] * vf));
                p_glEnableVertexAttribArray((unsigned)(3 + i));
            }
            p_glUniform3fv(ULDir, GL3D_LIGHT_SETS * 4, &LightDir[0][0][0]);
            p_glUniform3fv(ULCol, GL3D_LIGHT_SETS * 4, &LightCol[0][0][0]);
            p_glUniform1i(UShOn, LightMode == 2 && ShadowOn ? 1 : 0);
            p_glUniform1i(UWaterOn, WaterOn ? 1 : 0);
            p_glUniform1i(UWDepOn, 0);
            gl_daylight_bind();
            if (LightMode == 2 && ShadowOn) {
                p_glUniformMatrix4fv(UShMat, 1, 0, ShadowMat);
                p_glUniform1f(UShTexel, 1.0f / (float)ShadowPx);
                p_glActiveTexture(GL_TEXTURE1);
                p_glBindTexture(GL_TEXTURE_2D, ShadowTex);
                p_glActiveTexture(GL_TEXTURE1 + 1u);
                p_glBindTexture(GL_TEXTURE_2D, ShadowTex);
                p_glActiveTexture(GL_TEXTURE0);
                gl_soft_bind(1);
            } else {
                gl_soft_bind(0);
            }
        }
        p_glEnable(GL_DEPTH_TEST);
        p_glEnable(GL_STENCIL_TEST);

        for (i = 0; i < BatchN; i++) {
            unsigned func;

            b = &Batch[i];
            if (b->count == 0) {
                continue;
            }

            /* Which end of the depth buffer is near is the frame's rule:
             * the usual GL_LESS for a Z frame, reversed for W. EQUAL is
             * the DS's decal-join test and stays EQUAL in both -- with
             * the honest caveat that the DS's is an integer window
             * (+/- 0x200) and GL's is exact, a raster-class difference
             * the diff prices rather than a tolerance anyone tunes. */
            func = b->depthEqual ? GL_EQUAL
                 : reversed ? GL_GREATER : GL_LESS;
            p_glDepthFunc(func);
            p_glDepthMask(b->depthWrite);
            /* The ID plane: written by an opaque draw, kept through a
             * blended one (alpha 0 against ONE_MINUS_SRC_ALPHA). */
            p_glUniform2f(uid, b->blend ? 1.0f
                               : (float)(b->polyid | (b->fog << 6)) / 255.0f,
                          b->blend ? 0.0f : 1.0f);

            /* This batch's lamps, not the frame's (the box each one fills
             * is worked out with the frame's set, above). Skipped entirely
             * when the map has none lit, which is every daylight hour. */
            if (LightMode != 0 && LampFrameN > 0) {
                float bl[GL3D_LAMPS][4], bc[GL3D_LAMPS][3];
                int li;

                for (li = 0; li < b->lampN; li++) {
                    memcpy(bl[li], LampPos[b->lamp[li]], sizeof bl[li]);
                    memcpy(bc[li], LampCol[b->lamp[li]], sizeof bc[li]);
                }
                if (b->lampN > 0) {
                    p_glUniform4fv(UPL, b->lampN, &bl[0][0]);
                    p_glUniform3fv(UPLCol, b->lampN, &bc[0][0]);
                }
                p_glUniform1i(UPLN, b->lampN);
            }
            p_glBindTexture(GL_TEXTURE_2D,
                            b->tex >= 0 ? TexCache[b->tex].name : WhiteTex);
            if (b->tex >= 0) {
                p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S,
                                  (int)gl_wrap(pc_gltex_wrap_s(b->texparam)));
                p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T,
                                  (int)gl_wrap(pc_gltex_wrap_t(b->texparam)));
                if (FilterOn) {
                    /* Set either way: one image serves a sprite and a wall
                     * in the same frame. */
                    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                                      b->filt ? GL_LINEAR_MIPMAP_LINEAR
                                              : GL_NEAREST);
                    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER,
                                      b->filt ? GL_LINEAR : GL_NEAREST);
                    if (FilterAniso > 1.0f) {
                        p_glTexParameterf(GL_TEXTURE_2D,
                                          GL_TEXTURE_MAX_ANISOTROPY_EXT,
                                          b->filt ? FilterAniso : 1.0f);
                    }
                    p_glUniform1f(LightMode != 0 ? UCutLit : UCut,
                                  b->filt && !b->blend ? 0.5f : 0.0f);
                    FilterBatches += b->filt;
                    FilterSprites += !b->filt;
                }
            }

            if (b->blend && LightMode != 0 && WaterOn && FrameWater
                && !WaterCopied && p_glBlitFramebuffer != NULL
                && gl_shore_now()) {
                /* The water's shore reads the ground under it: the depth
                 * plane as it stands after the opaque batches, copied out
                 * because a fragment may not sample the plane it tests
                 * against. A W-buffer frame's depth converts to distance;
                 * a Z frame's does not, and gets no shore. */
                WaterCopied = 1;
                p_glBindFramebuffer(GL_READ_FRAMEBUFFER, Fbo);
                p_glBindFramebuffer(GL_DRAW_FRAMEBUFFER, WaterFbo);
                p_glBlitFramebuffer(0, 0, RndW, RndH, 0, 0, RndW, RndH,
                                    GL_DEPTH_BUFFER_BIT, GL_NEAREST);
                p_glBindFramebuffer(GL_FRAMEBUFFER, Fbo);
                p_glUniform1i(UWDepOn, reversed ? 1 : 2);
                p_glUniform1f(UWNear, (float)WNear);
                p_glUniform1f(UWZa, WaterZa);
                p_glUniform1f(UWZb, WaterZb);
                p_glActiveTexture(GL_TEXTURE0 + 3u);
                p_glBindTexture(GL_TEXTURE_2D, WaterDepthTex);
                p_glActiveTexture(GL_TEXTURE0);
                if (!WaterSaid) {
                    WaterSaid = 1;
                    fprintf(stderr, "pc-gpu3d: water -- glint, sky and a"
                                    " shore; this frame is %s-buffered"
                                    " (depth = %.4f + %.2f / W)\n",
                            reversed ? "W" : "Z", WaterZa, WaterZb);
                }
            }
            if (b->blend) {
                /*
                 * Empty destination first: write the source as-is where
                 * nothing has been drawn and mark the pixel occupied;
                 * then the usual src-over where something has. The
                 * double-draw on a fresh pixel is deliberate and
                 * self-cancelling -- src blended over itself is src --
                 * which is what lets both passes walk the same batch (the
                 * 3DS derivation, kept whole).
                 */
                p_glDisable(GL_BLEND);
                p_glStencilFunc(GL_EQUAL, 0, 0xFFu);
                p_glStencilOp(GL_KEEP, GL_KEEP, GL_INCR);
                p_glDrawArrays(GL_TRIANGLES, b->first, b->count);

                p_glEnable(GL_BLEND);
                if (GlHaveMaxBlend) {
                    /* The DS keeps the larger of the two alphas; MAX is
                     * that exactly where the driver has it. */
                    p_glBlendEquationSeparate(GL_FUNC_ADD, GL_MAX_EXT);
                    p_glBlendFuncSeparate(GL_SRC_ALPHA,
                                          GL_ONE_MINUS_SRC_ALPHA,
                                          GL_ONE, GL_ONE);
                } else {
                    p_glBlendFuncSeparate(GL_SRC_ALPHA,
                                          GL_ONE_MINUS_SRC_ALPHA,
                                          GL_ONE, GL_ZERO);
                }
                p_glStencilFunc(GL_NOTEQUAL, 0, 0xFFu);
                p_glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
                p_glDrawArrays(GL_TRIANGLES, b->first, b->count);
                if (GlHaveMaxBlend) {
                    p_glBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
                }
            } else {
                p_glDisable(GL_BLEND);
                p_glStencilFunc(GL_ALWAYS, 0, 0x00u);
                p_glStencilOp(GL_KEEP, GL_KEEP, GL_INCR);
                p_glDrawArrays(GL_TRIANGLES, b->first, b->count);
                if (b->fcount > 0) {
                    p_glDrawArrays(GL_TRIANGLES, lineBase + b->ffirst,
                                   b->fcount);
                }
            }
        }
        if (LightMode != 0) {
            for (i = 3; i < 10; i++) {
                p_glDisableVertexAttribArray((unsigned)i);
            }
        }
        p_glDisable(GL_STENCIL_TEST);
        p_glDisable(GL_DEPTH_TEST);
        if (SoftSampler != 0u) {
            p_glBindSampler(2u, 0u);    /* the post pass reads unit 2 raw */
        }
    }
    if (!edge) {
        gl_discard(0, Fbo);             /* depth and stencil: read by nobody */
    }
    /* Last, the DS's own order: edge marking is a final pass. */
    if (edge) {
        /* The band in grid pixels: the grid is 192 rows a DS screen. */
        float band = OutlineW > 0.0f ? OutlineW * (float)RndH / 192.0f
                                     : 1.0f;

        if (band > 8.0f) band = 8.0f;
        if (band < 1.0f) band = 1.0f;
        gl_post(r, reversed, final, mark, graded ? grade : NULL, dsfog,
                band);
        gl_discard(1, PostFbo);         /* the planes the final pass read */
        GradeFrames += (unsigned long long)graded;
        DsFogFrames += (unsigned long long)dsfog;
        GlowFrames += (unsigned long long)(GlowN > 0);
        OutlineFrames += (unsigned long long)(mark && band != 1.0f);
    }

    {
        unsigned err = p_glGetError();

        if (err != GL_NO_ERROR) {
            /* A frame that errored is not a frame to land: the software
             * rasterizer draws it and the count says how often. */
            GlRefused[REF_GLERR]++;
            KeptThis = -1;
            return -1;
        }
    }

    if (pc_bench_on) {
        GlNsDraw += pc_bench_enter() - tdraw;
    }
    if (KeptThis >= 0) {
        keep_publish(KeptThis);
        if (KeepCheck) {
            gl_land(final);             /* the rows too: the oracle's input */
        }
    } else {
        gl_land(final);
    }
    GlFrames++;
    GlPolys += (unsigned long long)drawn;
    return drawn;
}

static void gl_report(void)
{
    int i;

    fprintf(stderr, "pc-gpu3d-gl: frames %llu polygons %llu; refused",
            GlFrames, GlPolys);
    for (i = 0; i < 8; i++) {
        fprintf(stderr, " %s %llu", kRefusedName[i], GlRefused[i]);
    }
    fprintf(stderr, "\n");
    if (GlBgFrames > 0) {
        fprintf(stderr, "pc-gpu3d-gl: %llu frame(s) answered undrawn in the"
                        " background\n", GlBgFrames);
    }
    if (FilterOn) {
        fprintf(stderr, "pc-gpu3d-gl: textures filtered on %llu batch(es),"
                        " %llu sprite batch(es) left nearest\n",
                FilterBatches, FilterSprites);
    }
    if (DsFogFrames > 0) {
        fprintf(stderr, "pc-gpu3d-gl: the game's own fog drawn on %llu of"
                        " %llu frames\n", DsFogFrames, GlFrames);
    }
    if (WindFrames > 0) {
        fprintf(stderr, "pc-gpu3d-gl: wind on %llu of %llu frames\n",
                WindFrames, GlFrames);
    }
    if (WeatherFrames > 0) {
        fprintf(stderr, "pc-gpu3d-gl: weather on the ground on %llu of %llu"
                        " frames\n", WeatherFrames, GlFrames);
    }
    if (GlowFrames > 0 || GlowFitBad > 0) {
        fprintf(stderr, "pc-gpu3d-gl: lamps glowed on %llu of %llu frames,"
                        " %d frame(s) whose projection would not fit\n",
                GlowFrames, GlFrames, GlowFitBad);
    }
    if (OutlineW > 0.0f) {
        fprintf(stderr, "pc-gpu3d-gl: outlines drawn at the scale's width on"
                        " %llu of %llu frames\n", OutlineFrames, GlFrames);
    }
    if (GradeOn) {
        fprintf(stderr, "pc-gpu3d-gl: the world was graded on %llu of %llu"
                        " frames%s\n", GradeFrames, GlFrames,
                GradeFixed ? " (fixed by PC_GPU3D_GRADE)" : "");
    }
    if (pc_bench_on && GlFrames > 0) {
        fprintf(stderr, "pc-gpu3d-gl: a frame goes draw %.2f, read %.2f,"
                        " pack %.2f ms\n",
                GlNsDraw / 1e6 / (double)GlFrames,
                GlNsRead / 1e6 / (double)GlFrames,
                GlNsPack / 1e6 / (double)GlFrames);
    }
}

int pc_gpu3d_gl_select(void)
{
    const char *spec = getenv("PC_GPU3D");

    if (spec == NULL || spec[0] == '\0' || strcmp(spec, "soft") == 0) {
        return 0;
    }
    if (strcmp(spec, "gl") != 0) {
        return -1;
    }

    if (gl_context_up() != 0) {
        return 0;                   /* refused, said why, the run is soft */
    }
    {
        const char *half = getenv("PC_GPU3D_HALF");
        const char *keep = getenv("PC_GPU3D_KEEP");

        if (half != NULL && half[0] != '\0') {
            SampleOff = atof(half);
        }
        if (keep != NULL && keep[0] != '\0' && keep[0] != '0') {
            KeepWanted = 1;
        }
        keep = getenv("PC_GPU3D_KEEP_CHECK");
        if (keep != NULL && keep[0] != '\0' && keep[0] != '0') {
            KeepCheck = 1;
            KeepCheckFrames = keep[0] == '2';
        }
    }
    GlActive = 1;
    atexit(gl_report);
    fprintf(stderr, "pc-gpu3d: the gl producer answers this run's frames"
                    " (soft remains the oracle; --gpu3d-diff judges"
                    " them)\n");
    keep_up();
    return 0;
}

#else /* not linux */

int pc_gpu3d_gl_frame(struct PcGxPolygon **polys, int npolys)
{
    (void)polys;
    (void)npolys;
    return -1;
}

int pc_gpu3d_gl_keep(int on)
{
    (void)on;
    return 0;
}

int pc_gpu3d_gl_kept(void)
{
    return -1;
}

unsigned pc_gpu3d_gl_kept_serial(void)
{
    return 0u;
}

int pc_gpu3d_gl_acquire(struct pc_gpu3d_gl_kept *out)
{
    (void)out;
    return 0;
}

int pc_gpu3d_gl_acquire_slot(int slot, unsigned serial,
                             struct pc_gpu3d_gl_kept *out)
{
    (void)slot;
    (void)serial;
    (void)out;
    return 0;
}

void pc_gpu3d_gl_release(int slot, void *fence)
{
    (void)slot;
    (void)fence;
}

void *pc_gpu3d_gl_display(void)
{
    return NULL;
}

int pc_gpu3d_gl_kept_landed(void)
{
    return 0;
}

void pc_gpu3d_gl_combine_check(const uint32_t *pix, unsigned pw,
                               const uint32_t *u1, const uint32_t *u2,
                               const uint8_t *st, const uint32_t *bl,
                               const uint32_t *ofs, unsigned mb,
                               const uint32_t *oracle)
{
    (void)pix; (void)pw; (void)u1; (void)u2; (void)st; (void)bl; (void)ofs;
    (void)mb; (void)oracle;
}

int pc_gpu3d_gl_select(void)
{
    const char *spec = getenv("PC_GPU3D");

    if (spec == NULL || spec[0] == '\0' || strcmp(spec, "soft") == 0) {
        return 0;
    }
    if (strcmp(spec, "gl") != 0) {
        return -1;
    }
    fprintf(stderr, "pc-gpu3d: gl refused -- no context path for this"
                    " host\n");
    return 0;
}

#endif
