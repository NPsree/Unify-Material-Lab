vec2 coverScale() {
    vec2 imageSize = vec2(textureSize(source, 0));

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
    return textureGrad(source, coverUV(screenUV), dx, dy);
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

            colour += texture(source, sampleUV) * weight;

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

    sum += texture(source, bgUV + vec2(-o.x, -o.y));
    sum += texture(source, bgUV + vec2( o.x, -o.y));
    sum += texture(source, bgUV + vec2(-o.x,  o.y));
    sum += texture(source, bgUV + vec2( o.x,  o.y));

    sum += texture(source, bgUV + vec2(-2.0 * o.x, 0.0));
    sum += texture(source, bgUV + vec2( 2.0 * o.x, 0.0));
    sum += texture(source, bgUV + vec2(0.0, -2.0 * o.y));
    sum += texture(source, bgUV + vec2(0.0,  2.0 * o.y));

    return sum / 8.0;
}

vec4 sampleTex(sampler2D tex, vec2 point) {
    vec2 uv = point / panelSize;
    vec2 backgroundUV = sourceRect.xy + uv * sourceRect.zw;

    return texture(tex, backgroundUV);
}

vec4 sampleBlurLevel(int level, vec2 texUV, vec2 dx, vec2 dy) {
    switch (level) {
        case 0: return textureGrad(source, texUV, dx, dy);
        case 1: return textureLod(blur1, texUV, 0.0);
        case 2: return textureLod(blur2, texUV, 0.0);
        case 3: return textureLod(blur3, texUV, 0.0);
        default: return textureLod(blur4, texUV, 0.0);
    }
}

vec4 sampleBlurred(vec2 point, float blurLevel) {
    vec2 backgroundUV = sourceRect.xy + (point / panelSize) * sourceRect.zw;
    vec2 texUV = coverUV(backgroundUV);

    vec2 dx = dFdx(texUV);
    vec2 dy = dFdy(texUV);

    float level = clamp(blurLevel, 0.0, 4.0);

    int lower = int(floor(level));
    int upper = min(lower + 1, 4);

    vec4 c1 = sampleBlurLevel(lower, texUV, dx, dy);
    vec4 c2 = sampleBlurLevel(upper, texUV, dx, dy);

    return mix(c1, c2, fract(level));
}

float blurFromPath(float pathLength) {
    float referenceLength = max(2.0 * b, 0.001);

    float ratio = max(pathLength / referenceLength, 0.0);

    float level = blurStrength * pow(ratio, blurPower);

    return clamp(level, 0.0, 4.0);
}

vec3 sampleEnvironment(vec3 direction) {

    direction = normalize(direction);

    vec2 uv = vec2(
        0.5 + atan(direction.x, direction.z)
              * 0.15915494309,

        0.5 + asin(clamp(direction.y, -1.0, 1.0))
              * 0.31830988618
    );

    vec2 dx = dFdx(uv);
    vec2 dy = dFdy(uv);

    dx.x -= round(dx.x);
    dy.x -= round(dy.x);

    float spread = exp2(roughness * 6.0);
    return textureGrad(environmentMap, uv, dx * spread, dy * spread).rgb;
    // return textureGrad(environmentMap, uv, dx, dy).rgb;
    // return textureLod(environmentMap, uv, 3.0).rgb;
}
