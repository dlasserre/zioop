// Shape of the water of a spring, shared by water.vs and water.fs.
// Every length is in model units: the basin has a radius of 1.34 and a cell measures 10.

uniform float time;
uniform float seed;     // Shifts the waves, so that two springs never move together.
uniform vec4 drops[4];  // What fell into the water: x and z, seconds since the impact, strength.

const float GRAVITY = 5.3;   // The same one pulls the falling water and drives the waves.
const float TENSION = 0.012; // Surface tension, it hurries the smallest ripples.
const float DEPTH = 0.30;
const float RADIUS = 1.34;
const float SPOUT = 1.19;    // Height where the water starts to fall.

// Where each stream hits the basin, and its thickness.
const vec3 STREAMS[3] = vec3[3](vec3(0.107, -0.600, 0.150), vec3(0.016, -0.546, 0.050), vec3(0.199, -0.568, 0.038));

struct Surface {
    float height;
    vec2 slope;
    float curvature; // Negative on a crest, which gathers the light like a magnifying glass.
};

// Speed at which a wave beats, from its wave number (2 pi / length): long waves travel faster than short ones.
float pulsation(float k)
{
    return sqrt((GRAVITY * k + TENSION * k * k * k) * tanh(k * DEPTH));
}

void addRipples(inout Surface surface, vec2 point, vec2 source, float k, float amplitude)
{
    vec2 away = point - source;
    float r = length(away) + 0.0001;
    float phase = k * r - pulsation(k) * time + seed * k;
    float size = amplitude * smoothstep(0.0, 0.10, r) * exp(-0.9 * r) / sqrt(1.0 + 4.0 * r);
    surface.height += size * sin(phase);
    surface.slope += away / r * size * k * cos(phase);
    surface.curvature -= size * k * k * sin(phase);
}

void addBreeze(inout Surface surface, vec2 point, vec2 direction, float k, float amplitude)
{
    float phase = k * dot(point, direction) - pulsation(k) * time + seed * k;
    surface.height += amplitude * sin(phase);
    surface.slope += direction * amplitude * k * cos(phase);
    surface.curvature -= amplitude * k * k * sin(phase);
}

// One ring that widens and dies, left by a flask that lands or that is taken.
void addSplash(inout Surface surface, vec2 point, vec4 drop)
{
    const float k = 16.0;
    float age = drop.z;
    vec2 away = point - drop.xy;
    float r = length(away) + 0.0001;
    float beat = pulsation(k);
    float front = 0.62 * beat / k * age; // A group of waves is slower than the waves it is made of.
    float offset = (r - front) / (0.10 + 0.16 * age);
    float size = 0.050 * drop.w * exp(-offset * offset - 1.3 * age);
    float phase = k * r - beat * age;
    surface.height += size * cos(phase);
    surface.slope -= away / r * size * k * sin(phase);
    surface.curvature -= size * k * k * cos(phase);
}

Surface surfaceAt(vec2 point)
{
    Surface surface = Surface(0.0, vec2(0.0), 0.0);
    for (int i = 0; i < 3; i++) {
        vec2 source = STREAMS[i].xy;
        float power = 0.011 + 0.070 * STREAMS[i].z;
        float k = 13.0 + 5.0 * float(i);
        addRipples(surface, point, source, k, power);
        addRipples(surface, point, source, k * 1.37, power * 0.55);
        // The wall sends the waves back, as if they came from a mirrored stream outside of the basin.
        addRipples(surface, point, source * (RADIUS * RADIUS / dot(source, source)), k, power * 5.0);
    }
    addBreeze(surface, point, vec2(0.93, 0.37), 4.7, 0.0060);
    addBreeze(surface, point, vec2(0.42, 0.91), 7.9, 0.0040);
    addBreeze(surface, point, vec2(-0.77, 0.64), 12.1, 0.0022);
    for (int i = 0; i < 4; i++) {
        if (drops[i].w > 0.0) {
            addSplash(surface, point, drops[i]);
        }
    }
    return surface;
}

// Seconds needed to fall from the spout down to this height.
float fallTime(float height)
{
    return sqrt(2.0 * max(SPOUT - height, 0.0) / GRAVITY);
}
