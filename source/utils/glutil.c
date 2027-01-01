/*
 * Copyright (C) 2021      Andy Nguyen
 * Copyright (C) 2021      Rinnegatamante
 * Copyright (C) 2022-2023 Volodymyr Atamanenko
 *
 * This software may be modified and distributed under the terms
 * of the MIT license. See the LICENSE file for details.
 */

#include "utils/glutil.h"

#include "utils/utils.h"
#include "utils/dialog.h"
#include "utils/logger.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <pthread.h>
#include <string.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/io/stat.h>

// Missing from vitaGL.h
#define GL_GENERATE_MIPMAP 0x8191

// Helpers for our handling of shaders
GLboolean skip_next_compile = GL_FALSE;
char next_shader_fname[256];
void load_shader(GLuint shader, const char * string, size_t length);

void gl_preload() {
    if (!file_exists("ur0:/data/libshacccg.suprx")
        && !file_exists("ur0:/data/external/libshacccg.suprx")) {
        fatal_error("Error: libshacccg.suprx is not installed. "
                    "Google \"ShaRKBR33D\" for quick installation.");
    }

#ifdef USE_GLSL_SHADERS
    vglSetSemanticBindingMode(VGL_MODE_POSTPONED);
#endif
}

void gl_init() {
    // Called for every eglInitialize(), but vitaGL can only be started once
    static bool initialized = false;
    if (initialized) return;
    initialized = true;
    vglInitExtended(0, 960, 544, 6 * 1024 * 1024, SCE_GXM_MULTISAMPLE_4X);
    l_success("vitaGL initialized.");
}

// vitaGL's own eglInitialize() doesn't start vitaGL
EGLBoolean eglInitialize_soloader(EGLDisplay dpy, EGLint *major, EGLint *minor) {
    l_debug("eglInitialize(%p)", dpy);
    gl_init();
    return eglInitialize(dpy, major, minor);
}

/*
 * The game loads levels on a second thread while the main thread draws the
 * loading screen. New textures get their settings on that thread too, before they
 * exist (so with -1 as their id). On Android that does nothing, because only the
 * main thread has a GL context. vitaGL has one state for all threads, so it would
 * switch textures in the middle of what the main thread is doing. The functions
 * below therefore ignore every thread but the one that has the context.
 */
static volatile SceUID gl_thread;

static bool on_gl_thread() {
    return !gl_thread || sceKernelGetThreadId() == gl_thread;
}

EGLBoolean eglMakeCurrent_soloader(EGLDisplay dpy, EGLSurface draw, EGLSurface read, EGLContext ctx) {
    if (ctx) gl_thread = sceKernelGetThreadId();
    return eglMakeCurrent(dpy, draw, read, ctx);
}

void glActiveTexture_soloader(GLenum texture) {
    if (on_gl_thread()) glActiveTexture(texture);
}

void glBindTexture_soloader(GLenum target, GLuint texture) {
    if (on_gl_thread()) glBindTexture(target, texture);
}

void glGetIntegerv_soloader(GLenum pname, GLint *data) {
    if (on_gl_thread()) glGetIntegerv(pname, data);
}

GLenum glGetError_soloader() {
    return on_gl_thread() ? glGetError() : GL_NO_ERROR;
}

// Textures deleted on another thread would leak if that was ignored, so keep
// them for the main thread to delete
static pthread_mutex_t deleted_lock = PTHREAD_MUTEX_INITIALIZER;
static GLuint *deleted;
static int num_deleted, max_deleted;

void glDeleteTextures_soloader(GLsizei n, const GLuint *textures) {
    if (on_gl_thread()) {
        glDeleteTextures(n, textures);
        return;
    }
    pthread_mutex_lock(&deleted_lock);
    for (int i = 0; i < n; i++) {
        if (num_deleted == max_deleted) {
            GLuint *bigger = realloc(deleted, (max_deleted + 256) * sizeof(GLuint));
            if (!bigger) break;
            deleted = bigger;
            max_deleted += 256;
        }
        deleted[num_deleted++] = textures[i];
    }
    pthread_mutex_unlock(&deleted_lock);
}

