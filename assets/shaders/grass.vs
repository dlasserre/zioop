// Builds one blade of grass from a few numbers, then lets the wind bend it. Put after marks.glsl.
layout(location = 0) in vec4 bladeRoot;  // Position on the ground, height.
layout(location = 1) in vec4 bladeShape; // Lean direction, bend, half width, random seed.
layout(location = 2) in vec2 bladeSlope; // Horizontal part of the ground normal.
layout(location = 3) in vec4 bladeTone;  // Color, kind.

uniform mat4 viewProjection;
uniform vec3 viewPos;
uniform float time;
uniform float segments;
uniform float thickening;
uniform float pixelSize;

out vec3 fragPosition;
out vec3 fragNormal;
out vec3 fragGround;
out vec2 fragBlade; // Across (-1 to 1) and along (0 at the root, 1 at the tip).
out vec3 fragTone;
flat out int fragKind;
flat out float fragSeed;
flat out vec3 fragMark;
flat out vec3 fragMagic; // Light of the living ground.

const vec2 WIND = vec2(0.93, 0.37);
const int SEED_HEAD = 1;
const int FLOWER = 2;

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

// Same gusts as in lit.vs, so the flowers and the grass move together.
float windAt(vec2 place)
{
    float gust = smoothstep(0.35, 0.8, noise(place * 0.28 - WIND * time * 0.55 + 100.0));
    float breeze = noise(place * 1.1 - WIND * time * 1.3 + 200.0);
    return 0.10 + 0.55 * gust + 0.20 * breeze;
}

void main()
{
    vec3 root = bladeRoot.xyz;
    float height = bladeRoot.w;
    float seed = bladeShape.w;
    int kind = int(bladeTone.a * 255.0 + 0.5);

    // Burnt grass is short, and grows again while the mark fades.
    fragMark = markAt(root);
    height *= 1.0 - (0.55 + 0.25 * seed) * fragMark.x;

    // Under the steps of the monsters too. The new grass is short and pale, then it gets its height and its color back.
    vec4 trail = trailAt(root.xz);
    vec3 young = vec3(1.0);
    float cut = 0.0;
    if (trail.r + trail.g + trail.b > 0.0) {
        vec3 left = stepMark(root.xz, trail, vec2(1.0));
        cut = max(max(0.7 * smoothstep(0.0, 0.75, trail.r), left.x * step(0.01, trail.r)), max(0.45 * left.x, 0.4 * trail.g));
        cut = max(cut, dugAt(root.xz, trail.g));
        height *= 1.0 - (0.80 + 0.17 * seed) * cut;
        young = mix(young, vec3(1.22, 1.30, 0.70), cut * (1.0 - left.x));
        fragMark = max(fragMark, left);
    } else {
        height *= 1.0 + 0.7 * trail.a * trail.a; // The living light pulls the grass up.
    }

    // At night some blades and all the flowers of the living ground shine alone. The others wait for a step.
    vec2 magic = magicAt(root.xz, trail);
    float alone = kind == FLOWER ? 1.1 : smoothstep(0.80, 1.0, markHash(root.xz * 37.0)) * 0.55 + 0.015;
    float violet = smoothstep(0.55, 0.80, markNoise(root.xz * 2.6 + 40.0) + 0.25 * (markHash(root.xz * 91.0) - 0.5));
    fragMagic = mix(MAGIC_BLUE, MAGIC_VIOLET, violet) * (magic.x * (0.5 + 0.8 * seed) + magic.y * alone);

    float along = float(gl_VertexID / 2) / segments;
    float side = (gl_VertexID % 2 == 0) ? -1.0 : 1.0;

    vec2 lean = vec2(cos(bladeShape.x), sin(bladeShape.x));
    float wind = windAt(root.xz);
    float flutter = sin(time * (2.6 + 2.0 * seed) + seed * 40.0) * (0.03 + 0.10 * wind);
    float supple = kind == 0 ? 1.0 : 0.7;
    vec2 push = lean * bladeShape.y + (WIND * wind + vec2(-lean.y, lean.x) * flutter + lean * flutter * 0.5) * supple;

    // The blade keeps its length: the more it bends, the lower its tip.
    float reach = length(push);
    push *= min(1.0, 0.92 / max(reach, 0.0001));
    reach = min(reach, 0.92);
    vec3 tip = vec3(push.x, sqrt(1.0 - reach * reach), push.y);
    vec3 knee = vec3(push.x * 0.18, 0.55 + 0.1 * tip.y, push.y * 0.18);

    float t = kind == FLOWER ? 1.0 : along;
    vec3 center = root + (2.0 * (1.0 - t) * t * knee + t * t * tip) * height;
    vec3 tangent = normalize(2.0 * (1.0 - t) * knee + 2.0 * t * (tip - knee));

    vec3 eye = viewPos - root;
    float distanceToEye = length(eye);
    eye /= max(distanceToEye, 0.0001);

    // Seen exactly from the side a blade would vanish: it turns a little toward the camera.
    vec3 across = vec3(-lean.y, 0.0, lean.x);
    vec3 facing = normalize(vec3(eye.z, 0.0, -eye.x) + vec3(0.0001, 0.0, 0.0));
    facing *= dot(facing, across) < 0.0 ? -1.0 : 1.0;
    across = normalize(mix(across, facing, mix(0.35, 0.75, smoothstep(2.0, 12.0, distanceToEye))));

    vec3 position;
    vec3 normal;
    if (kind == FLOWER) {
        // A small round head on top of its stem, open to the sky and a bit toward the camera.
        normal = normalize(vec3(0.0, 1.0, 0.0) + eye * 0.7 + vec3(lean.x, 0.0, lean.y) * 0.35);
        vec3 right = normalize(cross(normal, vec3(0.13, 0.2, 1.0)));
        vec3 up = cross(right, normal);
        float radius = max(bladeShape.z, distanceToEye * pixelSize * 1.1) * (1.0 - cut);
        position = center + (right * side + up * (along * 2.0 - 1.0)) * radius;
    } else {
        float profile = (0.7 + 0.3 * smoothstep(0.0, 0.35, along)) * (1.0 - pow(along, 2.6));
        if (kind == SEED_HEAD) {
            float ear = clamp((along - 0.62) / 0.38, 0.0, 1.0);
            profile = 0.3 + 1.6 * sin(ear * 3.14159);
            profile *= step(along, 0.999);
        }
        // Never thinner than about one pixel, otherwise far grass sparkles.
        float width = max(bladeShape.z * thickening, distanceToEye * pixelSize * 0.55) * profile;
        position = center + across * side * width;
        normal = normalize(cross(across, tangent));
        normal *= dot(normal, eye) < 0.0 ? -1.0 : 1.0;
        normal = normalize(normal + across * side * 0.55); // Rounded across its width.
    }

    fragPosition = position;
    fragNormal = normal;
    fragGround = vec3(bladeSlope.x, sqrt(max(0.0, 1.0 - dot(bladeSlope, bladeSlope))), bladeSlope.y);
    fragBlade = vec2(side, along);
    fragTone = bladeTone.rgb * young;
    fragKind = kind;
    fragSeed = seed;
    gl_Position = viewProjection * vec4(position, 1.0);
}
