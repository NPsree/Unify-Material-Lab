void loadSurfaceProperties(MaterialGPU material) {
    roughness = material.surface.x;
    environmentStrength = material.surface.y;
}

void loadGlassProperties(MaterialGPU material) {
    mu = material.glassRefraction.x;
    dispersion = material.glassRefraction.y;
    backgroundGap = material.glassRefraction.z;
    t_power = material.glassRefraction.w;

    colours = int(material.info.y);

    tintParams = material.glassTint;
    // tintParams.a /= pow(lensScale, t_power);

    blurStrength = material.surface.z;
    blurPower = material.surface.w;
}

void loadMetalProperties(MaterialGPU material) {
    metalMu = material.metalOptics.x;
    metalDispersion = material.metalOptics.y;
    metalReflectance = material.metalReflectance.rgb;
}