EGLBoolean eglSwapBuffers_soloader(EGLDisplay dpy, EGLSurface surface) {
    pthread_mutex_lock(&deleted_lock);
    if (num_deleted) glDeleteTextures(num_deleted, deleted);
    num_deleted = 0;
    pthread_mutex_unlock(&deleted_lock);
    return eglSwapBuffers(dpy, surface);
}

// The game treats any GL error while creating a texture as a failure, so the
// settings that vitaGL doesn't know have to be handled before they reach it.
void glPixelStorei_soloader(GLenum pname, GLint param) {
    // vitaGL always reads rows as tightly packed, which is what the game asks for
    if (pname == GL_UNPACK_ALIGNMENT && param == 1) return;
    glPixelStorei(pname, param);
}

void glTexParameteri_soloader(GLenum target, GLenum pname, GLint param) {
    if (!on_gl_thread()) return;
    // OpenGL ES 1 setting. The game enables it right after uploading the texture.
    if (pname == GL_GENERATE_MIPMAP) {
        if (param) glGenerateMipmap(target);
        return;
    }
    glTexParameteri(target, pname, param);
}

void gl_swap() {
    vglSwapBuffers(GL_FALSE);
}

void glShaderSource_soloader(GLuint shader, GLsizei count,
                             const GLchar **string, const GLint *_length) {
#ifdef DEBUG_OPENGL
    sceClibPrintf("[gl_dbg] glShaderSource<%p>(shader: %i, count: %i, string: %p, length: %p)\n", __builtin_return_address(0), shader, count, string, _length);
#endif
    if (!string) {
        l_error("<%p> Shader source string is NULL, count: %i",
                   __builtin_return_address(0), count);
        skip_next_compile = GL_TRUE;
        return;
    } else if (!*string) {
        l_error("<%p> Shader source *string is NULL, count: %i",
                   __builtin_return_address(0), count);
        skip_next_compile = GL_TRUE;
        return;
    }

    size_t total_length = 0;

    for (int i = 0; i < count; ++i) {
        if (!_length) {
            total_length += strlen(string[i]);
        } else {
            total_length += _length[i];
        }
    }

    char * str = malloc(total_length+1);
    size_t l = 0;

    for (int i = 0; i < count; ++i) {
        if (!_length) {
            memcpy(str + l, string[i], strlen(string[i]));
            l += strlen(string[i]);
        } else {
            memcpy(str + l, string[i], _length[i]);
            l += _length[i];
        }
    }
    str[total_length] = '\0';

    load_shader(shader, str, strlen(str));

    free(str);
}

void glCompileShader_soloader(GLuint shader) {
#ifdef DEBUG_OPENGL
    sceClibPrintf("[gl_dbg] glCompileShader<%p>(shader: %i)\n", __builtin_return_address(0), shader);
#endif

#ifndef USE_GXP_SHADERS
    if (!skip_next_compile) {
        glCompileShader(shader);
#ifdef DUMP_COMPILED_SHADERS
        void *bin = vglMalloc(32 * 1024);
        GLsizei len;
        vglGetShaderBinary(shader, 32 * 1024, &len, bin);
        file_save(next_shader_fname, bin, len);
        vglFree(bin);
#endif
    }
    skip_next_compile = GL_FALSE;
#endif
}

