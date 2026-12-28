#pragma once

#include "ll/api/base/CompilerPredefine.h"

#ifndef SKS_CORE_API
#ifdef SKS_CORE_EXPORT
#define SKS_CORE_API [[maybe_unused]] LL_SHARED_EXPORT
#else
#define SKS_CORE_API [[maybe_unused]] LL_SHARED_IMPORT
#endif
#endif

#ifndef SKS_CORE_NDAPI
#define SKS_CORE_NDAPI [[nodiscard]] SKS_CORE_API
#endif

#ifndef SKS_DISABLE_COPY_AND_MOVE
#define SKS_DISABLE_COPY_AND_MOVE(ClassName)                                                                           \
    ClassName(ClassName const&)            = delete;                                                                   \
    ClassName(ClassName&&)                 = delete;                                                                   \
    ClassName& operator=(ClassName const&) = delete;                                                                   \
    ClassName& operator=(ClassName&&)      = delete
#endif
