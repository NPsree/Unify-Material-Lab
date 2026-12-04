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
const float amplitude = 0.47;
const float amp_w = 3.0;
const float amp_d = 4.25;

float v_wave;
const float rate_exp = 0.7;

float c_w;
float c_d;

const float d_w = 0.52739;
const float d_d = 13.3;
const float n_r = 1.0;
const float c_o = 0.0;
const float c_f = 0.74;

const float x_r = 250.64;
const float y_r = -290.0;

const float t_d = 0.0;
const float t_w = 0.0;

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

#define p_r vec2(x_r, y_r)