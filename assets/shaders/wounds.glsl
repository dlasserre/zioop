// Marks of the blows on the skin. Put after melt.glsl, before creature.fs.
// They are painted on the resting shape, so they stay on the skin while the body moves.
#define MAX_WOUNDS 6

uniform int woundCount;
uniform vec2 woundNeck; // No mark above it, to keep the face clean: height, softness.
uniform vec4 woundPlace[MAX_WOUNDS]; // Middle on the resting shape, size.
uniform vec4 woundAxis[MAX_WOUNDS];  // Where the blow came from, kind: 0 claws, 1 fire, 2 lightning, 3 iron, 4 light.
uniform vec4 woundState[MAX_WOUNDS]; // How open it is, heat, chance, light of the healing.

struct Skin {
    vec3 albedo;
    vec3 normal;
    float roughness;
    float open;     // 0 in the hollows.
    float metallic;
    vec3 light;     // What shines by itself.
};

// One mark, seen from the front, at one point.
struct Mark {
    float height; // Below 0: carved in the skin.
    float deep;   // Inside of the mark.
    float edge;   // Skin around it.
    float glow;   // Where the heat stays.
};

float woundNoise(vec2 p, float chance)
{
    return meltNoise(vec3(p, 0.0) + vec3(40.0 + 7.0 * chance, 40.0, 40.0 + 31.0 * chance));
}

// Three or four curved cuts, one for each claw. They start wide and end like a needle.
Mark claws(vec2 p, float open, float chance)
{
    Mark mark = Mark(0.0, 0.0, 0.0, 0.0);
    float turn = 0.45 + 0.5 * chance;
    p = mat2(cos(turn), sin(turn), -sin(turn), cos(turn)) * p;
    for (int k = 0; k < 4; k++) {
        float away = float(k) - 1.5;
        float reach = 0.98 - 0.13 * away * away + 0.12 * sin(chance * 40.0 + float(k) * 2.3);
        float t = (p.y - 0.10 * away) / reach;
        if (abs(t) >= 1.0) {
            continue;
        }
        float middle = away * (0.40 + 0.05 * t) + 0.20 * t * t + 0.03 * (woundNoise(p * 5.0, chance) - 0.5);
        float wide = 0.105 * open * pow(1.0 - t * t, 0.7) * (0.75 + 0.45 * t);
        wide *= 0.85 + 0.35 * woundNoise(vec2(p.y * 9.0, float(k) * 5.0), chance);
        float d = abs(p.x - middle) / max(wide, 0.001);
        float cut = 1.0 - smoothstep(0.35, 1.0, d);
        float lip = smoothstep(0.75, 1.10, d) * (1.0 - smoothstep(1.15, 2.3, d)) * smoothstep(0.0, 0.03, wide);
        mark.height += -0.075 * cut + 0.030 * lip;
        mark.deep = max(mark.deep, cut);
        mark.edge = max(mark.edge, (1.0 - smoothstep(0.9, 2.8, d)) * smoothstep(0.0, 0.03, wide));
    }
    return mark;
}

// Burnt skin that split while it dried: black plates, embers in the cracks.
Mark burn(vec2 p, float open, float chance)
{
    float r = length(p) + (woundNoise(p * 2.2, chance) - 0.5) * 0.65 + (woundNoise(p * 6.0, chance) - 0.5) * 0.22;
    float limit = 0.78 * open;
    float inside = 1.0 - smoothstep(limit - 0.16, limit, r);
    vec2 q = p * 4.2 + 1.2 * woundNoise(p * 3.0, chance);
    vec2 cell = floor(q);
    float nearest = 9.0;
    float second = 9.0;
    float plate = 0.0;
    for (int x = -1; x <= 1; x++) {
        for (int y = -1; y <= 1; y++) {
            vec2 other = cell + vec2(x, y);
            vec3 random = meltHash(vec3(other + 40.0, 9.0 + 50.0 * chance));
            float d = distance(q, other + 0.1 + 0.8 * random.xy);
            if (d < nearest) {
                second = nearest;
                nearest = d;
                plate = random.z;
            } else {
                second = min(second, d);
            }
        }
    }
    float crack = 1.0 - smoothstep(0.02, 0.13, second - nearest);
    Mark mark;
    mark.height = inside * (-0.030 * crack + 0.014 * plate) + 0.020 * smoothstep(limit - 0.22, limit - 0.04, r) * (1.0 - smoothstep(limit - 0.04, limit + 0.12, r));
    mark.deep = inside;
    mark.edge = 1.0 - smoothstep(limit - 0.05, limit + 0.32, r);
    float ember = smoothstep(0.38, 0.66, woundNoise(p * 2.6 + 5.0, chance)); // Some cracks are already cold.
    mark.glow = inside * crack * (0.06 + 0.94 * ember) * smoothstep(0.0, 0.5, limit - r + 0.25);
    return mark;
}

