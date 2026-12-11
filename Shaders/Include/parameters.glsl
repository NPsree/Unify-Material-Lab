// Element geometry
vec2 panelSize;
float invPanelLength;
float invBlurLength;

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
uvec2 shapeExponent;
vec2 shapeGradientScale;

float b;
vec4 geometryInverse;

// Deformation
const float c = 0.0;
const float t = 0.0;
const float d = -1.0;
const float l = -1.7 * c;
const float f = 1.67;

// Ripples
float c_w;
float c_d;

float c_wGradient;
float c_dGradient;

float n_r;
uint rippleExponent;

float c_o; // Scaled constant for Offset function
float c_f; // Scaled constant for Field function

#define clockTime frame.time

// Intersection solver
const int maxIterations = 14;
const int solverMode = 0;

// Absorption
vec4 tintParams;
float t_power;

// Ambience
float environmentStrength;
float environmentSpread;

#define p_r vec2(x_r, y_r)