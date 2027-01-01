#include "../sceneSampling.glsl"
layout(set = 0, binding = 35) uniform U_IMAGE irradianceMap;
layout(set = 0, binding = 36) uniform U_IMAGE fibreMap;

float napNoise(vec2 p) {
    vec2 cell = floor(p);
    vec2 fraction = fract(p);
    fraction = fraction * fraction * (3.0 - 2.0 * fraction);
    vec2 uv = (cell + fraction + 0.5) / vec2(textureSize(U_TILE(fibreMap), 0));
    return textureLod(U_TILE(fibreMap), uv, 0.0).w;
}

const float fuzzLength = 50.0;

float velvetRootWidth() {
    return max(edgeBlendWidth, 0.85 * fuzzLength);
}

vec2 fibrePosition(vec2 p, vec2 fieldUV) {
    // Specialised dynamic coordinates
    if (SURFACE_COORDINATE_MODE == 6u) {
        float layer = playback.coordinateSampling.w;
        vec2 displacement = textureLod(U_CACHE(rippleTexture), vec3(fieldUV, layer), 0.0).rg;
        return p + displacement + 0.5 * panelSize;
    }

    // Specialised static coordinates
    if (SURFACE_COORDINATE_MODE == 5u) {
        vec2 extent = playback.fieldExtent.zw;
        p = clamp(p, -extent, extent);
        vec2 uv = abs(p) * playback.coordinateSampling.xy + playback.coordinateSampling.z;
        vec2 displacement = textureLod(U_CACHE(surfaceCoordinateTexture), vec3(uv, playback.coordinateSampling.w), 0.0).rg;
        return p + sign(p) * displacement + 0.5 * panelSize;
    }

    if (SURFACE_COORDINATE_MODE == 0u || SURFACE_COORDINATE_MODE == 2u) {
        return p + 0.5 * panelSize;
    }

    vec2 exponents = shapeExponent + vec2(1.0);
    bool deformed = fragRippleRange.y != 0u && c_f != 0.0 && shapeCurvature > 0.0;

    // Dynamically composed surface coordinates
    if (SURFACE_COORDINATE_MODE == 4u) {
        uint layer = fragElementID + uint(textureSize(U_CACHE(surfaceCoordinateTexture), 0).z) / 2u;

        if (deformed) {
            vec2 displacement = textureLod(U_CACHE(rippleTexture), vec3(fieldUV, float(layer)), 0.0).rg;

            return p + displacement + 0.5 * panelSize;
        }

        vec2 halfExtent = pow(vec2(f), vec2(1.0) / exponents) / geometryInverse.xy;

        halfExtent = projectedSurfaceExtent(halfExtent);
        p = clamp(p, -halfExtent, halfExtent);

        return cachedSurfacePosition(surfaceCoordinateTexture, p, halfExtent, layer) + 0.5 * panelSize;
    }

    // Original deformation recovery
    if (deformed) {
        Function R;

        if (RIPPLE_CACHE_MODE == 0u) {
            R = ripple(p, fragRippleRange);
        }
        else {
            vec3 cached = textureLod(U_CACHE(rippleTexture), vec3(fieldUV, float(fragElementID)), 0.0).rgb;
            R = Function(cached.x, cached.yz);
        }

        vec2 power = vec2(1.0) / (exponents * shapeCurvature);

        p = materialRestPosition(p, R, power, c_f / f, c_d);
    }

    vec2 halfExtent = pow(vec2(f), vec2(1.0) / exponents) / geometryInverse.xy;

    uint layer = fragElementID;

    if (SURFACE_COORDINATE_MODE == 3u) {
        halfExtent = projectedSurfaceExtent(halfExtent);
        layer += uint(textureSize(U_CACHE(surfaceCoordinateTexture), 0).z) / 2u;

        p = clamp(p, -halfExtent, halfExtent);
    }
    else {
        p = projectRestSurface(p);
    }

    return cachedSurfacePosition(surfaceCoordinateTexture, p, halfExtent, layer) + 0.5 * panelSize;
}

