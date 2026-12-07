SurfaceData calculateSurface(vec2 uv, Function E, float e_f, float e_o, uint elementID) {

    vec2 p = (uv - 0.5) * panelSize;

    vec4 params = elements[elementID].disturbanceParams;
    uint type = elements[elementID].disturbanceType;

    float d_f = params.x;
    float d_o = params.y;

    Function R = ripple(p);
    Function D = Function(0.0, vec2(0.0));

    if (type != DISTURBANCE_NONE && (d_f != 0.0 || d_o != 0.0)) D = disturbance(p, type, params.z, params.w, elements[elementID].disturbanceSpeed, elements[elementID].disturbanceSeed);

    Function F = field(p, R, E, e_f);

    F.value += d_f * D.value;
    F.gradient += d_f * D.gradient;

    Function H = height(F, R, E, e_o);

    H.value += b * d_o * D.value;
    H.gradient += b * d_o * D.gradient;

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