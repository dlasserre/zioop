#version 330

in vec2 fragTexCoord;
in vec4 fragColor;

uniform vec2 resolution;
uniform vec3 cameraForward;
uniform vec3 cameraRight;
uniform vec3 cameraUp;
uniform float tanHalfFov;
uniform vec3 sunDirection;
uniform vec3 sunColor;
uniform vec3 zenithColor;
uniform vec3 horizonColor;
uniform float night;
uniform float time;
uniform vec3 cameraPosition;
uniform vec3 keyDirection;
uniform vec3 keyColor;
uniform vec3 skyAmbient;

out vec4 finalColor;

float hash(vec3 p)
{
    p = fract(p * 0.3183099 + 0.1);
    p *= 17.0;
    return fract(p.x * p.y * p.z * (p.x + p.y + p.z));
}

float hash2(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float noise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash2(i), hash2(i + vec2(1.0, 0.0)), u.x),
               mix(hash2(i + vec2(0.0, 1.0)), hash2(i + vec2(1.0, 1.0)), u.x), u.y);
}

float fbm(vec2 p)
{
    float sum = 0.0;
    float amplitude = 0.5;
    for (int i = 0; i < 5; i++) {
        sum += amplitude * noise(p);
        p *= 2.03;
        amplitude *= 0.5;
    }
    return sum;
}

vec3 tonemap(vec3 color)
{
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((color * (a * color + b)) / (color * (c * color + d) + e), 0.0, 1.0);
}

// Round heaps with creases between them, like the top of a sea of clouds.
float heaps(vec2 p, int octaves)
{
    p += vec2(time * 0.10, time * 0.035);
    vec2 bent = p + 2.6 * vec2(noise(p * 0.11 + 4.0), noise(p * 0.11 + 9.0));
    float sum = 3.6 * noise(bent * 0.045);
    float amplitude = 2.6;
    float scale = 0.10;
    for (int i = 0; i < octaves; i++) {
        float n = abs(noise(bent * scale + float(i) * 17.3) * 2.0 - 1.0);
        sum += amplitude * sqrt(n + 0.02);
        bent = mat2(0.8, 0.6, -0.6, 0.8) * bent;
        scale *= 2.1;
        amplitude *= i < 2 ? 0.46 : 0.30;
    }
    return sum;
}

const float SEA = -21.0; // Lowest point of the clouds.
const float THICK = 9.0;

vec3 seaOfClouds(vec3 direction, vec3 sky)
{
    float start = max((SEA + THICK - cameraPosition.y) / direction.y, 0.0);
    float end = (SEA - cameraPosition.y) / direction.y;
    if (end > 900.0) {
        return sky;
    }
    // Walk along the ray to the surface, then come back on it.
    float t = start;
    float before = start;
    const int STEPS = 44;
    for (int i = 1; i <= STEPS; i++) {
        float next = mix(start, end, float(i) / float(STEPS));
        vec3 p = cameraPosition + direction * next;
        t = next;
        if (p.y < SEA + heaps(p.xz, 3)) {
            break;
        }
        before = next;
    }
    int detail = t < 90.0 ? 6 : t < 220.0 ? 5 : 3;
    for (int i = 0; i < 6; i++) {
        float middle = (before + t) * 0.5;
        vec3 p = cameraPosition + direction * middle;
        if (p.y < SEA + heaps(p.xz, detail)) {
            t = middle;
        } else {
            before = middle;
        }
    }

    vec3 p = cameraPosition + direction * t;
    float e = 0.10 + t * 0.004;
    float here = heaps(p.xz, detail);
    vec3 normal = normalize(vec3(here - heaps(p.xz + vec2(e, 0.0), detail), e * 1.35, here - heaps(p.xz + vec2(0.0, e), detail)));
    // Shadow of a heap on the next one.
    vec2 toward = normalize(keyDirection.xz + 0.0001);
    float climb = keyDirection.y / max(length(keyDirection.xz), 0.05);
    float shade = 0.0;
    for (int i = 1; i <= 4; i++) {
        float far = float(i) * 1.3;
        shade = max(shade, (heaps(p.xz + toward * far, 3) - here - climb * far) / (0.8 + 0.5 * float(i)));
    }
    float lit = 1.0 - 0.75 * clamp(shade, 0.0, 1.0);
    // Light goes through a cloud: its dark side is never black.
    float facing = clamp(dot(normal, keyDirection) * 0.62 + 0.38, 0.0, 1.0);
    float deep = smoothstep(0.8, 6.6, here);
    vec3 color = keyColor * facing * facing * lit * mix(0.12, 0.40, deep) + skyAmbient * mix(0.24, 0.82, deep) * (0.55 + 0.45 * normal.y);
    float silver = pow(max(dot(direction, sunDirection), 0.0), 6.0) * smoothstep(-0.05, 0.1, sunDirection.y);
    color += sunColor * silver * 0.35 * deep;
    float haze = 1.0 - exp(-pow(t * 0.0060, 1.6));
    return mix(color, sky, haze);
}

