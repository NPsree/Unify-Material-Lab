// Element geometry
vec2 panelSize;
float lensScale;

const float qt_Opacity = 1.0;
float edgeBlendWidth;

// Refraction
float mu;
float backgroundGap;
float dispersion;
const float disp_power = 3.0;
int colours;

// Blur
float blurStrength;
float blurPower;
const float blurScale = 1.0;

// Lens profile
float n_x;
float n_y;
float n_z;

float a;
float g;
float b;

// Deformation
const float c = 0.0;
const float t = 0.0;
const float d = -1.0;
const float l = -1.7 * c;
const float f = 1.67;

// Ripples
float amplitude;
float amp_w;
float amp_d;

float v_wave;
float rate_exp;

float c_w;
float c_d;

float d_w;
float d_d;

float n_r;
float c_o;
float c_f;

float onsetRate;
float chargeRate;

#define clockTime frame.time

// Intersection solver
const int maxIterations = 14;
const int solverMode = 0;

// Absorption
vec4 tintParams;
float t_power;

// Ambience
float environmentStrength;
float roughness;

// Metallic optical parameters
float metalMu;
float metalDispersion;
vec3 metalReflectance;

// Disturbance
const float d_f = 0.15;
const float d_o = 0.0;

const float disturbanceFrequency = 5.0;
const float disturbanceTurbulence = 2.5;
const float disturbanceSpeed = 0.15;
const uint disturbanceSeed = 71u;

#define p_r vec2(x_r, y_r)