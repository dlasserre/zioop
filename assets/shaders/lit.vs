#version 330

in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform float sway; // 0: still, 1: moves in the wind like the grass.
uniform float time;
uniform vec4 flap; // Only for wings: angle of the shoulder, curve of the outer part, where it begins, height of the shoulder.
uniform vec3 swim; // Only for a fish: phase and width of its stroke, bend of its turn.

out vec3 fragPosition;
out vec2 fragTexCoord;
out vec4 fragColor;
out vec3 fragNormal;

const vec2 WIND = vec2(0.93, 0.37);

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

// Same gusts as in grass.vs.
vec3 windOffset(vec3 position)
{
    vec3 origin = matModel[3].xyz;
    float gust = smoothstep(0.35, 0.8, noise(origin.xz * 0.28 - WIND * time * 0.55 + 100.0));
    float breeze = noise(origin.xz * 1.1 - WIND * time * 1.3 + 200.0);
    float strength = 0.10 + 0.55 * gust + 0.20 * breeze;
    strength += sin(time * 3.4 + dot(origin.xz, vec2(7.0, 11.0))) * (0.03 + 0.10 * strength);

    float height = max(position.y - origin.y, 0.0);
    float lift = height * smoothstep(0.0, 0.18, height) * sway;
    return vec3(WIND.x * strength, -0.3 * strength * strength, WIND.y * strength) * lift * 0.8;
}

// Bends a fish around its spine, the z axis: the stroke grows from the shoulders to the tail.
void swimBody(inout vec3 position, inout vec3 normal)
{
    float paddle = max(abs(position.x) - 0.3, 0.0) * step(0.0, position.z);
    position.y += paddle * 0.45 * sin(swim.x * 0.5 + position.z * 3.0);

    float back = max(1.1 - position.z, 0.0);
    float wave = swim.x - back * 1.7;
    float aside = swim.y * (0.4 + back * back) * sin(wave) + swim.z * back * back;
    float slope = 2.0 * back * (swim.y * sin(wave) + swim.z) - 1.7 * swim.y * (0.4 + back * back) * cos(wave);

    // Each slice of the body stays square to the spine.
    vec2 across = normalize(vec2(1.0, slope));
    position.xz = vec2(aside, position.z) + position.x * across;
    normal.xz = normal.x * across + normal.z * vec2(-across.y, across.x);
}

// Opens or closes two wings along the x axis. The outer part bends like an arc.
void flapWings(inout vec3 position, inout vec3 normal)
{
    float side = position.x < 0.0 ? -1.0 : 1.0;
    float inner = min(abs(position.x), flap.z);
    float bend = flap.y * (abs(position.x) - inner);
    vec2 wing = vec2(inner, position.y - flap.w);
    if (abs(bend) > 0.0001) {
        wing = vec2(inner + sin(bend) / flap.y, (1.0 - cos(bend)) / flap.y) + wing.y * vec2(-sin(bend), cos(bend));
    } else {
        wing.x = abs(position.x);
    }
    float shoulder = flap.x, turn = flap.x + bend;
    position.x = side * (wing.x * cos(shoulder) - wing.y * sin(shoulder));
    position.y = flap.w + wing.x * sin(shoulder) + wing.y * cos(shoulder);
    normal.xy = vec2(normal.x * cos(turn) - side * normal.y * sin(turn), side * normal.x * sin(turn) + normal.y * cos(turn));
}

void main()
{
    vec3 position = vertexPosition;
    vec3 normal = vertexNormal;
    if (swim.y > 0.0) {
        swimBody(position, normal);
    }
    if (flap.z > 0.0) {
        flapWings(position, normal);
    }
    fragPosition = vec3(matModel * vec4(position, 1.0));
    vec3 offset = sway > 0.0 ? windOffset(fragPosition) : vec3(0.0);
    fragTexCoord = vertexTexCoord;
    fragColor = vertexColor;
    fragNormal = normalize(vec3(matNormal * vec4(normal, 0.0)));
    gl_Position = mvp * vec4(position, 1.0);
    if (sway > 0.0) {
        fragPosition += offset;
        gl_Position = mvp * vec4(position + inverse(mat3(matModel)) * offset, 1.0);
    }
}