void main()
{
    vec2 uv = gl_FragCoord.xy / resolution * 2.0 - 1.0;
    float aspect = resolution.x / resolution.y;
    vec3 direction = normalize(cameraForward
                             + uv.x * aspect * tanHalfFov * cameraRight
                             + uv.y * tanHalfFov * cameraUp);
    float height = direction.y;

    vec3 color = mix(horizonColor, zenithColor, pow(clamp(height, 0.0, 1.0), 0.45));
    if (height < 0.0) {
        color = horizonColor;
    }

    float sunAbove = smoothstep(-0.12, 0.02, sunDirection.y);
    float sunDot = max(dot(direction, sunDirection), 0.0);
    color += sunColor * (smoothstep(0.9990, 0.9995, sunDot) * 8.0 + pow(sunDot, 10.0) * 0.35) * sunAbove;

    if (height < -0.002 && cameraPosition.y > SEA + THICK * 0.6) {
        color = seaOfClouds(direction, color);
    }

    vec3 moonDirection = -sunDirection;
    float moonDot = max(dot(direction, moonDirection), 0.0);
    if (height > 0.0)
    color += vec3(0.85, 0.9, 1.0) * (smoothstep(0.9992, 0.9996, moonDot) * 1.6 + pow(moonDot, 60.0) * 0.06) * night;

    if (height > 0.0) {
        // One round star in some cells of the sky. The middle of the cell must be close to the sky,
        // or the edge of the cell would cut the star.
        const float CELLS = 110.0;
        vec3 middle = floor(direction * CELLS) + 0.5;
        float chance = hash(middle - 0.5);
        if (chance > 0.90 && abs(length(middle) - CELLS) < 0.15) {
            float seed = (chance - 0.90) / 0.10;
            float size = mix(0.055, 0.105, seed * seed * seed);
            float away = distance(direction, normalize(middle)) * CELLS / size;
            float twinkle = 0.75 + 0.25 * sin(time * (1.0 + 2.0 * fract(seed * 7.0)) + seed * 120.0);
            vec3 tone = mix(vec3(0.70, 0.82, 1.0), vec3(1.0, 0.90, 0.75), fract(seed * 13.0));
            color += tone * exp(-0.5 * away * away) * mix(0.35, 1.5, seed * seed) * twinkle
                     * night * smoothstep(0.0, 0.25, height);
        }
    }

    if (height > 0.01) {
        vec2 cloudPosition = direction.xz / (height + 0.12) * 1.4 + vec2(time * 0.012, time * 0.004);
        float cloud = smoothstep(0.48, 0.78, fbm(cloudPosition));
        vec3 litCloud = horizonColor * 1.25 + sunColor * 0.25;
        vec3 cloudColor = mix(litCloud, vec3(0.025, 0.03, 0.05), night);
        color = mix(color, cloudColor, cloud * 0.75 * smoothstep(0.01, 0.3, height));
    }

    color = tonemap(color * 1.1);
    finalColor = vec4(pow(color, vec3(1.0 / 2.2)), 1.0);
}
