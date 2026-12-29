#version 330
in vec2 uv;
uniform sampler2D texture0;
out vec4 finalColor;
void main() {
    if (texture(texture0, uv).a < 0.35) discard;
    finalColor = vec4(1.0, 0.80, 0.32, 1.0);
}
