struct Function {
    float value;
    vec2 gradient;
};

struct Function3D{
    float value;
    vec3 gradient;
};

struct SurfaceData {
    vec3 position;
    vec3 normal;

    vec2 envUV;
    vec2 envDx;
    vec2 envDy;

    float fieldValue;
    float opacity;
};