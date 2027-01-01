/*
 * Copyright (C) 2021      Andy Nguyen
 * Copyright (C) 2021      Rinnegatamante
 * Copyright (C) 2022-2023 Volodymyr Atamanenko
 *
 * This software may be modified and distributed under the terms
 * of the MIT license. See the LICENSE file for details.
 */

/**
 * @file  glutil.h
 * @brief OpenGL API initializer, related functions.
 */

#ifndef SOLOADER_GLUTIL_H
#define SOLOADER_GLUTIL_H

#include <vitaGL.h>

#ifdef __cplusplus
extern "C" {
#endif

void gl_init();

EGLBoolean eglInitialize_soloader(EGLDisplay dpy, EGLint *major, EGLint *minor);

EGLBoolean eglMakeCurrent_soloader(EGLDisplay dpy, EGLSurface draw, EGLSurface read, EGLContext ctx);

EGLBoolean eglSwapBuffers_soloader(EGLDisplay dpy, EGLSurface surface);

void gl_preload();

void gl_swap();

void glActiveTexture_soloader(GLenum texture);

void glBindTexture_soloader(GLenum target, GLuint texture);

void glGetIntegerv_soloader(GLenum pname, GLint *data);

GLenum glGetError_soloader();

void glDeleteTextures_soloader(GLsizei n, const GLuint *textures);

void glPixelStorei_soloader(GLenum pname, GLint param);

void glTexParameteri_soloader(GLenum target, GLenum pname, GLint param);

void glCompileShader_soloader(GLuint shader);

void glShaderSource_soloader(GLuint shader, GLsizei count,
                             const GLchar **string, const GLint *_length);

#ifdef __cplusplus
};
#endif

#endif // SOLOADER_GLUTIL_H
