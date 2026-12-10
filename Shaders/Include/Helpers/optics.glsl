float metal_F0_lambda(float lambda) {
    if (lambda < 550.0) {
        float t = clamp((lambda - 460.0) / 90.0, 0.0, 1.0);
        return mix(metalReflectance.b, metalReflectance.g, t);
    }
    float t = clamp((lambda - 550.0) / 60.0, 0.0, 1.0);
    return mix(metalReflectance.g, metalReflectance.r, t);
}

float kappa_lambda(float lambda, float mu_a) {
    float F0 = clamp(metal_F0_lambda(lambda), 0.0, 0.9999);
    float p = mu_a + 1.0;
    float k2 = 4.0 * mu_a / (1.0 - F0) - p * p;
    return sqrt(max(k2, 0.0));
}

float mu_lambda(float lambda) {
    return mu + (dispersion * 1000000 / (lambda * lambda));
}

float metal_mu_lambda(float lambda) {
    return max(metalMu + metalDispersion * 1000000.0 * (1.0 / (lambda * lambda) - 1.0 / (550.0 * 550.0)), 0.001);
}

float fresnelExact(float cosI, float mu_a, float k) {

    cosI = clamp(cosI, 0.0, 1.0);

    if (mu_a == 1.0 && k == 0.0)
        return 0.0;

    if (cosI <= 0.0)
        return 1.0;

    float cos2 = cosI * cosI;
    float sin2 = 1.0 - cos2;

    float mu2 = mu_a * mu_a;
    float k2 = k * k;

    float q = mu2 - k2 - sin2;

    float ab2 = sqrt(q * q + 4.0 * mu2 * k2);

    float a = sqrt(max(0.5 * (ab2 + q), 0.0));

    // Perpendicular polarization
    float s1 = ab2 + cos2;
    float s2 = 2.0 * a * cosI;

    float Rs = (s1 - s2) / (s1 + s2);

    // Parallel polarization
    float p1 = ab2 * cos2 + sin2 * sin2;
    float p2 = s2 * sin2;

    float Rp = Rs * (p1 - p2) / (p1 + p2);

    return clamp(0.5 * (Rs + Rp), 0.0, 1.0);
}

float metal_fresnel_lambda(float cosI, float lambda) {

    float mu_a = metal_mu_lambda(lambda);
    float k_a  = kappa_lambda(lambda, mu_a);

    return fresnelExact(cosI, mu_a, k_a);
}

vec3 metal_fresnel(float cosI) {

    return vec3(
        metal_fresnel_lambda(cosI, 610.0),
        metal_fresnel_lambda(cosI, 550.0),
        metal_fresnel_lambda(cosI, 460.0)
    );
}

float transmission(float pathLength, vec3 spectralMask) {

    vec3 tint = clamp(tintParams.rgb, 0.0, 1.0);
    float strength = max(tintParams.a, 0.0);

    float maskSum = max(
        dot(spectralMask, vec3(1.0)),
        0.00001
    );

    float absorptionFactor =
        1.0 - dot(tint, spectralMask) / maskSum;

    float absorption = strength * absorptionFactor;

    return exp(-absorption * pow(pathLength / (1.3 * b), t_power));
}

float transmission(float pathLength, float absorption) {
    return exp(-absorption * pow(pathLength / (1.3 * b), t_power));
}

vec2 fresnelAmplitude(float mu_i, float mu_j, float cosI, float cosJ) {
    float rs = (mu_i * cosI - mu_j * cosJ) / (mu_i * cosI + mu_j * cosJ);
    float rp = (mu_j * cosI - mu_i * cosJ) / (mu_j * cosI + mu_i * cosJ);

    return vec2(rs, rp);
}

float thinFilmReflectance(float cosI, float lambda, float filmMu, float substrateMu, float thicknessNm) {
    const float mu0 = 1.0;
    const float FOUR_PI = 12.56637061436;

    float cos0 = clamp(cosI, 0.001, 1.0);
    float sinSquared = 1.0 - cos0 * cos0;

    float cos1 = sqrt(max(1.0 - sinSquared / (filmMu * filmMu), 0.0));
    float cos2 = sqrt(max(1.0 - sinSquared / (substrateMu * substrateMu), 0.0));

    vec2 r01 = fresnelAmplitude(mu0, filmMu, cos0, cos1);
    vec2 r12 = fresnelAmplitude(filmMu, substrateMu, cos1, cos2);

    float phase = FOUR_PI * filmMu * thicknessNm * cos1 / lambda;

    vec2 product = r01 * r12;
    vec2 interference = 2.0 * product * cos(phase);

    vec2 numerator = r01 * r01 + r12 * r12 + interference;
    vec2 denominator = vec2(1.0) + product * product + interference;

    vec2 R = clamp(numerator / max(denominator, vec2(0.00000001)), 0.0, 1.0);

    return 0.5 * (R.x + R.y);
}

struct ThinFilmOptics {
    vec2 numeratorBase;
    vec2 denominatorBase;
    vec2 interferenceScale;
    float phaseScale;
};

ThinFilmOptics prepareThinFilmOptics(float cosI, float filmMu, float substrateMu, float thicknessNm) {
    const float FOUR_PI = 12.56637061436;

    float cos0 = clamp(cosI, 0.001, 1.0);
    float sinSquared = 1.0 - cos0 * cos0;

    float cos1 = sqrt(max(1.0 - sinSquared / (filmMu * filmMu), 0.0));
    float cos2 = sqrt(max(1.0 - sinSquared / (substrateMu * substrateMu), 0.0));

    vec2 r01 = fresnelAmplitude(1.0, filmMu, cos0, cos1);
    vec2 r12 = fresnelAmplitude(filmMu, substrateMu, cos1, cos2);

    vec2 product = r01 * r12;

    ThinFilmOptics O;

    O.numeratorBase = r01 * r01 + r12 * r12;
    O.denominatorBase = vec2(1.0) + product * product;
    O.interferenceScale = 2.0 * product;
    O.phaseScale = FOUR_PI * filmMu * thicknessNm * cos1;

    return O;
}

float thinFilmReflectance(ThinFilmOptics O, float lambda) {
    float phase = O.phaseScale / lambda;

    vec2 interference = O.interferenceScale * cos(phase);

    vec2 numerator = O.numeratorBase + interference;
    vec2 denominator = O.denominatorBase + interference;

    vec2 R = clamp(numerator / max(denominator, vec2(0.00000001)), 0.0, 1.0);

    return 0.5 * (R.x + R.y);
}
