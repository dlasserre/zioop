// How a creature appears and vanishes. Shared by creature.vs, creature.fs and creature_depth.fs.
// Everything is measured on the resting shape, so the pattern stays on the skin while the body moves.
uniform float presence;   // 1: the body is whole, 0: nothing is left of it.
uniform float rise;       // 1: it comes from the feet to the head, 0: from everywhere at once.
uniform float shards;     // 1: it breaks into shards, 0: it burns away.
uniform float restHeight; // Height of the resting shape.

const float BURN_EDGE = 0.10;

vec3 meltHash(vec3 p)
{
    p = fract(p * vec3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yxz + 33.33);
    return fract((p.xxy + p.yxx) * p.zyx);
}

float meltNoise(vec3 p)
{
    vec3 cell = floor(p);
    vec3 t = fract(p);
    t = t * t * (3.0 - 2.0 * t);
    vec2 o = vec2(0.0, 1.0);
    vec4 low = vec4(meltHash(cell).x, meltHash(cell + o.yxx).x, meltHash(cell + o.xyx).x, meltHash(cell + o.yyx).x);
    vec4 high = vec4(meltHash(cell + o.xxy).x, meltHash(cell + o.yxy).x, meltHash(cell + o.xyy).x, meltHash(cell + o.yyy).x);
    vec4 near = mix(low, high, t.z);
    return mix(mix(near.x, near.y, t.x), mix(near.z, near.w, t.x), t.y);
}

// How far a point is from the edge of the burning holes. Below 0, it is gone.
float burnMargin(vec3 rest)
{
    vec3 p = rest / restHeight + 20.0;
    float grain = meltNoise(p * 9.0) * 0.55 + meltNoise(p * 23.0) * 0.30 + meltNoise(p * 60.0) * 0.15;
    float last = mix(smoothstep(0.18, 0.82, grain), clamp(rest.y / restHeight, 0.0, 1.0), rise);
    return presence * (1.0 + 2.0 * BURN_EDGE) - last;
}

struct Shard {
    vec3 middle;
    vec3 random;
    float border; // Distance to the next shard, 0 on the crack.
};

Shard findShard(vec3 rest)
{
    float size = restHeight * 0.125;
    vec3 p = rest / size + 40.0;
    vec3 cell = floor(p);
    float nearest = 9.0;
    float second = 9.0;
    Shard shard;
    for (int x = -1; x <= 1; x++) {
        for (int y = -1; y <= 1; y++) {
            for (int z = -1; z <= 1; z++) {
                vec3 other = cell + vec3(x, y, z);
                vec3 random = meltHash(other);
                vec3 middle = other + 0.1 + 0.8 * random;
                float d = distance(p, middle);
                if (d < nearest) {
                    second = nearest;
                    nearest = d;
                    shard.middle = (middle - 40.0) * size;
                    shard.random = meltHash(other + 17.0);
                } else {
                    second = min(second, d);
                }
            }
        }
    }
    shard.border = second - nearest;
    return shard;
}

// From 0, still in its place, to 1, gone. Each shard leaves at its own time.
float shardFlight(Shard shard)
{
    return clamp((1.0 - presence - shard.random.x * 0.55) / 0.45, 0.0, 1.0);
}

// "crack" is not 0 on a triangle between two shards. Once they fly, it would be stretched, so it is not drawn.
bool isGone(vec3 rest, float flight, vec3 crack)
{
    if (shards > 0.5) {
        return flight > 0.0 && (flight > 0.999 || length(crack) > 0.0005 * restHeight);
    }
    return burnMargin(rest) < 0.0;
}
