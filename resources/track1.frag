#version 410 core

uniform vec4  uColor;
uniform int   uUsePointColor;
uniform float uLineAlpha;
uniform float TIME_SECONDS;
uniform float uFadeDurationSeconds;

in vec2 gsTexCoord;
in vec3 gsColor;
in float gsTime;

out vec4 fragColor;

void main(void)
{
    float alpha = 0.5;
    if (uLineAlpha > 0.0) {
        alpha = uLineAlpha;
    }
    if (uFadeDurationSeconds > 0.0) {
        float age = TIME_SECONDS - gsTime;
        if (age >= uFadeDurationSeconds) {
            discard;
        }
        float k = clamp(1.0 - age / uFadeDurationSeconds, 0.0, 1.0);
        alpha = min(0.92, alpha * 1.5) * (k * k);
    }
    vec4 baseColor = uColor;
    if (uUsePointColor == 1) {
        baseColor = vec4(gsColor, uColor.a);
    }
    fragColor = baseColor * alpha;
}