#if defined(USE_GLSL_SHADERS) && defined(DUMP_COMPILED_SHADERS)
void load_shader(GLuint shader, const char * string, size_t length) {
    char* sha_name = str_sha1sum(string, length);

    char gxp_path[256];
    snprintf(gxp_path, sizeof(gxp_path), DATA_PATH"gxp/%s.gxp", sha_name);

    if (file_exists(gxp_path)) {
        uint8_t *buffer;
        size_t size;

        file_load(gxp_path, &buffer, &size);

        glShaderBinary(1, &shader, 0, buffer, (int32_t) size);

        free(buffer);
        skip_next_compile = GL_TRUE;
    } else {
        glShaderSource(shader, 1, &string, &length);
        strcpy(next_shader_fname, gxp_path);
    }

    free(sha_name);
}
#elif defined(USE_GLSL_SHADERS)
void load_shader(GLuint shader, const char * string, size_t length) {
    glShaderSource(shader, 1, &string, &length);
}
#elif defined(USE_CG_SHADERS) && defined(DUMP_COMPILED_SHADERS)
void load_shader(GLuint shader, const char * string, size_t length) {
    char* sha_name = str_sha1sum(string, length);

    char gxp_path[256];
    char cg_path[256];
    snprintf(gxp_path, sizeof(gxp_path), DATA_PATH"gxp/%s.gxp", sha_name);
    snprintf(cg_path, sizeof(cg_path), DATA_PATH"cg/%s.cg", sha_name);

    if (file_exists(gxp_path)) {
        uint8_t *buffer;
        size_t size;

        file_load(gxp_path, &buffer, &size);

        glShaderBinary(1, &shader, 0, buffer, (int32_t) size);

        free(buffer);
        skip_next_compile = GL_TRUE;
    } else if (file_exists(cg_path)) {
        char *buffer;
        size_t size;

        file_load(cg_path, (uint8_t **) &buffer, &size);

        glShaderSource(shader, 1, &string, &size);
        strcpy(next_shader_fname, gxp_path);

        free(buffer);
        skip_next_compile = GL_FALSE;
    } else {
        l_warn("Encountered an untranslated shader %s, saving GLSL "
               "and using a dummy shader.", sha_name);

        char glsl_path[256];
        snprintf(glsl_path, sizeof(glsl_path), DATA_PATH"glsl/%s.glsl", sha_name);
        file_mkpath(glsl_path, 0777);
        file_save(glsl_path, (const uint8_t *) string, length);

        if (strstr(string, "gl_FragColor")) {
            const char *dummy_shader = "float4 main() { return float4(1.0,1.0,1.0,1.0); }";
            int32_t dummy_shader_len = (int32_t) strlen(dummy_shader);
            glShaderSource(shader, 1, &dummy_shader, &dummy_shader_len);
        } else {
            const char *dummy_shader = "void main(float4 out gl_Position : POSITION ) { gl_Position = float4(1.0,1.0,1.0,1.0); }";
            int32_t dummy_shader_len = (int32_t) strlen(dummy_shader);
            glShaderSource(shader, 1, &dummy_shader, &dummy_shader_len);
        }

        skip_next_compile = GL_FALSE;
    }

    free(sha_name);
}
#elif defined(USE_CG_SHADERS) || defined(USE_GXP_SHADERS)
void load_shader(GLuint shader, const char * string, size_t length) {
    char* sha_name = str_sha1sum(string, length);

    char path[256];
#ifdef USE_CG_SHADERS
    snprintf(path, sizeof(path), DATA_PATH"cg/%s.cg", sha_name);
#else
    snprintf(path, sizeof(path), DATA_PATH"gxp/%s.gxp", sha_name);
#endif

    if (file_exists(path)) {
#ifdef USE_CG_SHADERS
        char *buffer;
        size_t size;

        file_load(path, (uint8_t **) &buffer, &size);

        glShaderSource(shader, 1, &string, &size);

        free(buffer);
#else
        uint8_t *buffer;
        size_t size;

        file_load(path, &buffer, &size);

        glShaderBinary(1, &shader, 0, buffer, (int32_t) size);

        free(buffer);
#endif
    } else {
        l_warn("Encountered an untranslated shader %s, saving GLSL "
               "and using a dummy shader.", sha_name);

        char glsl_path[256];
        snprintf(glsl_path, sizeof(glsl_path), DATA_PATH"glsl/%s.glsl", sha_name);
        file_mkpath(glsl_path, 0777);
        file_save(glsl_path, (const uint8_t *) string, length);

        if (strstr(string, "gl_FragColor")) {
            const char *dummy_shader = "float4 main() { return float4(1.0,1.0,1.0,1.0); }";
            int32_t dummy_shader_len = (int32_t) strlen(dummy_shader);
            glShaderSource(shader, 1, &dummy_shader, &dummy_shader_len);
        } else {
            const char *dummy_shader = "void main(float4 out gl_Position : POSITION ) { gl_Position = float4(1.0,1.0,1.0,1.0); }";
            int32_t dummy_shader_len = (int32_t) strlen(dummy_shader);
            glShaderSource(shader, 1, &dummy_shader, &dummy_shader_len);
        }
    }

    free(sha_name);
}
#else
#error "Define one of (USE_GLSL_SHADERS, USE_CG_SHADERS, USE_GXP_SHADERS)"
#endif
