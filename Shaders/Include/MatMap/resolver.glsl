#include "../sceneSampling.glsl"
MatMapSample resolveSurface(uint elementID, vec2 uv) {
    Function P = Function(0.0, vec2(0.0));
    if (fragSurfaceInfo.z == SURFACE_MATMAP) {
        vec3 cached = textureLod(U_CACHE(fieldTexture), vec3(matMapFieldUV(fragFieldUV), float(elementID)), 0.0).rgb;
        P = Function(cached.x, cached.yz);
    }
    return MatMapSample(fragSurfaceInfo.x, fragSurfaceInfo.y, P, fragBoundary.x, fragBoundary.y, fragEmboss);
}