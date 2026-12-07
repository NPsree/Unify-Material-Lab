SurfaceData calculateSurface(vec2 uv, Function E, float e_f, float e_o, uint elementID, MatMapSample M) {

    vec2 p = (uv - 0.5) * panelSize;

    Function R = ripple(p);

    DisturbanceContribution elementDisturbance = evaluateDisturbance(p, elements[elementID].disturbance);
    DisturbanceContribution materialDisturbance = resolveMaterialDisturbance(p, M);

    DisturbanceContribution D = addDisturbances(elementDisturbance, materialDisturbance);

    Function F = field(p, R, E, e_f);

    F.value += D.field.value;
    F.gradient += D.field.gradient;

    Function H = height(F, R, E, e_o);

    H.value += b * D.offset.value;
    H.gradient += b * D.offset.gradient;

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

    S.envUV = environmentUV(reflected);
    S.envDx = dFdx(S.envUV);
    S.envDy = dFdy(S.envUV);

    S.envDx.x -= round(S.envDx.x);
    S.envDy.x -= round(S.envDy.x);

    return S;
}