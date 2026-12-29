// water_waves.glsl is placed above this text when the shader is loaded, see water.cpp.

#define MAX_POINT_LIGHTS 64

in vec3 fragPosition;
in vec3 fragLocal;
in vec3 fragNormal;
flat in int fragStream;

uniform sampler2D texture0; // Pebbles of the bottom, seen from above.
uniform vec4 colDiffuse;
uniform mat4 matModel;
uniform float emissive;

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

const float WATER_INDEX = 1.33;
const vec3 ABSORPTION = vec3(2.6, 0.55, 0.35); // Water swallows red first, that is why it looks blue.
const vec3 WATER_COLOR = vec3(0.010, 0.120, 0.165);
const vec3 GLOW_COLOR = vec3(0.05, 0.42, 0.60);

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
    t = t * t * (3.0 - 2.0 * t);
    return mix(mix(hash(cell), hash(cell + vec2(1.0, 0.0)), t.x),
               mix(hash(cell + vec2(0.0, 1.0)), hash(cell + vec2(1.0, 1.0)), t.x), t.y);
}

// Same curve as in lit.fs.
vec3 tonemap(vec3 color)
{
    return clamp((color * (2.51 * color + 0.03)) / (color * (2.43 * color + 0.59) + 0.14), 0.0, 1.0);
}