// The lightning runs under the skin: a few broken lines that split in two, like bare branches.
Mark roots(vec2 p, float open, float chance)
{
    const float COUNT = 6.0;
    float r = length(p);
    float place = atan(p.y, p.x) / 6.28318 * COUNT + 0.5 * COUNT + chance;
    float number = mod(floor(place), COUNT);
    float across = (fract(place) - 0.5) / COUNT * 6.28318 * r;
    vec3 random = meltHash(vec3(number, 5.0, 50.0 * chance));
    float reach = open * (0.55 + 0.45 * random.x);

    // The line changes its direction at each step, never in between.
    float stride = r * 7.0;
    float before = meltHash(vec3(floor(stride), number, 60.0 * chance)).y - 0.5;
    float after = meltHash(vec3(floor(stride) + 1.0, number, 60.0 * chance)).y - 0.5;
    float line = mix(before, after, fract(stride)) * 0.17 * smoothstep(0.0, 0.25, r);
    float wide = 1.0 - smoothstep(0.07, 0.13, r);
    float thin = 1.0 - smoothstep(0.02, 0.09, r);
    for (int i = 0; i < 3; i++) {
        float start = i == 0 ? 0.0 : i == 1 ? 0.22 + 0.10 * random.y : 0.42 + 0.12 * random.z;
        float side = i == 0 ? 0.0 : (i == 1) == (random.z > 0.5) ? 0.55 : -0.55;
        float end = i == 0 ? reach : min(reach, start + 0.32);
        if (r < start || r > end) {
            continue;
        }
        float left = 1.0 - (r - start) / max(end - start, 0.01);
        float away = abs(across - line - side * (r - start));
        float size = (i == 0 ? 0.050 : 0.032) * (0.25 + 0.75 * left);
        wide = max(wide, 1.0 - smoothstep(0.45 * size, size, away));
        thin = max(thin, 1.0 - smoothstep(0.10 * size, 0.42 * size, away));
    }
    Mark mark;
    mark.height = -0.030 * wide * open;
    mark.deep = wide * open;
    mark.edge = max(wide, 0.55 * (1.0 - smoothstep(0.05, 0.60, r))) * open;
    mark.glow = thin * open;
    return mark;
}

// A hot fist of iron: four knuckles printed in the skin, and short cracks all around.
Mark dent(vec2 p, float open, float chance)
{
    float turn = 1.1 * (chance - 0.5);
    p = mat2(cos(turn), sin(turn), -sin(turn), cos(turn)) * p;
    float nearest = 9.0; // Distance to the closest knuckle, below 0 inside.
    for (int k = 0; k < 4; k++) {
        float away = float(k) - 1.5;
        vec3 random = meltHash(vec3(float(k), 7.0, 50.0 * chance));
        vec2 q = p - vec2(0.32 * away, 0.10 - 0.055 * away * away + 0.05 * (random.x - 0.5));
        q /= vec2(0.135, 0.185 - 0.02 * abs(away)) * (0.88 + 0.24 * random.y);
        nearest = min(nearest, 0.15 * (length(q) - 1.0));
    }
    nearest += 0.050 * (woundNoise(p * 6.0, chance) - 0.5);
    float print = 1.0 - smoothstep(-0.110, 0.010, nearest); // Round like a bowl.
    float rim = smoothstep(0.0, 0.025, nearest) * (1.0 - smoothstep(0.025, 0.085, nearest));

    float r = length(p * vec2(0.85, 1.25));
    float place = (atan(p.y, p.x) / 6.28318 + 0.015 * (woundNoise(p * 7.0, chance) - 0.5)) * 11.0;
    vec3 random = meltHash(vec3(mod(floor(place), 11.0), 3.0, 50.0 * chance));
    float away = abs(fract(place) - 0.25 - 0.5 * random.x) / 11.0 * 6.28318 * r;
    float end = 0.72 + 0.35 * random.y;
    float size = 0.034 * clamp((end - r) / 0.45, 0.0, 1.0);
    float crack = smoothstep(0.0, 0.04, nearest) * (1.0 - smoothstep(0.35 * size, size + 0.001, away)) * step(r, end);

    Mark mark;
    mark.height = open * (-0.085 * print + 0.030 * rim - 0.022 * crack);
    mark.deep = open * max(crack, 0.80 * print);
    mark.edge = open * (1.0 - smoothstep(0.02, 0.42, nearest));
    float ember = smoothstep(0.42, 0.62, woundNoise(p * 5.0 + 3.0, chance)); // The iron does not burn evenly.
    mark.glow = open * max(0.8 * crack, ember * smoothstep(-0.075, -0.025, nearest) * (1.0 - smoothstep(-0.020, 0.012, nearest)));
    return mark;
}

