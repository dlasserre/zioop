// Put after marks.glsl by the program.
#define MAX_POINT_LIGHTS 64

in vec3 fragPosition;
in vec2 fragTexCoord;
in vec4 fragColor;
in vec3 fragNormal;

uniform sampler2D texture0;
uniform vec4 colDiffuse;

uniform vec3 viewPos;
uniform vec3 keyDirection;
uniform vec3 keyColor;
uniform vec3 skyAmbient;
uniform vec3 groundAmbient;
uniform vec3 fogColor;
uniform float fogDensity;
uniform float matte; // No shiny highlight: 1 for the ground, 2 for the leaves.
uniform float emissive;
uniform vec3 glow;
uniform vec2 waterHighlight; // World height of the band and its inverse half-width.

uniform vec4 pond; // Middle (x and z), level (y) and radius of the water. No radius: no pond.
uniform float pondTime;

uniform mat4 lightVP;
uniform sampler2D shadowMap;
uniform int shadowMapResolution;
uniform float shadowStrength;

uniform int pointCount;
uniform vec3 pointPosition[MAX_POINT_LIGHTS];
uniform vec3 pointColor[MAX_POINT_LIGHTS];
uniform float pointRadius[MAX_POINT_LIGHTS];

out vec4 finalColor;

// Leaves are cut out of a photo: keep them full when far away, and their edges sharp when close.
float cutout(float alpha)
{
    vec2 texels = fwidth(fragTexCoord * vec2(textureSize(texture0, 0)));
    float level = max(0.0, log2(max(max(texels.x, texels.y), 0.0001)));
    float scaled = alpha * (1.0 + level * 0.14);
    return clamp((scaled - 0.5) / max(fwidth(scaled), 0.0001) + 0.5, 0.0, 1.0);
}

