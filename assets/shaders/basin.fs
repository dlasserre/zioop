// Water of the fountain. fragTexCoord: position in the basin, in cells.
uniform sampler2D texture0; // Mosaic at the bottom of the large basin.
uniform vec4 basin;         // Radius, depth, half width of the stone in the middle, size of the lobes.
uniform int number;         // 0: large basin, 1: bowl, 2: small bowl at the top.
uniform vec2 turn;          // Sine and cosine of the angle of the fountain.

const float PI = 3.14159265;

vec2 toLocal(vec2 p)
{
    return vec2(p.x * turn.y - p.y * turn.x, p.x * turn.x + p.y * turn.y);
}

// Distance to the nearest of "count" streams falling in a circle, and the number of this stream.
vec2 stream(vec2 p, float count, float radius)
{
    float slice = 2.0 * PI / count;
    float index = round(atan(p.y, p.x) / slice);
    vec2 at = radius * vec2(cos(index * slice), sin(index * slice));
    return vec2(length(p - at), mod(index + count, count));
}

float ring(vec2 hit, float strength, float reach)
{
    float ragged = hit.x + 0.004 * noise(vec2(hit.x * 60.0, time * 2.0 + hit.y * 7.0));
    return strength * sin(ragged * 190.0 - time * 15.0 + hit.y * 2.4) * exp(-hit.x * 16.0) * smoothstep(reach, reach * 0.55, hit.x);
}

float heightAt(vec2 p)
{
    float h = noise(p * 22.0 + vec2(0.9, 0.4) * time) * 0.0042 + noise(p * 47.0 + vec2(-1.1, 1.3) * time) * 0.0016;
    if (number == 0) {
        h += ring(stream(p, 8.0, 0.257), 0.0020, 0.100) + ring(stream(p, 4.0, 0.194), 0.0024, 0.135);
    } else if (number == 1) {
        h += ring(stream(p, 8.0, 0.143), 0.0014, 0.055);
    } else {
        h += 0.0010 * sin((length(p) - 0.063) * 210.0 - time * 15.0);
    }
    return h;
}

float caustics(vec2 p)
{
    vec2 q = p * 19.0;
    float a = abs(noise(q + vec2(0.7, 0.3) * time) - noise(q * 1.13 + 5.0 - vec2(0.4, 0.8) * time));
    float b = abs(noise(q * 1.9 + 11.0 - 0.8 * time) - noise(q * 2.1 + 17.0 + vec2(0.9, -0.5) * time));
    return pow(1.0 - min(a * 1.7, 1.0), 6.0) * 1.1 + pow(1.0 - min(b * 1.7, 1.0), 6.0) * 0.6;
}

vec3 stoneAt(vec2 along, float moss)
{
    float grain = cloud(along * 26.0) * 0.6 + cloud(along * 90.0 + 3.0) * 0.4;
    vec3 stone = mix(vec3(0.105, 0.095, 0.075), vec3(0.32, 0.29, 0.23), grain);
    return mix(stone, vec3(0.045, 0.075, 0.018), clamp(moss * smoothstep(0.35, 0.65, cloud(along * 12.0 + 9.0)), 0.0, 1.0));
}