// A flower of light printed in the skin: five petals, each one with a vein that still shines.
Mark flower(vec2 p, float open, float chance)
{
    float r = length(p);
    float place = atan(p.y, p.x) / 6.28318 * 5.0 + chance;
    float across = fract(place) - 0.5; // From one side of a petal to the other.
    float number = mod(floor(place), 5.0);
    float reach = open * (0.82 + 0.20 * meltHash(vec3(number, 11.0, 50.0 * chance)).x);
    float limit = reach * (0.30 + 0.70 * pow(max(cos(across * 3.14159), 0.0), 0.65));
    limit += 0.05 * (woundNoise(p * 6.0, chance) - 0.5);
    float inside = 1.0 - smoothstep(limit - 0.10, limit, r);
    float rim = smoothstep(limit - 0.16, limit - 0.03, r) * (1.0 - smoothstep(limit - 0.03, limit + 0.08, r));
    float vein = 1.0 - smoothstep(0.012, 0.045, abs(across) * r);
    vein *= smoothstep(0.10, 0.20, r) * (1.0 - smoothstep(limit - 0.25, limit - 0.08, r));

    Mark mark;
    mark.height = open * (-0.050 * inside + 0.026 * rim + 0.016 * vein);
    mark.deep = inside;
    mark.edge = 1.0 - smoothstep(limit - 0.05, limit + 0.30, r);
    mark.glow = open * max(max(vein, 0.75 * rim), 1.0 - smoothstep(0.08, 0.15, r));
    return mark;
}

Mark markAt(vec2 p, int i)
{
    float kind = woundAxis[i].w;
    float open = woundState[i].x;
    float chance = woundState[i].z;
    return kind < 0.5 ? claws(p, open, chance) : kind < 1.5 ? burn(p, open, chance) : kind < 2.5 ? roots(p, open, chance)
         : kind < 3.5 ? dent(p, open, chance) : flower(p, open, chance);
}

