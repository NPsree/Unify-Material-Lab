float hash3D(ivec3 cell, uint seed) {
    uvec3 p = uvec3(cell);

    uint h = (p.x * 0x8da6b343u) ^ (p.y * 0xd8163841u) ^ (p.z * 0xcb1ab31fu) ^ seed;

    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    h ^= h >> 16;

    return float(h >> 8) * (1.0 / 16777216.0);
}