void main()
{
    vec2 p = fragTexCoord;
    float r = length(p);
    vec3 toEye = viewPos - fragPosition;
    float distance = length(toEye);
    vec3 view = toEye / distance;

    // The ripples flatten out far away, where they would only flicker.
    float e = 0.0016 + distance * 0.00035;
    float h = heightAt(p);
    vec2 slope = vec2(heightAt(p + vec2(e, 0.0)) - h, heightAt(p + vec2(0.0, e)) - h) / e;
    slope *= mix(1.0, 0.35, smoothstep(5.0, 18.0, distance));
    vec3 normal = normalize(vec3(-slope.x, 1.0, -slope.y));

    vec3 eye = vec3(toLocal(view.xz), view.y).xzy;
    vec3 sun = vec3(toLocal(keyDirection.xz), keyDirection.y).xzy;

    // Follows the look under the water, to the bottom, the edge or the stone in the middle.
    vec3 ray = refract(-eye, normal, 0.75);
    ray.y = min(ray.y, -0.05);
    float reach = basin.y / -ray.y;
    float edge = basin.x * (1.0 + basin.w * cos(8.0 * atan(p.y, p.x)));
    float a = dot(ray.xz, ray.xz), b = dot(p, ray.xz), c = r * r - edge * edge;
    float wall = (-b + sqrt(max(b * b - a * c, 0.0))) / max(a, 0.0001);
    float middle = 1000.0; // The stone in the middle: square in the large basin, round in the bowls.
    vec2 inverse = 1.0 / (ray.xz + vec2(equal(ray.xz, vec2(0.0))) * 0.0001);
    vec2 t1 = (-basin.z - p) * inverse, t2 = (basin.z - p) * inverse;
    float enter = max(min(t1.x, t2.x), min(t1.y, t2.y)), leave = min(max(t1.x, t2.x), max(t1.y, t2.y));
    float hidden = b * b - a * (r * r - basin.z * basin.z);
    if (number == 0 && enter < leave && enter > 0.0) {
        middle = enter;
    } else if (number > 0 && hidden > 0.0 && b < 0.0) {
        middle = max((-b - sqrt(hidden)) / max(a, 0.0001), 0.0);
    }
    float path = min(reach, min(wall, middle));
    vec3 hit = vec3(p.x, 0.0, p.y) + ray * path;

    float lit = visibility();
    float day = clamp(sun.y * 1.5 + 0.2, 0.0, 1.0);
    float night = 1.0 - smoothstep(0.08, 0.30, skyAmbient.g);
    vec3 above = lamps(vec3(0.0, 1.0, 0.0));
    float open = number == 0 ? mix(0.50, 1.0, smoothstep(0.08, 0.29, length(hit.xz))) : 0.95;
    vec3 light = (skyAmbient * 1.05 + groundAmbient * 0.25) * open + above * 0.9;
    vec3 rays = keyColor * day * lit * (0.42 + (number == 0 ? 0.70 : 0.30) * caustics(hit.xz - sun.xz * hit.y));

    vec3 color;
    if (path == reach) {
        if (number == 0) {
            vec2 uv = hit.xz / 0.610 + 0.5;
            color = toLinear(textureGrad(texture0, uv, dFdx(p) / 0.610, dFdy(p) / 0.610).rgb) * 1.15;
            // A veil of dust and algae gathers against the stone.
            float dust = smoothstep(0.245, 0.30, length(hit.xz)) + smoothstep(basin.z + 0.035, basin.z, max(abs(hit.x), abs(hit.z)));
            color = mix(color, vec3(0.10, 0.105, 0.045), clamp(dust * 0.6 * cloud(hit.xz * 30.0) * 1.5, 0.0, 0.8));
        } else {
            color = stoneAt(hit.xz * 1.3 + float(number) * 5.0, 1.0);
        }
        color *= light + rays;
    } else {
        bool side = path == wall;
        vec2 along = side ? vec2(atan(hit.z, hit.x) * basin.x, hit.y) : vec2(hit.x + hit.z, hit.y);
        color = stoneAt(along + (side ? 0.0 : 3.0), 0.9 - hit.y * 2.0) * (light * 0.75 + rays * 0.45);
        color *= mix(0.55, 1.0, smoothstep(-basin.y, -basin.y + 0.05, hit.y));
    }

    // The deeper, the greener.
    float travel = path + (number == 0 ? basin.y : 0.0) * 0.6;
    vec3 kept = exp(-travel * vec3(4.4, 1.7, 1.5));
    vec3 body = vec3(0.020, 0.105, 0.110) * (skyAmbient * 1.6 + keyColor * 0.5 * day * mix(0.5, 1.0, lit) + above * 0.5);
    color = color * kept + body * (1.0 - kept.r);
    color += vec3(0.010, 0.085, 0.090) * night * (number == 0 ? 1.0 : 0.6) * (0.7 + 0.5 * caustics(hit.xz));

    // What is reflected: the sky, or the stone above the large basin.
    vec3 bounce = reflect(-eye, normal);
    bounce.y = max(abs(bounce.y), 0.02);
    vec3 sky = mix(fogColor * 0.9 + skyAmbient * 0.25, skyAmbient * 1.6, smoothstep(0.0, 0.7, bounce.y));
    if (number < 2) {
        float level = number == 0 ? 0.30 : 0.16, bowl = number == 0 ? 0.212 : 0.107;
        float mirrored = smoothstep(bowl + 0.012, bowl - 0.012, length(p + bounce.xz * level / bounce.y));
        float closest = -dot(p, bounce.xz) / max(dot(bounce.xz, bounce.xz), 0.0001);
        float pillar = step(0.0, closest) * smoothstep(basin.z + 0.01, basin.z - 0.015, length(p + bounce.xz * closest))
                     * step(bounce.y * closest, level);
        vec3 shade = vec3(0.13, 0.115, 0.085) * (skyAmbient * 0.8 + groundAmbient * 0.6 + keyColor * 0.18 * day + above * 0.8);
        sky = mix(sky, shade, max(mirrored, pillar));
    }
    float facing = max(dot(normal, eye), 0.0);
    float mirror = 0.02 + 0.98 * pow(1.0 - facing, 5.0);
    color = mix(color, sky, mirror);

    // Sparkles of the sun, and of the torches.
    float glint = max(dot(normal, normalize(sun + eye)), 0.0);
    color += keyColor * lit * (pow(glint, 380.0) * 3.0 + pow(glint, 60.0) * 0.04);
    for (int i = 0; i < min(pointCount, MAX_POINT_LIGHTS); i++) {
        vec3 toLight = pointPosition[i] - fragPosition;
        float away = length(toLight);
        float fade = clamp(1.0 - away / (pointRadius[i] * 2.0), 0.0, 1.0);
        vec3 lamp = vec3(toLocal(toLight.xz), toLight.y).xzy / away;
        color += pointColor[i] * fade * fade * pow(max(dot(normal, normalize(lamp + eye)), 0.0), 220.0) * 0.7;
    }

    // White water where the streams fall, and a few bubbles drifting away.
    float bubbles = noise(p * 260.0 + time * 1.5) * 0.5 + noise(p * 520.0 - time * 2.0) * 0.5;
    float foam = 0.0;
    if (number == 0) {
        vec2 far = stream(p, 8.0, 0.257), near = stream(p, 4.0, 0.194);
        foam = max(smoothstep(0.036, 0.004, far.x + 0.022 * bubbles), smoothstep(0.044, 0.005, near.x + 0.024 * bubbles));
        float drift = cloud(p * 34.0 - normalize(p + 0.0001) * time * 0.5);
        foam = max(foam, 0.40 * smoothstep(0.66, 0.82, drift + 0.22 * smoothstep(0.075, 0.015, min(far.x, near.x)) * bubbles));
    } else if (number == 1) {
        foam = smoothstep(0.022, 0.003, stream(p, 8.0, 0.143).x + 0.014 * bubbles);
    } else {
        foam = 0.7 * smoothstep(0.012, 0.002, abs(r - 0.063) + 0.010 * bubbles);
    }
    // A thin line of light where the water touches the stone.
    foam = max(foam, 0.22 * smoothstep(0.006, 0.0, edge - r) * smoothstep(0.35, 0.65, cloud(p * 40.0 + time * 0.2)));
    vec3 white = vec3(0.72, 0.81, 0.83) * (0.65 + 0.5 * bubbles) * (skyAmbient * 1.1 + above + keyColor * 0.5 * day * lit);
    color = mix(color, white, clamp(foam, 0.0, 1.0) * 0.9);

    finalColor = finish(color, 1.0);
}
