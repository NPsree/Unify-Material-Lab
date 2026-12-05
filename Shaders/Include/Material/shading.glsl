vec3 shadeMaterial(uint materialID, SurfaceData S) {
    MaterialGPU material = materials[materialID];

    loadSurfaceProperties(material);

    switch (material.info.x) {
        case MATERIAL_GLASS:
            loadGlassProperties(material);
            return shadeGlass(S);

        case MATERIAL_METAL:
            loadMetalProperties(material);
            return shadeMetal(S);

        default:
            return vec3(0.0);
    }
}