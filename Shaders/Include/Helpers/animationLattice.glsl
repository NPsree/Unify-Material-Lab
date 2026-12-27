layout(std430, set = 0, binding = 38) readonly buffer AnimationLattice {
    vec4 cells[];
} animationLattice;

const int ANIMATION_LATTICE_SIZE = 32;
const int ANIMATION_PRIMARY_PLANES = 8;
const int ANIMATION_DETAIL_PLANES = 7;

bool loadCachedCorners(ivec3 cell, uint seed, int slot, out vec4 lower, out vec4 upper) {
    if (slot < 0 || slot > 1) return false;
    if (fieldParams.pattern.w == 0.0) return false;

    bool detail = slot == 1;
    bool marble = fieldParams.info.x == MATMAP_MARBLE;

    int origin = detail && marble ? 13 : 0;
    int planes = detail ? ANIMATION_DETAIL_PLANES : ANIMATION_PRIMARY_PLANES;

    uint offset = detail ? fieldParams.info.z : fieldParams.info.y;

    int z = cell.z - origin;
    int current = ((z % planes) + planes) % planes;
    int nextPlane = (current + 1) % planes;

    ivec2 p = cell.xy - ivec2(origin) + ivec2(ANIMATION_LATTICE_SIZE / 2);

    bool inside = all(greaterThanEqual(p, ivec2(0))) &&
                  all(lessThan(p, ivec2(ANIMATION_LATTICE_SIZE)));

    if (offset != 0u && inside) {
        uint stride = uint(ANIMATION_LATTICE_SIZE * ANIMATION_LATTICE_SIZE);
        uint index = offset - 1u + uint(p.y * ANIMATION_LATTICE_SIZE + p.x);

        lower = animationLattice.cells[index + uint(current) * stride];
        upper = animationLattice.cells[index + uint(nextPlane) * stride];

        return true;
    }

    // Analytical reference and out-of-bounds fallback.
    ivec3 a = ivec3(cell.xy, current + origin);
    ivec3 b1 = ivec3(cell.xy, nextPlane + origin);

    lower = vec4(
        hash3D(a, seed),
        hash3D(a + ivec3(1, 0, 0), seed),
        hash3D(a + ivec3(0, 1, 0), seed),
        hash3D(a + ivec3(1, 1, 0), seed)
    );

    upper = vec4(
        hash3D(b1, seed),
        hash3D(b1 + ivec3(1, 0, 0), seed),
        hash3D(b1 + ivec3(0, 1, 0), seed),
        hash3D(b1 + ivec3(1, 1, 0), seed)
    );

    return true;
}