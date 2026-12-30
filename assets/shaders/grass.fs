// Put after marks.glsl by the program.
#define MAX_POINT_LIGHTS 64

in vec3 fragPosition;
in vec3 fragNormal;
in vec3 fragGround;
in vec2 fragBlade; // Across (-1 to 1) and along (0 at the root, 1 at the tip).
in vec3 fragTone;
flat in int fragKind;
flat in float fragSeed;
flat in vec3 fragMark; // Burnt, red embers, bright lightning.
flat in vec3 fragMagic; // Light of the living ground.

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

out vec4 finalColor;

const int SEED_HEAD = 1;
const int FLOWER = 2;

vec3 toLinear(vec3 color)
{
    return pow(color, vec3(2.2));
}

// Same curve as in lit.fs.
vec3 tonemap(vec3 color)
{
    return clamp((color * (2.51 * color + 0.03)) / (color * (2.43 * color + 0.59) + 0.14), 0.0, 1.0);
}

float visibility()
{
    vec4 lightSpace = lightVP * vec4(fragPosition + vec3(0.0, 0.03, 0.0), 1.0);
    vec3 coords = lightSpace.xyz / lightSpace.w * 0.5 + 0.5;
    if (coords.x <= 0.0 || coords.x >= 1.0 || coords.y <= 0.0 || coords.y >= 1.0 || coords.z >= 1.0) {
        return 1.0;
    }

    vec2 texel = vec2(1.5 / float(shadowMapResolution));
    float lit = 0.0;
    for (int x = -1; x <= 1; x += 2) {
        for (int y = -1; y <= 1; y += 2) {
            lit += coords.z - 0.0012 > texture(shadowMap, coords.xy + texel * vec2(x, y)).r ? 0.0 : 1.0;
        }
    }
    return mix(1.0, lit * 0.25, shadowStrength);
}

void main()
{
    float along = fragBlade.y;
    vec3 albedo = toLinear(fragTone);
    float open = 1.0; // How much light reaches this height between the blades.

    if (fragKind == FLOWER) {
        vec2 p = vec2(fragBlade.x, along * 2.0 - 1.0);
        float radius = length(p);
        float petals = 0.78 + 0.22 * cos(atan(p.y, p.x) * (fragSeed < 0.5 ? 5.0 : 8.0));
        if (radius > petals) {
            discard;
        }
        albedo = radius < 0.3 ? vec3(0.62, 0.33, 0.02) : albedo * (0.65 + 0.35 * radius);
    } else {
        open = mix(0.16, 1.0, smoothstep(0.0, 0.75, along));
        if (fragKind == SEED_HEAD) {
            float ear = smoothstep(0.55, 0.68, along);
            albedo = mix(albedo, vec3(0.36, 0.25, 0.11), ear * 0.85);
            albedo *= 1.0 - 0.45 * ear * step(0.5, fract(along * 34.0 + abs(fragBlade.x) * 0.9));
        } else {
            float vein = 1.0 - smoothstep(0.0, 0.22, abs(fragBlade.x));
            albedo *= 0.94 + 0.16 * vein;
            albedo = mix(albedo, albedo * vec3(1.45, 1.22, 0.85), along * along * 0.7); // Paler, warmer tip.
        }
    }

    albedo = mix(albedo, vec3(0.014, 0.011, 0.009) * (0.6 + 0.8 * fragSeed), min(fragMark.x * 1.15, 1.0));

    vec3 view = viewPos - fragPosition;
    float distanceToEye = length(view);
    view /= max(distanceToEye, 0.0001);

    // Far away, one blade is smaller than a pixel: the light then follows the ground.
    vec3 normal = normalize(mix(normalize(fragNormal), fragGround, mix(0.45, 0.85, smoothstep(3.0, 16.0, distanceToEye))));

    float shadow = visibility();
    float ndl = max(dot(normal, keyDirection) * 0.8 + 0.2, 0.0);

    // Sunlight that goes through the leaf, strongest when looking toward the sun.
    float against = pow(max(dot(-view, normalize(keyDirection + normal * 0.25)), 0.0), 3.0);
    float through = (0.10 + 0.85 * against) * smoothstep(0.1, 0.9, along);
    vec3 leafLight = albedo * vec3(1.2, 1.1, 0.5) * through;

    vec3 halfway = normalize(keyDirection + view);
    float gloss = pow(max(dot(normalize(fragNormal), halfway), 0.0), 22.0) * 0.07 * along
                  * (1.0 - smoothstep(4.0, 14.0, distanceToEye));

    vec3 ambient = mix(groundAmbient, skyAmbient, normal.y * 0.5 + 0.5);

    vec3 local = vec3(0.0);
    for (int i = 0; i < min(pointCount, MAX_POINT_LIGHTS); i++) {
        vec3 toLight = pointPosition[i] - fragPosition;
        float distance = length(toLight);
        float attenuation = clamp(1.0 - distance / pointRadius[i], 0.0, 1.0);
        attenuation *= attenuation;
        local += pointColor[i] * attenuation * max(dot(normal, toLight / max(distance, 0.0001)) * 0.5 + 0.5, 0.0);
    }

    vec3 color = albedo * (keyColor * ndl * shadow * mix(open, 1.0, 0.25) + (ambient + local) * open)
                 + keyColor * shadow * (leafLight + gloss);

    color += MARK_EMBER * fragMark.y * (0.1 + 0.4 * along) + MARK_STORM * fragMark.z * (0.05 + 0.35 * along * along);
    color *= 1.0 - 0.85 * min(fragMagic.b * 0.9 * along, 1.0); // In the sun, the light must hide the green.
    color += fragMagic * (fragKind == FLOWER ? 0.7 : 0.10 + 0.90 * along * along);

    float fog = 1.0 - exp(-pow(distanceToEye * fogDensity, 2.0));
    color = mix(color, fogColor, clamp(fog, 0.0, 1.0));

    color = tonemap(color * 1.1);
    finalColor = vec4(pow(color, vec3(1.0 / 2.2)), 1.0);
}
