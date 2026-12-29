// Surface of the pond. fragTexCoord: depth of the water, distance to the shore.
uniform sampler2D texture0; // The picture drawn before the water.
uniform vec4 frame;         // Foot of the cliff, then sine and cosine of its angle.
uniform vec3 impacts[2];    // Where the fall hits the water, and its strength.

vec2 toLocal(vec2 p)
{
    p -= frame.xy;
    return vec2(p.x * frame.w - p.y * frame.z, p.x * frame.z + p.y * frame.w);
}

float heightAt(vec2 p, float calm)
{
    // A light breeze: noise sliding in three directions never repeats itself.
    float h = noise(p * 3.1 + vec2(0.55, 0.21) * time) * 0.030
            + noise(p * 6.7 + vec2(-0.62, 0.70) * time) * 0.012
            + noise(p * 15.0 + vec2(0.9, -1.3) * time) * 0.0026;
    h *= 0.55 + 0.75 * noise(p * 0.8 - 0.12 * time);
    for (int i = 0; i < 2; i++) {
        float r = length(p - impacts[i].xy);
        float ragged = r + 0.05 * noise(p * 5.0 + time);
        h += impacts[i].z * sin(ragged * 24.0 - time * 8.0) * 0.011 * exp(-r * 1.25) * smoothstep(0.10, 0.45, r);
        h += impacts[i].z * noise(p * 16.0 - time * 3.0) * 0.030 * exp(-r * 3.0);
    }
    return h * calm;
}

void main()
{
    float depth = fragTexCoord.x;
    float shore = fragTexCoord.y;
    if (depth < -0.02) {
        discard;
    }
    vec2 p = toLocal(fragPosition.xz);
    vec3 toEye = viewPos - fragPosition;
    float distance = length(toEye);
    vec3 view = toEye / distance;

    // The waves flatten out far away, where they would only flicker.
    float calm = smoothstep(-0.02, 0.25, shore) * 0.75 + 0.25;
    float e = 0.012 + distance * 0.0012;
    float h = heightAt(p, calm);
    vec2 slope = vec2(heightAt(p + vec2(e, 0.0), calm) - h, heightAt(p + vec2(0.0, e), calm) - h) / e;
    vec2 world = vec2(slope.x * frame.w + slope.y * frame.z, -slope.x * frame.z + slope.y * frame.w);
    vec3 normal = normalize(vec3(-world.x, 1.0, -world.y));

    // What lies below, shifted by the waves.
    vec2 screen = vec2(textureSize(texture0, 0));
    vec2 uv = gl_FragCoord.xy / screen;
    vec2 bend = normal.xz * clamp(depth, 0.0, 0.5) * 0.20 / distance;
    vec3 below = untone(texture(texture0, clamp(uv + vec2(bend.x, -bend.y), 0.001, 0.999)).rgb);

    float lit = visibility();
    float day = clamp(keyDirection.y * 1.5 + 0.2, 0.0, 1.0);
    vec3 light = skyAmbient * 1.1 + keyColor * 0.30 * day * lit + lamps(vec3(0.0, 1.0, 0.0));

    // What is reflected: the sky, or the cliff and its waterfall.
    vec3 bounce = reflect(-view, normal);
    bounce.y = abs(bounce.y);
    vec3 sky = mix(fogColor * 0.9 + skyAmbient * 0.25, skyAmbient * 1.6, smoothstep(0.0, 0.7, bounce.y));
    vec2 direction = vec2(bounce.x * frame.w - bounce.z * frame.z, bounce.x * frame.z + bounce.z * frame.w);
    if (direction.y < -0.02) {
        float reach = (p.y + 0.1) / -direction.y;
        vec2 wall = vec2(p.x + direction.x * reach, bounce.y * reach);
        float ragged = cloud(vec2(wall.x * 1.6, wall.y * 1.4) + 4.0);
        float cliff = smoothstep(2.75, 2.45, wall.y + (ragged - 0.5) * 0.6) * smoothstep(3.1, 2.6, abs(wall.x));
        vec3 stone = mix(vec3(0.115, 0.100, 0.078), vec3(0.055, 0.080, 0.020), smoothstep(0.45, 0.65, ragged)) * (skyAmbient + keyColor * 0.16);
        float fall = smoothstep(0.32, 0.12, abs(wall.x + 0.04)) * smoothstep(2.2, 1.9, wall.y);
        stone = mix(stone, vec3(0.62, 0.72, 0.76) * light, fall * 0.8);
        sky = mix(sky, stone, cliff);
    }
    float facing = max(dot(normal, view), 0.0);
    float mirror = 0.02 + 0.98 * pow(1.0 - facing, 5.0);
    mirror *= smoothstep(-0.01, 0.07, depth);
    vec3 color = mix(below, sky, mirror);

    // Sparkles of the sun, and of the torches.
    vec3 halfway = normalize(keyDirection + view);
    color += keyColor * lit * (pow(max(dot(normal, halfway), 0.0), 420.0) * 3.0 + pow(max(dot(normal, halfway), 0.0), 60.0) * 0.03);
    for (int i = 0; i < min(pointCount, MAX_POINT_LIGHTS); i++) {
        vec3 toLight = pointPosition[i] - fragPosition;
        float away = length(toLight);
        float fade = clamp(1.0 - away / (pointRadius[i] * 2.0), 0.0, 1.0);
        color += pointColor[i] * fade * fade * pow(max(dot(normal, normalize(toLight / away + view)), 0.0), 220.0) * 0.8;
    }

    // Foam: white water around the falls, carried outward and torn into threads.
    float foam = 0.0;
    for (int i = 0; i < 2; i++) {
        vec2 q = p - impacts[i].xy;
        float r = length(q * vec2(0.80, 1.0));
        float reach = 0.36 + 0.56 * impacts[i].z;
        vec2 out_ = q / max(r, 0.001);
        float turn = fract(time * 0.45), other = fract(turn + 0.5);
        vec2 wander = vec2(noise(q * 3.0 + time * 0.3), noise(q * 3.0 + 9.0 - time * 0.3)) * 0.35;
        float first = cloud((q - out_ * turn * 0.40 + wander) * 9.0);
        float second = cloud((q - out_ * other * 0.40 + wander) * 9.0 + 31.0);
        float threads = mix(first, second, abs(2.0 * turn - 1.0));
        float amount = 1.0 - r / reach;
        foam = max(foam, smoothstep(0.50, 0.74, threads + amount * 0.44 - 0.10) * smoothstep(0.0, 0.25, amount));
        foam = max(foam, smoothstep(0.24, 0.04, r / max(impacts[i].z + 0.2, 0.3)) * (0.55 + 0.6 * threads));
    }
    // A thin line that comes and goes along the shore.
    float line = shore - 0.018 - 0.014 * sin(time * 0.9 + cloud(p * 2.0) * 9.0);
    foam = max(foam, 0.28 * smoothstep(0.016, 0.0, abs(line)) * smoothstep(0.40, 0.65, cloud(p * 11.0 + time * 0.1)));
    // Bubbles: the foam is never flat.
    float bubbles = noise(p * 38.0 - time * 0.8) * 0.5 + noise(p * 85.0 + time) * 0.5;
    vec3 white = vec3(0.70, 0.79, 0.81) * (0.60 + 0.55 * bubbles) * (light + keyColor * 0.22 * day * lit);
    color = mix(color, white, clamp(foam, 0.0, 1.0) * 0.92);

    // The fog is already in the picture seen through the water: only what the surface adds is veiled.
    finalColor = finish(color, 1.0);
}
