#ifndef SOLOADER_SLES_H
#define SOLOADER_SLES_H

#include <SLES/OpenSLES.h>
#include <falso_ndk/FalsoNDK.h>

// slCreateEngine() whose audio players also accept Android file descriptors
SLresult slCreateEngine_soloader(SLObjectItf *engine, SLuint32 numOptions,
                                 const SLEngineOption *options, SLuint32 numInterfaces,
                                 const SLInterfaceID *ids, const SLboolean *required);

int AAsset_openFileDescriptor_soloader(AAsset *asset, off_t *start, off_t *length);

#endif