vec3 toLinear(vec3 color)
{
    return pow(color, vec3(2.2));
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

float visibility(vec3 normal, float ndl)
{
    vec3 offsetPosition = fragPosition + normal * 0.02;
    vec4 lightSpace = lightVP * vec4(offsetPosition, 1.0);
    vec3 coords = lightSpace.xyz / lightSpace.w * 0.5 + 0.5;

    if (coords.x <= 0.0 || coords.x >= 1.0 || coords.y <= 0.0 || coords.y >= 1.0 || coords.z >= 1.0) {
        return 1.0;
    }

    float bias = max(0.0025 * (1.0 - ndl), 0.0006);
    vec2 texel = vec2(1.0 / float(shadowMapResolution));
    float lit = 0.0;

    for (int x = -2; x <= 2; x++) {
        for (int y = -2; y <= 2; y++) {
            float depth = texture(shadowMap, coords.xy + texel * vec2(x, y)).r;
            lit += coords.z - bias > depth ? 0.0 : 1.0;
        }
    }

    return mix(1.0, lit / 25.0, shadowStrength);
}

// Bright net drawn on the bed by the waves of the surface.
float caustics(vec2 p)
{
    vec2 q = p * 5.2;
    for (int i = 1; i <= 3; i++) {
        float n = float(i);
        q += 0.62 * vec2(sin(q.y * 1.15 + pondTime * (0.8 + 0.17 * n) + n), cos(q.x * 1.05 - pondTime * (0.7 + 0.13 * n) + n * 1.7));
    }
    vec2 web = abs(sin(q));
    return exp(-min(web.x, web.y) * 7.0);
}

// Water between the eye and a point of the bed: red light goes first, and the blue-green of the depth takes over.
vec3 underWater(vec3 color, vec3 albedo, float sun, vec3 view)
{
    float depth = pond.y - fragPosition.y;
    float inside = smoothstep(pond.w, pond.w - 0.05, distance(fragPosition.xz, pond.xz));
    if (depth <= 0.0 || inside <= 0.0) {
        return color;
    }
    float day = max(keyDirection.y, 0.0);
    color += albedo * keyColor * sun * day * (caustics(fragPosition.xz + keyDirection.xz * depth * 0.5) - 0.16)
             * smoothstep(0.0, 0.12, depth) * exp(-depth * 0.8) * 0.60;
    float path = depth * (0.6 + 1.0 / max(view.y, 0.45));
    vec3 deep = vec3(0.016, 0.115, 0.110) * (skyAmbient * 1.2 + keyColor * (0.10 + 0.30 * day * sun));
    vec3 water = mix(deep, color, exp(-path * vec3(0.95, 0.25, 0.30)));
    return mix(color, water, inside);
}

void main()
{
    vec4 texel = texture(texture0, fragTexCoord);
    float cut = cutout(texel.a);
    if (cut < 0.5) {
        discard;
    }
    vec4 base = vec4(texel.rgb, 1.0) * colDiffuse * fragColor;
    if (base.a < 0.02) {
        discard;
    }

    vec3 albedo = toLinear(base.rgb);
    if (pond.w > 0.0 && distance(fragPosition.xz, pond.xz) < pond.w) {
        float above = fragPosition.y - pond.y;
        albedo *= mix(mix(0.95, 0.58, smoothstep(-0.16, 0.0, above)), 1.0, smoothstep(0.012, 0.055, above)); // Wet ground is darker.
    }
    // The marks are only for the ground.
    bool ground = matte > 0.5 && matte < 1.5 && fragNormal.y > 0.5;
    vec3 mark = ground ? markAt(fragPosition) : vec3(0.0);
    vec4 trail = ground ? trailAt(fragPosition.xz) : vec4(0.0);
    vec3 normal = normalize(fragNormal);
    float photo = 1.0;
    vec2 plate = vec2(0.0); // Piece of burnt ground.
    if (trail.r + trail.g + trail.b > 0.0) {
        if (trail.r > 0.0) {
            plate = piecesAt(fragPosition.xz * 11.0, 0.0);
        }
        mark = max(mark, stepMark(fragPosition.xz, trail, plate));
        // The small light and dark points of the photo of the ground, without its color.
        const vec3 GREY = vec3(0.33);
        photo = dot(toLinear(texture(texture0, fragTexCoord * 1.7).rgb), GREY) / max(dot(toLinear(textureLod(texture0, fragTexCoord, 7.0).rgb), GREY), 0.01);
        photo = clamp(photo, 0.3, 2.2);
    }
    if (trail.g > 0.0) {
        const float STEP = 0.006;
        float height = ploughedAt(fragPosition.xz, trail.g);
        float right = ploughedAt(fragPosition.xz + vec2(STEP, 0.0), trailAt(fragPosition.xz + vec2(STEP, 0.0)).g);
        float front = ploughedAt(fragPosition.xz + vec2(0.0, STEP), trailAt(fragPosition.xz + vec2(0.0, STEP)).g);
        float earth = dugAt(fragPosition.xz, trail.g);
        normal = normalize(normal - vec3(right - height, 0.0, front - height) / STEP * 0.055 * earth);
        // Dark and wet at the bottom of the furrows, dry on top.
        albedo = mix(albedo, EARTH * (0.15 + 1.9 * height * height) * photo, earth);
    }
    albedo *= 1.0 - 0.88 * mark.x;
    if (trail.r > 0.0) {
        // Black pieces, each one with its own tone and slope, and some grey ash on top.
        float top = smoothstep(0.02, 0.16, plate.x);
        float ash = smoothstep(0.50, 0.72, soil(fragPosition.xz * 13.0 + 3.0)) * photo;
        vec3 coal = mix(vec3(0.012, 0.010, 0.009), vec3(0.052, 0.049, 0.046), ash) * (0.5 + plate.y) * photo * (0.25 + 0.75 * top);
        albedo = mix(albedo, coal, mark.x);
        normal = normalize(normal + 0.7 * mark.x * vec3(plate.y - 0.5, 0.0, fract(plate.y * 7.0) - 0.5));
    }
    if (!gl_FrontFacing) {
        normal = -normal;
    }
    vec3 view = normalize(viewPos - fragPosition);

    float ndl = max(dot(normal, keyDirection), 0.0);
    float shadow = visibility(normal, ndl);

    vec3 ambient = mix(groundAmbient, skyAmbient, normal.y * 0.5 + 0.5);
    vec3 diffuse = keyColor * ndl * shadow;

    vec3 halfway = normalize(keyDirection + view);
    float specular = pow(max(dot(normal, halfway), 0.0), 48.0) * 0.12 * ndl * shadow * max(1.0 - matte, 0.0);

    vec3 local = vec3(0.0);
    for (int i = 0; i < MAX_POINT_LIGHTS; i++) {
        if (i >= pointCount) {
            break;
        }
        vec3 toLight = pointPosition[i] - fragPosition;
        float distance = length(toLight);
        float attenuation = clamp(1.0 - distance / pointRadius[i], 0.0, 1.0);
        attenuation *= attenuation;
        float wrap = max(dot(normal, toLight / max(distance, 0.0001)) * 0.7 + 0.3, 0.0);
        local += pointColor[i] * attenuation * wrap;
    }

    float rim = pow(1.0 - max(dot(normal, view), 0.0), 3.0) * 0.35;

    vec3 color = albedo * (diffuse + ambient + local)
               + keyColor * specular
               + rim * skyAmbient * albedo
               + albedo * emissive * 4.0
               + glow * (pow(1.0 - max(dot(normal, view), 0.0), 2.0) * 1.6 + 0.08);

    if (waterHighlight.y > 0.0) {
        float d = abs(fragPosition.y - waterHighlight.x) * waterHighlight.y;
        float band = 1.0 - smoothstep(0.0, 1.0, d);
        color += vec3(0.14, 0.68, 1.25) * band;
    }

    if (pond.w > 0.0) {
        color = underWater(color, albedo, shadow, view);
    }

    color += MARK_EMBER * mark.y + MARK_STORM * mark.z;

    // Shining roots in the ground, and in the low plants.
    if (matte > 0.5 && fragNormal.y > 0.2) {
        vec2 magic = magicAt(fragPosition.xz, trail) * vec2(1.0, smoothstep(0.35, 0.15, fragPosition.y));
        float root = 1.0 - smoothstep(0.0, 0.10, abs(markNoise(fragPosition.xz * 13.0) - 0.5));
        vec3 tone = mix(MAGIC_BLUE, MAGIC_VIOLET, smoothstep(0.55, 0.80, markNoise(fragPosition.xz * 2.6 + 40.0)));
        color *= 1.0 - 0.7 * min(magic.x, 1.0); // In the sun, the light must hide the color of the ground.
        color += tone * (magic.x * (0.20 + 0.80 * root) + magic.y * 0.09 * root);
    }

    float distanceToEye = length(viewPos - fragPosition);
    float fog = 1.0 - exp(-pow(distanceToEye * fogDensity, 2.0));
    color = mix(color, fogColor, clamp(fog, 0.0, 1.0));

    color = tonemap(color * 1.1);
    finalColor = vec4(pow(color, vec3(1.0 / 2.2)), base.a);
}
