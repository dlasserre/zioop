// Shared by the pond and the waterfall. The version line is added by the program.
#define MAX_POINT_LIGHTS 64

in vec3 fragPosition;
in vec2 fragTexCoord;
in vec3 fragNormal;
in vec4 fragColor;

uniform vec3 viewPos;
uniform vec3 keyDirection;
uniform vec3 keyColor;
uniform vec3 skyAmbient;
uniform vec3 groundAmbient;
uniform vec3 fogColor;
uniform float fogDensity;
uniform mat4 lightVP;
uniform sampler2D shadowMap;
uniform int shadowMapResolution;
uniform float shadowStrength;
uniform int pointCount;
uniform vec3 pointPosition[MAX_POINT_LIGHTS];
uniform vec3 pointColor[MAX_POINT_LIGHTS];
uniform float pointRadius[MAX_POINT_LIGHTS];
uniform float time;

out vec4 finalColor;

float hash(vec2 p)
{
    p = fract(p * vec2(0.1031, 0.1030));
    p += dot(p, p.yx + 33.33);
    return fract((p.x + p.y) * p.x);
}

float noise(vec2 p)
{
    vec2 cell = floor(p);
    vec2 t = fract(p);
    t = t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
    return mix(mix(hash(cell), hash(cell + vec2(1.0, 0.0)), t.x),
               mix(hash(cell + vec2(0.0, 1.0)), hash(cell + vec2(1.0, 1.0)), t.x), t.y);
}

float cloud(vec2 p)
{
    return noise(p) * 0.55 + noise(p * 2.13 + 7.7) * 0.29 + noise(p * 4.41 + 3.1) * 0.16;
}

vec3 toLinear(vec3 color)
{
    return pow(color, vec3(2.2));
}

vec3 tonemap(vec3 color)
{
    return clamp((color * (2.51 * color + 0.03)) / (color * (2.43 * color + 0.59) + 0.14), 0.0, 1.0);
}

// The tone curve backwards: gives back the light of a pixel that is already on screen.
vec3 untone(vec3 color)
{
    vec3 y = min(toLinear(color), vec3(0.985));
    vec3 a = 2.51 - 2.43 * y;
    vec3 b = 0.03 - 0.59 * y;
    return (-b + sqrt(max(b * b + 0.56 * a * y, 0.0))) / (2.0 * a) / 1.1;
}

float visibility()
{
    vec4 lightSpace = lightVP * vec4(fragPosition, 1.0);
    vec3 coords = lightSpace.xyz / lightSpace.w * 0.5 + 0.5;
    if (any(lessThanEqual(coords, vec3(0.0))) || any(greaterThanEqual(coords, vec3(1.0)))) {
        return 1.0;
    }
    vec2 texel = vec2(1.0 / float(shadowMapResolution));
    float lit = 0.0;
    for (int x = -1; x <= 1; x++) {
        for (int y = -1; y <= 1; y++) {
            lit += coords.z - 0.0010 > texture(shadowMap, coords.xy + texel * 1.5 * vec2(x, y)).r ? 0.0 : 1.0;
        }
    }
    return mix(1.0, lit / 9.0, shadowStrength);
}

vec3 lamps(vec3 normal)
{
    vec3 light = vec3(0.0);
    for (int i = 0; i < min(pointCount, MAX_POINT_LIGHTS); i++) {
        vec3 toLight = pointPosition[i] - fragPosition;
        float distance = length(toLight);
        float attenuation = clamp(1.0 - distance / pointRadius[i], 0.0, 1.0);
        light += pointColor[i] * attenuation * attenuation * max(dot(normal, toLight / max(distance, 0.0001)) * 0.6 + 0.4, 0.0);
    }
    return light;
}

vec4 finish(vec3 color, float alpha)
{
    float fog = 1.0 - exp(-pow(length(viewPos - fragPosition) * fogDensity, 2.0));
    color = mix(color, fogColor, clamp(fog, 0.0, 1.0));
    return vec4(pow(tonemap(color * 1.1), vec3(1.0 / 2.2)), alpha);
}
