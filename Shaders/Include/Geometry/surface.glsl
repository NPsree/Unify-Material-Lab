#include "../sceneSampling.glsl"
SurfaceData finishSurface(vec2 p, Function H, float fieldValue, float edgeDistance) {
    PROFILE_BEGIN(6);
    SurfaceData S;

    S.position = vec3(p, H.value);
    S.normal = normalize(vec3(-H.gradient, 1.0));
    S.positionDx = dFdx(S.position);
    S.positionDy = dFdy(S.position);

    S.normalDx = dFdx(S.normal);
    S.normalDy = dFdy(S.normal);
    S.fieldValue = fieldValue;
    S.edgeDistance = edgeDistance;
    S.fringeSample = vec4(0.0);
    S.opacity = smoothstep(0.0, edgeBlendWidth, edgeDistance) * qt_Opacity;

    vec3 I = vec3(0.0, 0.0, -1.0);
    vec3 reflected = reflect(I, S.normal);

    S.envUV = environmentUVUnit(reflected);
    // S.envUV = reflected.xy * 0.5 + 0.5;
    S.envDx = dFdx(S.envUV);
    S.envDy = dFdy(S.envUV);

    S.envDx.x -= round(S.envDx.x);
    S.envDy.x -= round(S.envDy.x);
    PROFILE_END(6);

    return S;
}

SurfaceData calculateSurface(vec2 uv, Function E, float e_f, float e_o, uint elementID, MatMapSample M) {

    vec2 p = (uv - 0.5) * panelSize;

    if (SURFACE_CACHE_ENABLED != 0u) {
        vec4 packedSurface = textureLod(U_CACHE(surfaceTexture), vec3(fragFieldUV, float(elementID)), 0.0);
        // Only the sign is used for discard. Opacity uses the distance itself.
        return finishSurface(p, Function(packedSurface.x, packedSurface.yz), packedSurface.w, packedSurface.w);
    }

    PROFILE_BEGIN(2);
    Function R = ripple(p);
    // Function R = Function(0.0, vec2(0.0));
    PROFILE_END(2);

    PROFILE_BEGIN(3);
    Function zero = Function(0.0, vec2(0.0));
    DisturbanceContribution elementDisturbance = DisturbanceContribution(zero, zero);
    if ((fragSurfaceInfo.w & 1u) != 0u && !testEnabled(TEST_NO_ELEMENT_DISTURBANCE)) {
        elementDisturbance = resolveElementDisturbance(p, elementID);
    }
    PROFILE_END(3);

    PROFILE_BEGIN(4);
    DisturbanceContribution materialDisturbance = DisturbanceContribution(zero, zero);
    if ((fragSurfaceInfo.w & 2u) != 0u && !testEnabled(TEST_NO_MATERIAL_DISTURBANCE)) {
        materialDisturbance = resolveBlendedDisturbance(p, M);
    }
    PROFILE_END(4);

    PROFILE_BEGIN(5);
    DisturbanceContribution D = addDisturbances(elementDisturbance, materialDisturbance);

    Function F, H;
    cumulativeGeometry(p, R, E, e_f, e_o, D, F, H);
    PROFILE_END(5);

    return finishSurface(p, H, F.value, signedEdgeDistance(F));
}