float visibility()
{
    vec4 lightSpace = lightVP * vec4(fragPosition + vec3(0.0, 0.012, 0.0), 1.0);
    vec3 coords = lightSpace.xyz / lightSpace.w * 0.5 + 0.5;
    if (coords.x <= 0.0 || coords.x >= 1.0 || coords.y <= 0.0 || coords.y >= 1.0 || coords.z >= 1.0) {
        return 1.0;
    }
    vec2 texel = vec2(1.0 / float(shadowMapResolution));
    float lit = 0.0;
    for (int x = -1; x <= 1; x++) {
        for (int y = -1; y <= 1; y++) {
            lit += coords.z - 0.0010 > texture(shadowMap, coords.xy + texel * vec2(x, y)).r ? 0.0 : 1.0;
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
        light += pointColor[i] * attenuation * attenuation
               * max(dot(normal, toLight / max(distance, 0.0001)) * 0.7 + 0.3, 0.0);
    }
    return light;
}

float depthAt(vec2 point)
{
    float r = min(length(point) / RADIUS, 1.0);
    return DEPTH * (1.0 - r * r * r * r) + 0.02;
}

// Foam pushed outward from the place where a stream hits the water.
float foamAt(vec2 point)
{
    float foam = 0.0;
    for (int i = 0; i < 3; i++) {
        vec2 away = point - STREAMS[i].xy;
        float r = length(away);
        float reach = 0.10 + 1.15 * STREAMS[i].z;
        // Two layers that take turns, so that the pattern never stretches.
        float turn = fract(time * 0.7);
        float other = fract(turn + 0.5);
        vec2 push = away / max(r, 0.001) * 0.45;
        float a = noise((point - push * turn) * 26.0) * 0.65 + noise((point - push * turn) * 61.0) * 0.35;
        float b = noise((point - push * other) * 26.0 + 17.0) * 0.65 + noise((point - push * other) * 61.0 + 17.0) * 0.35;
        float bubbles = mix(b, a, 1.0 - abs(2.0 * turn - 1.0));
        float cover = 1.0 - smoothstep(0.25 * reach, reach, r);
        foam = max(foam, smoothstep(0.0, 0.22, bubbles - 1.0 + cover * 0.95));
    }
    return foam;
}

vec3 basin(vec3 view, float shadow, mat3 toWorld)
{
    vec2 point = fragLocal.xz;
    Surface surface = surfaceAt(point);
    vec3 localNormal = normalize(vec3(-surface.slope.x, 1.0, -surface.slope.y));
    vec3 normal = toWorld * localNormal;
    vec3 localView = view * toWorld; // Multiplying on this side goes back to model space.
    vec3 localSun = keyDirection * toWorld;

    // The eye does not see the bottom where it is: the ray bends when it enters the water.
    float depth = depthAt(point);
    vec3 ray = refract(-localView, localNormal, 1.0 / WATER_INDEX);
    float path = depth / max(-ray.y, 0.25);
    vec2 bottom = point + ray.xz * path;
    bottom *= min(1.0, RADIUS * 0.985 / max(length(bottom), 0.001));
    const float TEXTURE_SCALE = 0.2941;
    vec3 pebbles = textureGrad(texture0, vec2(0.4, 0.6) + bottom * TEXTURE_SCALE,
                               dFdx(point) * TEXTURE_SCALE, dFdy(point) * TEXTURE_SCALE).rgb;
    pebbles = pow(pebbles * colDiffuse.rgb, vec3(2.2)) * 0.75;

    // Caustics: the crests gather the sunlight on the bottom, the troughs spread it.
    vec3 sunRay = refract(-localSun, vec3(0.0, 1.0, 0.0), 1.0 / WATER_INDEX);
    Surface above = surfaceAt(bottom - sunRay.xz * depth / max(-sunRay.y, 0.25));
    float caustics = clamp(1.0 / max(1.0 + above.curvature * depth * 0.60, 0.20), 0.40, 4.0);

    vec3 ambient = mix(groundAmbient, skyAmbient, 0.9);
    vec3 local = lamps(normal);
    float sunHeight = max(keyDirection.y, 0.0);
    vec3 through = exp(-ABSORPTION * path * 2.6);
    vec3 color = pebbles * (keyColor * sunHeight * shadow * caustics + ambient + local) * through
               + WATER_COLOR * (keyColor * sunHeight * shadow + ambient + local) * (1.0 - through);
    color += GLOW_COLOR * emissive * (0.12 + 0.42 * caustics);

    // The more the eye skims the surface, the more it reflects the sky. The rocks behind hide a part of it.
    float facing = max(dot(normal, view), 0.0);
    float mirror = 0.03 + 0.97 * pow(1.0 - facing, 4.0);
    vec3 bounce = reflect(-localView, localNormal);
    vec3 sky = mix(fogColor, skyAmbient * 1.5, smoothstep(0.0, 0.7, bounce.y));
    float rocks = smoothstep(0.15, 0.55, -bounce.z) * (1.0 - smoothstep(0.55, 0.85, bounce.y));
    color = mix(color, mix(sky, ambient * 0.16, rocks), mirror);

    float foam = foamAt(point);
    color = mix(color, vec3(0.80, 0.88, 0.90) * (keyColor * sunHeight * shadow + ambient + local), foam * 0.85);

    vec3 halfway = normalize(keyDirection + view);
    float glint = pow(max(dot(normal, halfway), 0.0), 260.0) * (1.0 - foam);
    return color + keyColor * shadow * glint * 5.0;
}

vec4 stream(vec3 view, float shadow, mat3 toWorld)
{
    float fall = fallTime(fragLocal.y);
    float progress = clamp(fall / fallTime(0.25), 0.0, 1.0);

    // The pattern follows the time of the fall, not the height: it speeds up and stretches like real falling water.
    float across = fragLocal.x * 34.0 + fragNormal.x * 1.6 + seed;
    float moving = fall - time;
    float streaks = noise(vec2(across, moving * 9.0)) * 0.6 + noise(vec2(across * 2.7, moving * 21.0)) * 0.4;
    float white = smoothstep(0.62 - 0.22 * progress, 0.86 - 0.16 * progress, streaks);

    vec3 localNormal = normalize(fragNormal + vec3((streaks - 0.5) * 1.6, 0.0, 0.0));
    vec3 normal = toWorld * localNormal;
    vec3 ambient = mix(groundAmbient, skyAmbient, 0.75);
    vec3 light = keyColor * shadow * (0.35 + 0.65 * max(dot(normal, keyDirection), 0.0)) + ambient + lamps(normal);

    vec3 color = mix(vec3(0.10, 0.36, 0.42), vec3(0.82, 0.92, 0.95), white) * light;
    float mirror = 0.04 + 0.96 * pow(1.0 - abs(dot(normal, view)), 5.0);
    color = mix(color, mix(fogColor, skyAmbient * 1.5, 0.5), mirror * 0.5);
    color += GLOW_COLOR * emissive * (0.6 + 0.8 * white);
    vec3 halfway = normalize(keyDirection + view);
    color += keyColor * shadow * pow(max(dot(normal, halfway), 0.0), 120.0) * 1.6;

    // Close to the basin, air gets in and the stream tears.
    float torn = smoothstep(0.30, 0.42, streaks + 0.42 * (1.0 - progress));
    return vec4(color, mix(0.62, 0.96, white) * torn);
}

void main()
{
    vec3 view = viewPos - fragPosition;
    float distanceToEye = length(view);
    view /= max(distanceToEye, 0.0001);
    mat3 toWorld = mat3(normalize(matModel[0].xyz), normalize(matModel[1].xyz), normalize(matModel[2].xyz));
    float shadow = visibility();

    vec4 color = fragStream == 1 ? stream(view, shadow, toWorld) : vec4(basin(view, shadow, toWorld), 1.0);
    if (color.a < 0.05) {
        discard;
    }

    float fog = 1.0 - exp(-pow(distanceToEye * fogDensity, 2.0));
    color.rgb = mix(color.rgb, fogColor, clamp(fog, 0.0, 1.0));
    finalColor = vec4(pow(tonemap(color.rgb * 1.1), vec3(1.0 / 2.2)), color.a);
}
