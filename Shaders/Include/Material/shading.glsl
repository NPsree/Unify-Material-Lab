layout(constant_id = 21) const uint PIPELINE_KEY = 0xffffffffu;

const uint MATERIAL_MASK = PIPELINE_KEY & 31u;
const uint COATING_MASK = (PIPELINE_KEY >> 5u) & 3u;

vec3 applyCoating(vec3 baseColour, SurfaceData S, MaterialGPU material, uint materialSlot) {
    if (material.info.x == MATERIAL_IRIDESCENT) return baseColour;
    vec4 coat = material.coatingOptics;
    if (coat.x <= 0.0) return baseColour;
    float cosI = clamp(S.normal.z, 0.0, 1.0);
    uint profileID = uint(material.iridescentFilm.x);
    vec3 F;
    bool thinFilm = (COATING_MASK & 2u) != 0u && profileID != 0u;
    if (thinFilm) {
        MaterialGPU profile = loadMaterial(profileID);
        float thicknessNm = filmThickness(S.position.xy, profile, materialSlot);
        F = resolveThinFilmFresnel(cosI, thicknessNm, profile);
        F = clamp(F, vec3(0.0), vec3(1.0));
    }
    else {
        if ((COATING_MASK & 1u) == 0u || coat.y <= 0.0) return baseColour;
        F = vec3(dielectricFresnel(cosI, coat.y));
    }
    vec3 reflection = textureGrad(environmentMap, S.envUV, S.envDx * coat.z, S.envDy * coat.z).rgb;

    if (material.info.x == MATERIAL_METAL && thinFilm) {
        const vec3 luminance = vec3(0.2126, 0.7152, 0.0722);
        float intensity = dot(F, luminance);
        vec3 interference = F / max(intensity, 0.0001);
        vec3 coated = baseColour * interference;
        float originalLuminance = dot(baseColour, luminance);
        float coatedLuminance = dot(coated, luminance);
        coated *= originalLuminance / max(coatedLuminance, 0.0001);
        float strength = clamp(coat.x * coat.w * 0.25, 0.0, 1.0);
        return mix(baseColour, coated, strength);
    }

    return mix(baseColour, reflection * coat.w, F * coat.x);
}

vec3 shadeBaseMaterial(MaterialGPU material, SurfaceData S, uint materialSlot) {
    loadSurfaceProperties(material);

    uint type = material.info.x;

    if ((MATERIAL_MASK & 1u) != 0u) {
        if (MATERIAL_MASK == 1u || type == MATERIAL_GLASS) {
            loadGlassProperties(material);
            return shadeGlass(S, material);
        }
    }

    if ((MATERIAL_MASK & 2u) != 0u) {
        if (MATERIAL_MASK == 2u || type == MATERIAL_METAL) {
            return shadeMetal(S, material);
        }
    }

    if ((MATERIAL_MASK & 4u) != 0u) {
        if (MATERIAL_MASK == 4u || type == MATERIAL_IRIDESCENT) {
            return shadeIridescent(S, material, materialSlot);
        }
    }

    if ((MATERIAL_MASK & 8u) != 0u) {
        if (MATERIAL_MASK == 8u || type == MATERIAL_PAPER) {
            return shadePaper(S, material);
        }
    }

    if ((MATERIAL_MASK & 16u) != 0u) {
        if (MATERIAL_MASK == 16u || type == MATERIAL_PLASTIC) {
            return shadePlastic(S, material);
        }
    }

    return vec3(0.0);
}

vec3 shadeMaterial(uint materialID, SurfaceData S, uint materialSlot) {
    MaterialGPU material = loadMaterial(materialID);
    vec3 baseColour = shadeBaseMaterial(material, S, materialSlot);
    if (COATING_MASK == 0u) return baseColour;
    return applyCoating(baseColour, S, material, materialSlot);
}

vec3 shadeSurface(MatMapSample M, SurfaceData S, float coverage) {
    if (M.baseMaterial == M.patchMaterial) return shadeMaterial(M.baseMaterial, S, 0u);

    if (coverage <= 0.0) return shadeMaterial(M.baseMaterial, S, 0u);

    if (coverage >= 1.0) return shadeMaterial(M.patchMaterial, S, 1u);

    vec3 baseColour = shadeMaterial(M.baseMaterial, S, 0u);
    vec3 patchColour = shadeMaterial(M.patchMaterial, S, 1u);

    return mix(baseColour, patchColour, coverage);
}