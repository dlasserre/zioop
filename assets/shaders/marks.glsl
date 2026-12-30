// Marks left on the ground by the fallen monsters, and by the steps of the others. Shared by grass.vs and lit.fs.
#define MAX_MARKS 16

uniform int markCount;
uniform vec4 markPlace[MAX_MARKS]; // Middle (x and z), radius, strength.
uniform vec3 markStyle[MAX_MARKS]; // Heat, 1 for the lightning and 0 for the fire, height of the ground.

uniform vec4 magicZone; // Middle (x and z) and radius of the living ground, night from 0 to 1.

// What the monsters leave when they walk, seen from above. Red: burnt, green: ploughed, blue: lightning,
// alpha: embers in the burnt ground, living light elsewhere.
uniform sampler2D trailMap;
uniform vec4 trailPlace; // First corner (x and z) and size of the map. No size: no map.
uniform float trailTime;

float markHash(vec2 p)
{
    p = fract(p * vec2(0.1031, 0.1030));
    p += dot(p, p.yx + 33.33);
    return fract((p.x + p.y) * p.x);
}

float markNoise(vec2 p)
{
    vec2 cell = floor(p);
    vec2 t = fract(p);
    t = t * t * (3.0 - 2.0 * t);
    return mix(mix(markHash(cell), markHash(cell + vec2(1.0, 0.0)), t.x),
               mix(markHash(cell + vec2(0.0, 1.0)), markHash(cell + vec2(1.0, 1.0)), t.x), t.y);
}

// Lightning runs in the ground like roots: crooked branches that split on their way out.
// x: burnt ground along the branches, y: their thin bright middle.
vec2 branches(vec2 offset, float r, vec2 seed)
{
    vec2 bend = vec2(markNoise(offset * 11.0 + seed), markNoise(offset * 11.0 + seed + 31.0)) - 0.5;
    bend += 0.5 * (vec2(markNoise(offset * 31.0 + seed), markNoise(offset * 31.0 + seed + 31.0)) - 0.5);
    vec2 bent = offset + bend * 0.16 * smoothstep(0.0, 0.4, r);
    float angle = atan(bent.y, bent.x);
    vec2 line = vec2(1.0 - smoothstep(0.10, 0.30, r), 1.0 - smoothstep(0.01, 0.07, r));
    for (int i = 0; i < 2; i++) {
        float count = i == 0 ? 5.0 : 9.0;
        float turn = angle * count / 6.28318 + float(i) * 0.31;
        float away = abs(fract(turn) - 0.5) / count * 6.28318 * r; // In shares of the radius.
        float reach = 0.55 + 0.45 * markHash(vec2(mod(floor(turn), count), float(i) + 3.0) + seed);
        float inside = (1.0 - smoothstep(reach - 0.30, reach, r)) * (i == 0 ? 1.0 : smoothstep(0.35, 0.50, r));
        float thin = 1.0 - 0.6 * r;
        line = max(line, inside * (1.0 - smoothstep(vec2(0.04, 0.008) * thin, vec2(0.14, 0.028) * thin, vec2(away))));
    }
    return line;
}

// The trace of the steps, 0 where nobody walked.
vec4 trailAt(vec2 position)
{
    vec2 place = (position - trailPlace.xy) / max(trailPlace.zw, 0.001);
    if (trailPlace.z <= 0.0 || min(place.x, place.y) < 0.0 || max(place.x, place.y) > 1.0) {
        return vec4(0.0);
    }
    return textureLod(trailMap, vec2(place.x, 1.0 - place.y), 0.0);
}

// Thin red veins between the burnt pieces.
float veinsAt(vec2 place)
{
    float vein = 1.0 - smoothstep(0.0, 0.09, abs(markNoise(place * 40.0) - 0.5));
    return vein * smoothstep(0.42, 0.80, markNoise(place * 11.0 + 5.0));
}

// Three sizes of noise, turned each time: no square shape is left.
float soil(vec2 p)
{
    const mat2 TURN = mat2(1.68, 1.26, -1.26, 1.68);
    float sum = 0.55 * markNoise(p);
    p = TURN * p + 5.7;
    sum += 0.29 * markNoise(p);
    p = TURN * p + 5.7;
    return sum + 0.16 * markNoise(p);
}

// The ground is broken in pieces. x: distance to the closest crack, y: a number for this piece, from 0 to 1.
// All the cracks move when "jump" changes.
vec2 piecesAt(vec2 p, float jump)
{
    p += 0.45 * vec2(soil(p * 1.9), soil(p * 1.9 + 31.0));
    vec2 cell = floor(p);
    vec2 nearest = vec2(8.0), next = vec2(8.0);
    float number = 0.0;
    for (int j = -1; j <= 1; j++) {
        for (int i = -1; i <= 1; i++) {
            vec2 other = cell + vec2(i, j);
            vec2 middle = other + 0.1 + 0.8 * vec2(markHash(other + jump), markHash(other + jump + 57.0)) - p;
            if (dot(middle, middle) < dot(nearest, nearest)) {
                next = nearest;
                nearest = middle;
                number = markHash(other + 91.0);
            } else if (dot(middle, middle) < dot(next, next)) {
                next = middle;
            }
        }
    }
    return vec2(dot(0.5 * (nearest + next), normalize(next - nearest)), number);
}

