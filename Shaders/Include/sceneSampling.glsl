#ifndef UNIFY_SCENE_SAMPLING_GLSL
#define UNIFY_SCENE_SAMPLING_GLSL

#ifdef UNIFY_SHARED_SAMPLERS

    // Clamp U / Clamp V
    layout(set = 0, binding = 39) uniform sampler unifyClamp;

    #ifdef UNIFY_MATERIAL_PASS

        // Repeat U / Clamp V
        layout(set = 0, binding = 40) uniform sampler unifyRepeatX;

        // Repeat U / Repeat V
        layout(set = 0, binding = 41) uniform sampler unifyRepeatXY;

    #endif

    #define U_IMAGE texture2D
    #define U_ARRAY texture2DArray

    #define U_CLAMP(t) sampler2D(t, unifyClamp)
    #define U_CACHE(t) sampler2DArray(t, unifyClamp)
    #define U_ENV(t) sampler2D(t, unifyRepeatX)
    #define U_TILE(t) sampler2D(t, unifyRepeatXY)

#else

    #define U_IMAGE sampler2D
    #define U_ARRAY sampler2DArray

    #define U_CLAMP(t) t
    #define U_CACHE(t) t
    #define U_ENV(t) t
    #define U_TILE(t) t

#endif

#endif