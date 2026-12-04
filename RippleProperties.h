#pragma once

struct RippleProperties {
    bool enabled = true;

    float amplitude = 0.47f;
    float amp_w = 3.0f;
    float amp_d = 4.25f;

    float v_wave = 170.0f;
    float rate_exp = 0.7f;

    float c_w = 0.0012f;
    float c_d = 0.0015f;

    float d_w = 0.52739f;
    float d_d = 13.3f;

    uint32_t n_r = 1;
    float c_o = 0.0f;
    float c_f = 0.74f;

    float timeScale = 1.5f;
    float t_m = 0.2f;
    float t_e = 6.0f;

    float onsetRate = 8.0f;
    float chargeRate = 2.0f;
};