vec3 shadePaper(SurfaceData S, MaterialGPU material) {
    // Pigmentation
    vec2 uv = clamp(qt_TexCoord0, 0.0, 1.0);
    vec3 dye = mix(material.opticalA.rgb, material.opticalB.rgb, dot(uv, vec2(0.4, 0.6)));

    float roughness = clamp(material.surface.x, 0.0, 1.0);
    float fibres = material.surface.z;
    float sheen = VELVET_ENABLED ? material.surface.w : 0.0;
    float grain = material.opticalA.w;

    vec3 N = S.normal;
    float pileLight = 1.0;
    // Microscopic surface
    if (fibres > 0.0 || grain > 0.0) {
        float pile = smoothstep(0.0, 0.85, sheen);
        float fibreScale = mix(1.6, 1.0, pile);
        float fibreRelief = mix(0.55, 0.075, pile);
        float fibrePigment = mix(0.25, 0.015, pile);
        float grainStrength = mix(1.0, 0.35, pile);

        vec4 f = S.fringeSample;

        if (S.edgeDistance >= 0.0) {
            vec2 p = fibrePosition(S.position.xy, fragFieldUV);
            vec2 texSize = vec2(textureSize(U_TILE(fibreMap), 0));
            f = textureLod(U_TILE(fibreMap), p / (texSize * fibreScale), 0.0);

            if (VELVET_ENABLED && pile * fibres > 0.0 && S.edgeDistance < velvetRootWidth()) {
                float blend = smoothstep(0.0, velvetRootWidth(), S.edgeDistance);
                f = mix(S.fringeSample, f, blend);
            }
        }

        // Continuous fibre lighting normals
        if (VELVET_ENABLED && pile * fibres > 0.0 && S.edgeDistance < velvetRootWidth()) {
            float weight = pile * fibres * (1.0 - smoothstep(0.0, velvetRootWidth(), S.edgeDistance));
            float tip = smoothstep(0.0, fuzzLength, -S.edgeDistance);
            float lift = mix(0.24, 0.08, tip) + 0.05 * f.w;
            vec2 outward = N.xy / max(length(N.xy), 1e-5);
            vec3 fuzzNormal = normalize(vec3(outward, lift));
            N = normalize(mix(N, fuzzNormal, weight));
        }

        // Surface relief
        N = normalize(N - vec3(f.xy, 0.0) * (N.z * fibreRelief * roughness * fibres));

        // Pigmentation
        dye *= max(0.0, 1.0 + grainStrength * grain * f.w + fibrePigment * fibres * f.z);

        // Individual tuft illumination
        float grazing = 1.0 - clamp(N.z, 0.0, 1.0);
        float tuft = clamp(0.60 * f.w + 0.40 * f.z, -1.0, 1.0);
        pileLight += pile * fibres * mix(0.18, 0.45, grazing) * tuft;
    }

    // Environmental lighting coordinates
    vec2 lightUV = environmentUVUnit(N);
    float margin = 1.0 / float(textureSize(U_ENV(irradianceMap), 0).y);
    lightUV.y = 0.5 * clamp(lightUV.y, margin, 1.0 - margin);

    // Diffuse lighting
    vec3 diffuse = textureLod(U_ENV(irradianceMap), lightUV, 0.0).rgb;
    vec3 colour = dye * diffuse;

    // Velvet sheen
    if (VELVET_ENABLED && sheen > 0.0) {
        vec2 p = S.position.xy + 0.5 * panelSize;

        // Fibre orientation field
        vec2 bend = sin(mat2(0.011, -0.026, 0.023, 0.009) * p);
        vec2 q = p + 22.0 * bend;
        vec2 u = mat2(0.8, 0.6, -0.6, 0.8) * q;
        vec2 v = mat2(0.94, -0.342, 0.342, 0.94) * q;
        float a = napNoise(u / vec2(105.0, 58.0));
        float b = napNoise(v / vec2(48.0, 82.0) + vec2(137.0, 251.0));
        vec2 nap = vec2(0.42 + 0.30 * (a + b), 0.25 * (a - b));

        // Directional sheen
        vec3 pileNormal = normalize(N + vec3(nap * N.z * N.z, 0.0));
        vec2 sheenUV = environmentUVUnit(pileNormal);
        sheenUV.y = 0.5 + 0.5 * clamp(sheenUV.y, margin, 1.0 - margin);
        vec4 velvet = textureLod(U_ENV(irradianceMap), sheenUV, 0.0);
        vec3 tint = pileLight * sheen * sqrt(clamp(dye, 0.0, 1.0));
        colour *= 1.0 - clamp(tint * velvet.a, 0.0, 1.0);
        colour += tint * velvet.rgb;
    }

    return colour * material.opticalB.w;
}