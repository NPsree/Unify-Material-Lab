SurfaceData calculateSurface(vec2 uv, Function E, float e_f, float e_o, uint elementID, MatMapSample M) {

    vec2 p = (uv - 0.5) * panelSize;

    PROFILE_BEGIN(2);
    Function R = ripple(p);
    // Function R = Function(0.0, vec2(0.0));
    PROFILE_END(2);

    PROFILE_BEGIN(3);
    Function zero = Function(0.0, vec2(0.0));
    DisturbanceContribution elementDisturbance = DisturbanceContribution(zero, zero);
    if ((fragSurfaceInfo.w & 1u) != 0u && !testEnabled(TEST_NO_ELEMENT_DISTURBANCE)) {
        elementDisturbance = evaluateDisturbance(p, loadElementDisturbance(elementID));
    }
    PROFILE_END(3);

    PROFILE_BEGIN(4);
    DisturbanceContribution materialDisturbance = DisturbanceContribution(zero, zero);
    if ((fragSurfaceInfo.w & 2u) != 0u && !testEnabled(TEST_NO_MATERIAL_DISTURBANCE)) {
        materialDisturbance = resolveMaterialDisturbance(p, M);
    }
    PROFILE_END(4);

    PROFILE_BEGIN(5);
    DisturbanceContribution D = addDisturbances(elementDisturbance, materialDisturbance);

    Function F = field(p, R, E, e_f);

    F.value += D.field.value;
    F.gradient += D.field.gradient;

    Function H = height(F, R, E, e_o);
    // Function H = Function(
    //     b * (0.5 + 0.5 * F.value + e_o * E.value) + c_o * R.value,
    //     b * (0.5 * F.gradient + e_o * E.gradient) + c_o * R.gradient
    // );

    H.value += b * D.offset.value;
    H.gradient += b * D.offset.gradient;
    PROFILE_END(5);

    PROFILE_BEGIN(6);
    SurfaceData S;

    S.position = vec3(p, H.value);
    S.normal = normalize(vec3(-H.gradient, 1.0));
    S.positionDx = dFdx(S.position);
    S.positionDy = dFdy(S.position);

    S.normalDx = dFdx(S.normal);
    S.normalDy = dFdy(S.normal);
    S.fieldValue = F.value;

    float edgeDistance = F.value / max(length(F.gradient), 0.00001);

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