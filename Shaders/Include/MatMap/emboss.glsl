#include "../sceneSampling.glsl"
Function resolveEmbossTransition(Function P, float width) {
    if (EMBOSS_CACHE_MODE == 0u || width <= 0.0) return filteredEmbossTransition(P, width);
    float invWidth   = 1.0 / width;
    float u          = 0.5 + P.value * invWidth;
    if           (u <= -0.1) return Function(0.0, vec2(0.0));
    if           (u >= 1.1) return Function(1.0, vec2(0.0));
    float resolution = float(textureSize(U_CACHE(embossTexture), 0).x);
    float s          = (u + 0.1) / 1.2;
    float x          = (s * (resolution - 1.0) + 0.5) / resolution;
    vec2 E           = textureLod(U_CACHE(embossTexture), vec3(x, 0.5, 0.0), 0.0).rg;
    return Function(E.x, E.y * invWidth * P.gradient);
}

Function embossField(MatMapSample M) {
    if (testEnabled(TEST_NO_EMBOSS))   return Function(0.0, vec2(0.0));
    if (!embossActive(M.emboss))       return Function(0.0, vec2(0.0));
    if (testEnabled(TEST_HARD_EMBOSS)) return Function(M.field.value > 0.0 ? 1.0 : 0.0, vec2(0.0));
    if (EMBOSS_CACHE_MODE == 2u) {
        int embossLayer = int(fragElementID) + textureSize(U_CACHE(fieldTexture), 0).z / 2;
        vec3 cached     = textureLod(U_CACHE(fieldTexture), vec3(matMapFieldUV(fragFieldUV), float(embossLayer)), 0.0).rgb;
        return Function(cached.x, cached.yz);
    }
    return resolveEmbossTransition(M.field, M.emboss.w);
}
