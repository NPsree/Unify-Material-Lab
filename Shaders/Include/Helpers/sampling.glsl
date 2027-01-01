#include "../sceneSampling.glsl"
vec2 coverScale() {
    vec2 imageSize = vec2(textureSize(U_CLAMP(source), 0));

    float screenAspect = frame.resolution.x / frame.resolution.y;
    float imageAspect = imageSize.x / imageSize.y;

    return vec2(min(1.0, screenAspect / imageAspect), min(1.0, imageAspect / screenAspect));
}

vec2 coverUV(vec2 uv) {
    return (uv - 0.5) * coverScale() + 0.5;
}

vec4 sampleBackground(vec2 screenUV) {
    vec2 scale = coverScale();
    vec2 dx = vec2(scale.x / frame.resolution.x, 0.0);
    vec2 dy = vec2(0.0, scale.y / frame.resolution.y);
    return textureGrad(U_CLAMP(source), coverUV(screenUV), dx, dy);
}

vec4 p2c(vec2 point) {
    vec2 backgroundUV = sourceRect.xy + (point / panelSize) * sourceRect.zw;

    return sampleBackground(backgroundUV);
}

vec4 p2cBlur(vec2 point, float pathLength) {

    // ========================================================
    // PATH-DEPENDENT BLUR
    // ========================================================

    float referenceLength = 2.0 * b;

    float ratio = max(
        pathLength / max(referenceLength, 0.001),
        0.0
    );

    float sigma = blurStrength * pow(ratio, blurPower);

    // Maximum supported standard deviation: 8 pixels
    sigma = clamp(sigma, 0.0, 8.0);

    if (sigma < 0.01)
        return p2c(point);

    // ========================================================
    // GAUSSIAN KERNEL
    // ========================================================

    // Truncate the Gaussian at 3 standard deviations
    int radius = int(ceil(3.0 * sigma));

    float sigma2 = sigma * sigma;

    vec2 uv = point / panelSize;
    vec2 backgroundUV = sourceRect.xy + uv * sourceRect.zw;

    vec2 texel = sourceRect.zw / panelSize;

    vec4 colour = vec4(0.0);
    float weightSum = 0.0;

    for (int y = -radius; y <= radius; y++) {
        for (int x = -radius; x <= radius; x++) {

            vec2 offset = vec2(float(x), float(y));

            float distance2 = dot(offset, offset);

            // Gaussian weighting
            float weight = exp(
                -distance2 / (2.0 * sigma2)
            );

            vec2 sampleUV = backgroundUV + offset * texel;

            colour += texture(U_CLAMP(source), sampleUV) * weight;

            weightSum += weight;
        }
    }

    return colour / weightSum;
}

vec4 p2cKawase(vec2 point, float blurRadius) {
    vec2 uv = point / panelSize;
    vec2 bgUV = sourceRect.xy + uv * sourceRect.zw;
    vec2 texel = sourceRect.zw / panelSize;

    vec2 o = texel * blurRadius;

    vec4 sum = vec4(0.0);

    sum += texture(U_CLAMP(source), bgUV + vec2(-o.x, -o.y));
    sum += texture(U_CLAMP(source), bgUV + vec2( o.x, -o.y));
    sum += texture(U_CLAMP(source), bgUV + vec2(-o.x,  o.y));
    sum += texture(U_CLAMP(source), bgUV + vec2( o.x,  o.y));

    sum += texture(U_CLAMP(source), bgUV + vec2(-2.0 * o.x, 0.0));
    sum += texture(U_CLAMP(source), bgUV + vec2( 2.0 * o.x, 0.0));
    sum += texture(U_CLAMP(source), bgUV + vec2(0.0, -2.0 * o.y));
    sum += texture(U_CLAMP(source), bgUV + vec2(0.0,  2.0 * o.y));

    return sum / 8.0;
}

vec4 sampleTex(U_IMAGE tex, vec2 point) {
    vec2 uv = point / panelSize;
    vec2 backgroundUV = sourceRect.xy + uv * sourceRect.zw;

    return texture(U_CLAMP(tex), backgroundUV);
}

vec4 sampleBlurLevel(int level, vec2 uv) {
#ifdef UNIFY_SHADER_PROFILE
    if (testEnabled(0x10000000u)) {
        replayLookup(level, uv);
    }
    else if (testEnabled(0x40000000u)) {
        if (any(isnan(uv)) || any(isinf(uv))) {
            visLo = uvec2(0u);
            visHi = uvec2(frame.resolution) - 1u;
        }
        else {
            uvec2 p = uvec2(clamp(uv * frame.resolution, vec2(0.0), frame.resolution - 1.0));

            visLo = min(visLo, p);
            visHi = max(visHi, p);
        }

        visReads++;
        visLevel = max(visLevel, uint(clamp(level, 0, 4)));
    }
#endif
    switch (level) {
        case  0: return textureLod(U_CLAMP(backdrop), uv, 0.0);
        case  1: return textureLod(U_CLAMP(blur1),    uv, 0.0);
        case  2: return textureLod(U_CLAMP(blur2),    uv, 0.0);
        case  3: return textureLod(U_CLAMP(blur3),    uv, 0.0);
        default: return textureLod(U_CLAMP(blur4),    uv, 0.0);
    }
}

vec4 sampleBackdrop(vec2 point) {
    vec2 backgroundUV = sourceRect.xy + (point / panelSize) * sourceRect.zw;
    return textureLod(U_CLAMP(backdrop), backgroundUV, 0.0);
}

vec4 sampleBlurred(vec2 point, int lower, float fraction) {
    vec2 backgroundUV = sourceRect.xy + (point / panelSize) * sourceRect.zw;

    vec4 c1 = sampleBlurLevel(lower, backgroundUV);

    if (fraction == 0.0) return c1;

    vec4 c2 = sampleBlurLevel(lower + 1, backgroundUV);

    return mix(c1, c2, fraction);
}

vec4 sampleBlurred(vec2 point, float blurLevel) {
    float level = clamp(blurLevel, 0.0, 4.0);
    int lower = int(floor(level));
    float fraction = level - float(lower);

    return sampleBlurred(point, lower, fraction);
}

float blurFromPath(float pathLength, float invReferenceLength) {
    if (blurStrength == 0.0) return 0.0;
    if (blurPower == 0.0) return clamp(blurStrength, 0.0, 4.0);
    float ratio = max(pathLength * invReferenceLength, 0.0);
    float level = blurStrength * pow(ratio, blurPower);
    return clamp(level, 0.0, 4.0);
}

vec2 environmentUVUnit(vec3 direction) {
    return vec2(0.5 + atan(direction.x, direction.z) * 0.15915494309, 0.5 + asin(clamp(direction.y, -1.0, 1.0)) * 0.31830988618);
}

vec2 environmentUV(vec3 direction) {
    return environmentUVUnit(normalize(direction));
}

vec3 sampleEnvironment(vec2 uv, vec2 dx, vec2 dy) {
    return textureGrad(U_ENV(environmentMap), uv, dx * environmentSpread, dy * environmentSpread).rgb;
}