void paintWounds(inout Skin skin, vec3 rest, vec3 position, float metal)
{
    if (woundCount == 0) {
        return;
    }
    vec3 restX = dFdx(rest);
    vec3 restY = dFdy(rest);
    vec3 restNormal = normalize(cross(restX, restY) + vec3(1e-12));
    vec3 placeX = dFdx(position);
    vec3 placeY = dFdy(position);
    vec3 normal = skin.normal;
    vec3 towardX = cross(placeY, normal);
    vec3 towardY = cross(normal, placeX);
    float area = dot(placeX, towardX);

    float below = 1.0 - smoothstep(woundNeck.x - woundNeck.y, woundNeck.x, rest.y);
    if (below <= 0.0) {
        return;
    }

    for (int i = 0; i < min(woundCount, MAX_WOUNDS); i++) {
        float size = woundPlace[i].w;
        vec3 offset = (rest - woundPlace[i].xyz) / size;
        vec3 axis = woundAxis[i].xyz;
        float depth = dot(offset, axis);
        // Not on the back, nor on an arm in front of the body.
        float seen = smoothstep(0.05, 0.35, dot(restNormal, axis)) * smoothstep(-1.2, -0.8, depth) * below;
        if (seen <= 0.0 || dot(offset, offset) - depth * depth > 1.7) {
            continue;
        }
        vec3 right = normalize(cross(vec3(0.0, 1.0, 0.0), axis));
        vec3 up = cross(axis, right);
        vec2 p = vec2(dot(offset, right), dot(offset, up));
        float kind = woundAxis[i].w;
        float heat = woundState[i].y;
        Mark mark = markAt(p, i);

        // Slope of the mark, turned into a new direction for the light.
        const float STEP = 0.012;
        vec2 slope = vec2(markAt(p + vec2(STEP, 0.0), i).height, markAt(p + vec2(0.0, STEP), i).height) - mark.height;
        slope *= seen / STEP;
        float slopeX = dot(slope, vec2(dot(restX, right), dot(restX, up)));
        float slopeY = dot(slope, vec2(dot(restY, right), dot(restY, up)));
        float scale = length(placeX) / max(length(restX), 1e-9); // From the resting shape to the world.
        skin.normal = normalize(abs(area) * skin.normal - sign(area) * scale * (slopeX * towardX + slopeY * towardY));

        float deep = mark.deep * seen;
        float edge = mark.edge * seen;
        vec3 tone = skin.albedo;
        if (kind < 0.5) {
            vec3 around = mix(tone * vec3(0.95, 0.45, 0.38), tone * 0.75, metal);
            vec3 inside = mix(mix(vec3(0.42, 0.018, 0.012), vec3(0.11, 0.003, 0.004), mark.deep), vec3(0.72, 0.70, 0.67), metal);
            skin.albedo = mix(mix(tone, around, 0.75 * edge), inside, smoothstep(0.1, 0.6, deep));
            skin.roughness = mix(skin.roughness, mix(0.22, 0.30, metal), deep);
            skin.metallic = mix(skin.metallic, metal, deep);
            skin.open *= 1.0 - 0.45 * deep * (1.0 - metal);
        } else if (kind < 1.5) {
            // Heated metal keeps the colours of the fire: straw, purple, then blue.
            vec3 tint = mix(vec3(0.62, 0.36, 0.10), mix(vec3(0.30, 0.08, 0.30), vec3(0.06, 0.13, 0.36), smoothstep(0.45, 0.8, mark.edge)), smoothstep(0.1, 0.5, mark.edge));
            vec3 around = mix(tone * vec3(0.62, 0.30, 0.20), tint, metal);
            vec3 inside = mix(vec3(0.010, 0.008, 0.007), vec3(0.022, 0.018, 0.016), metal);
            skin.albedo = mix(mix(tone, around, 0.85 * edge), inside, deep);
            skin.roughness = mix(skin.roughness, 0.80, deep);
            skin.metallic *= 1.0 - deep;
            skin.open *= 1.0 - (0.35 + 0.5 * mark.glow) * deep;
            skin.light += vec3(2.9, 0.50, 0.045) * mark.glow * seen * heat;
        } else if (kind < 2.5) {
            vec3 around = mix(tone * vec3(0.72, 0.58, 0.70), tone * vec3(0.55, 0.62, 0.78), metal);
            skin.albedo = mix(mix(tone, around, 0.7 * edge), vec3(0.045, 0.030, 0.045), 0.92 * deep);
            skin.roughness = mix(skin.roughness, 0.45, deep);
            skin.metallic *= 1.0 - deep;
            skin.light += vec3(0.16, 1.9, 2.5) * mark.glow * seen * (0.06 + heat);
        } else if (kind > 3.5) {
            vec3 around = mix(tone * vec3(0.80, 0.42, 0.62), tone * vec3(0.80, 0.58, 0.66), metal);
            vec3 inside = mix(vec3(0.150, 0.012, 0.070), vec3(0.100, 0.016, 0.050), metal);
            skin.albedo = mix(mix(tone, around, 0.8 * edge), inside, 0.92 * deep);
            skin.roughness = mix(skin.roughness, 0.40, deep);
            skin.metallic *= 1.0 - deep;
            skin.open *= 1.0 - 0.30 * deep;
            skin.light += vec3(2.4, 0.85, 0.30) * mark.glow * seen * (0.10 + heat);
        } else {
            vec3 around = mix(tone * vec3(0.55, 0.30, 0.42), tone * 0.62, metal);
            vec3 inside = mix(vec3(0.10, 0.012, 0.020), vec3(0.05, 0.040, 0.036), metal);
            skin.albedo = mix(mix(tone, around, 0.85 * edge), inside, deep);
            // The paint is gone where the metal was folded.
            float rim = smoothstep(0.012, 0.026, mark.height) * seen * metal;
            skin.albedo = mix(skin.albedo, vec3(0.70, 0.68, 0.65), 0.8 * rim);
            skin.metallic = mix(skin.metallic, 1.0, rim);
            skin.roughness = mix(skin.roughness, 0.35, 0.7 * edge);
            skin.open *= 1.0 - 0.65 * deep;
            skin.light += vec3(2.2, 0.42, 0.04) * mark.glow * seen * heat * heat;
        }
        skin.light += vec3(0.10, 1.5, 0.95) * woundState[i].w * (0.12 * edge + 0.75 * deep);
    }
}
