#version 330
// The end of the loading screen: a hole with a bright, ragged edge opens in the picture.
// The colors are already multiplied by their opacity (BLEND_ALPHA_PREMULTIPLY).

in vec2 fragTexCoord;

uniform sampler2D texture0;
uniform float open; // From 0 to 1.

out vec4 finalColor;

float hash(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float noise(vec2 p)
{
    vec2 cell = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(cell), hash(cell + vec2(1.0, 0.0)), f.x),
               mix(hash(cell + vec2(0.0, 1.0)), hash(cell + vec2(1.0, 1.0)), f.x), f.y);
}

void main()
{
    vec2 point = (fragTexCoord - 0.5) * vec2(16.0 / 9.0, 1.0);
    float ragged = noise(point * 6.0) * 0.55 + noise(point * 14.0) * 0.28 + noise(point * 37.0) * 0.17;
    float inside = open * 1.45 - length(point) - (ragged - 0.5) * 0.5; // Below 0, still the picture.
    if (inside < 0.0) {
        finalColor = vec4(texture(texture0, fragTexCoord).rgb, 1.0);
        return;
    }

    float last = 1.0 - smoothstep(0.85, 1.0, open);
    float white = exp(-inside * 15.0) * last;
    float orange = exp(-inside * 60.0) * last;
    finalColor = vec4(vec3(1.0, 0.97, 0.88) * white + vec3(1.0, 0.72, 0.25) * orange, white);
}
