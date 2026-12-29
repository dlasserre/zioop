// Marks left on the ground by the fallen monsters. Shared by grass.vs and lit.fs.
#define MAX_MARKS 16

uniform int markCount;
uniform vec4 markPlace[MAX_MARKS]; // Middle (x and z), radius, strength.
uniform vec3 markStyle[MAX_MARKS]; // Heat, 1 for the lightning and 0 for the fire, height of the ground.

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
            // Thin red veins between the burnt pieces.
            float vein = 1.0 - smoothstep(0.0, 0.09, abs(markNoise(place * 40.0) - 0.5));
            vein *= smoothstep(0.42, 0.80, markNoise(place * 11.0 + 5.0));
            mark = max(mark, vec3(burnt * strength, (ring * 0.8 + 0.2 * burnt) * vein * heat, 0.0));
        }
    }
    return mark;
}

const vec3 MARK_EMBER = vec3(2.4, 0.36, 0.03);
const vec3 MARK_STORM = vec3(0.25, 2.3, 2.9);
