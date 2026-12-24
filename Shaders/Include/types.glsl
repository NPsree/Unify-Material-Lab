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
    vec3 positionDx;
    vec3 positionDy;

    vec3 normalDx;
    vec3 normalDy;

    vec2 envUV;
    vec2 envDx;
    vec2 envDy;

    float fieldValue;
    float opacity;
    float edgeDistance;

    vec4 fringeSample;
};