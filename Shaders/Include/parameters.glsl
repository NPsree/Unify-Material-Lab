// Element geometry
vec2 panelSize;
float lensScale;

const float qt_Opacity = 1.0;
const float edgeBlendWidth = 3.0;

// Refraction
const float mu = 1.5;
const float backgroundGap = 50.0;
const float dispersion = 0.007;
const float disp_power = 3.0;
const int colours = 6;

// Blur
const float blurStrength = 2.0;
const float blurPower = 3.0;
const float blurScale = 1.0;

// Lens profile
float n_x;// = 8.0;
float n_y;// = 4.0;
const float n_z = 2.0;
const int edgeSharpness = 1;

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

// const float timeScale = 1.5;
// const float t_i = 0.0;
// const float t_m = 0.2;
// const float t_e = 6.0;

// Intersection solver
const int maxIterations = 14;
const int solverMode = 0;

// Absorption
vec4 tintParams;
const float t_power = 2.5;

// Ambience
const float environmentStrength = 5.0;
const float roughness = 0.0;

// Metallic optical parameters
const float metalMu = 1.0;
const float metalDispersion = 0.0;
const vec3 metalReflectance = vec3(0.8, 0.1, 0.5);

// Material selection
const int debugMode = 5;

#define p_r vec2(x_r, y_r)