// Same three numbers as markAt, for the steps of the dragon and of the storm beast. "plate" is the piece of black ground.
vec3 stepMark(vec2 place, vec4 trail, vec2 plate)
{
    vec3 mark = vec3(0.0);
    if (trail.r > 0.0) {
        float rough = 1.1 * (soil(place * 7.0) - 0.5);
        mark.x = smoothstep(0.30, 0.50, trail.r + rough * min(trail.r * 3.0, 1.0));
        // The cracks between the black pieces stay red, more or less. The strongest fire fills them all.
        float crack = 1.0 - smoothstep(0.02, 0.07 + 0.18 * trail.a * smoothstep(0.35, 0.75, soil(place * 4.0)), plate.x);
        mark.y = mark.x * trail.a * (0.01 + 1.3 * crack * smoothstep(0.30, 0.62, soil(place * 5.0 + 9.0) + 0.3 * trail.a * trail.a));
    }
    if (trail.b > 0.0) {
        // The current runs in the cracks of the ground, and changes its way several times per second.
        float beat = floor(trailTime * 9.0);
        float away = piecesAt(place * 6.0, mod(beat, 64.0)).x;
        float current = trail.b * smoothstep(0.38, 0.60, soil(place * 3.5 + beat * 1.7));
        mark.x = max(mark.x, 0.6 * trail.b * (1.0 - smoothstep(0.03, 0.12, away)));
        mark.z = (1.0 - smoothstep(0.004, 0.042, away)) * current;
    }
    return mark;
}

// x: how burnt the ground is, y: embers still red, z: lightning still bright.
vec3 markAt(vec3 position)
{
    vec2 place = position.xz;
    vec3 mark = vec3(0.0);
    for (int i = 0; i < min(markCount, MAX_MARKS); i++) {
        vec2 offset = place - markPlace[i].xy;
        float r = length(offset) / markPlace[i].z;
        // The leaves above are not burnt.
        if (r > 1.3 || abs(position.y - markStyle[i].z) > 0.12) {
            continue;
        }
        float strength = markPlace[i].w;
        float heat = markStyle[i].x;
        if (markStyle[i].y > 0.5) {
            vec2 line = branches(offset / markPlace[i].z, r, floor(markPlace[i].xy * 7.0));
            mark = max(mark, vec3(line.x * strength, 0.0, line.y * heat));
        } else {
            float edge = r + (markNoise(place * 9.0) - 0.5) * 0.45 + (markNoise(place * 27.0) - 0.5) * 0.20;
            float burnt = 1.0 - smoothstep(0.60, 0.92, edge);
            float ring = smoothstep(0.30, 0.70, edge) * (1.0 - smoothstep(0.74, 0.94, edge));
            mark = max(mark, vec3(burnt * strength, (ring * 0.8 + 0.2 * burnt) * veinsAt(place) * heat, 0.0));
        }
    }
    return mark;
}

// The living light. x: left by the steps, y: rest of the night, only in the zone.
vec2 magicAt(vec2 place, vec4 trail)
{
    float steps = trail.a * (0.10 + 1.3 * smoothstep(0.30, 0.72, soil(place * 8.0))) * (1.0 - smoothstep(0.0, 0.1, trail.r)) * (0.75 + 0.45 * magicZone.w);
    float edge = distance(place, magicZone.xy) / max(magicZone.z, 0.001);
    if (edge > 1.3) {
        return vec2(steps, 0.0);
    }
    float zone = 1.0 - smoothstep(0.70, 1.0, edge + (markNoise(place * 1.7 + 9.0) - 0.5) * 0.5);
    return vec2(steps, magicZone.w * zone);
}

// Height of the ploughed earth, from 0 to about 1: two furrows, and lumps everywhere.
float ploughedAt(vec2 place, float trail)
{
    vec2 lump = piecesAt(place * 15.0, 0.0);
    float height = smoothstep(0.0, 0.40, lump.x) * (0.15 + 0.45 * lump.y) + 0.55 * soil(place * 32.0);
    return trail * (0.35 + 0.75 * height);
}

// Where the earth is open, with a crooked edge.
float dugAt(vec2 place, float trail)
{
    float rough = 1.2 * (soil(place * 6.0 + 13.0) - 0.5);
    return smoothstep(0.28, 0.42, trail + rough * min(trail * 3.0, 1.0));
}

const vec3 EARTH = vec3(0.105, 0.058, 0.030);
const vec3 MAGIC_BLUE = vec3(0.02, 1.15, 1.75);
const vec3 MAGIC_VIOLET = vec3(0.85, 0.14, 1.9);
const vec3 MARK_EMBER = vec3(2.4, 0.36, 0.03);
const vec3 MARK_STORM = vec3(0.25, 2.3, 2.9);
