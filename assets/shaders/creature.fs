in vec4 fragTangent;
in vec3 fragRest;
in float fragFlight;
in vec3 fragPiece;
flat in vec3 cornerPiece;

uniform sampler2D texture0;
uniform sampler2D texture2;
uniform sampler2D texture3;
uniform vec4 colDiffuse;
uniform vec3 glow;
uniform float ember;
uniform float metal;
uniform float glass;
uniform vec3 edgeColor;

const float PI = 3.14159265;

vec3 shine(vec3 normal, vec3 view, vec3 light, float roughness, vec3 mirror)
{
    vec3 halfway = normalize(light + view);
    float a = roughness * roughness;
    float a2 = a * a;
    float nh = max(dot(normal, halfway), 0.0);
    float nl = max(dot(normal, light), 0.0);
    float nv = max(dot(normal, view), 0.001);
    float d = nh * nh * (a2 - 1.0) + 1.0;
    float k = (roughness + 1.0) * (roughness + 1.0) / 8.0;
    float visible = 1.0 / (4.0 * (nl * (1.0 - k) + k) * (nv * (1.0 - k) + k));
    vec3 fresnel = mirror + (1.0 - mirror) * pow(1.0 - max(dot(halfway, view), 0.0), 5.0);
    return min(a2 / (PI * d * d), 60.0) * visible * fresnel * nl;
}

vec3 melt(vec3 color)
{
    if (shards > 0.5) {
        float open = smoothstep(0.0, 0.18, 1.0 - presence);
        float crack = 1.0 - smoothstep(0.02, 0.05 + 0.13 * open, findShard(fragRest).border);
        color += edgeColor * (crack * crack * 5.0 * open + 0.25 * open);
        return mix(color, edgeColor * 3.0 + 0.6, smoothstep(0.05, 0.75, fragFlight));
    }
    float margin = burnMargin(fragRest) / BURN_EDGE;
    float hot = 1.0 - smoothstep(0.0, 0.75, margin);
    color *= mix(0.05, 1.0, smoothstep(0.35, 2.0, margin));
    return color + edgeColor * hot * 5.0 + vec3(3.0, 2.6, 2.0) * hot * hot * hot;
}

void main()
{
    if (presence < 1.0) {
        if (isGone(fragRest, fragFlight, fragPiece - cornerPiece)) {
            discard;
        }
        if (!gl_FrontFacing && glass < 0.5) {
            finalColor = finish(edgeColor * (0.5 + 0.9 * meltNoise(fragRest * 14.0 / restHeight + 20.0)), 1.0);
            return;
        }
    }

    vec3 albedo = toLinear(texture(texture0, fragTexCoord).rgb * colDiffuse.rgb);
    vec3 data = texture(texture3, fragTexCoord).rgb;
    vec3 relief = texture(texture2, fragTexCoord).rgb * 2.0 - 1.0;

    vec3 up = normalize(fragNormal) * (glass > 0.5 && !gl_FrontFacing ? -1.0 : 1.0);
    vec3 along = normalize(fragTangent.xyz - up * dot(up, fragTangent.xyz));
    vec3 across = cross(up, along) * fragTangent.w;
    vec3 normal = normalize(along * relief.x + across * relief.y + up * relief.z);
    vec3 view = normalize(viewPos - fragPosition);

    vec3 change = fwidth(normal);
    Skin skin;
    skin.albedo = albedo;
    skin.normal = normal;
    skin.roughness = clamp(sqrt(data.g * data.g + min(dot(change, change) * 0.25, 0.18)), 0.06, 1.0);
    skin.open = glass > 0.5 ? 1.0 : data.r;
    skin.metallic = metal * (1.0 - smoothstep(0.0, 0.2, data.b));
    skin.light = vec3(0.0);
    paintWounds(skin, fragRest, fragPosition, metal);
    albedo = skin.albedo;
    normal = skin.normal;
    float roughness = skin.roughness;
    float open = skin.open;
    float metallic = skin.metallic;
    vec3 mirror = mix(vec3(0.04), albedo, metallic);

    float facing = dot(up, keyDirection);
    float shadow = visibility() * smoothstep(-0.05, 0.15, facing);
    float sun = max(dot(normal, keyDirection), 0.0) * shadow;
    vec3 soft = vec3(0.10, 0.030, 0.015) * smoothstep(-0.30, 0.10, facing) * (1.0 - smoothstep(0.10, 0.55, facing));

    vec3 ambient = mix(groundAmbient, skyAmbient, normal.y * 0.5 + 0.5) * open;
    vec3 color = albedo * (1.0 - 0.55 * metallic) * (keyColor * (sun + soft * mix(1.0, visibility(), 0.6)) + ambient + lamps(normal) * mix(0.5, 1.0, open));

    color += keyColor * shine(normal, view, keyDirection, roughness, mirror) * shadow * open;
    for (int i = 0; i < min(pointCount, MAX_POINT_LIGHTS); i++) {
        vec3 toLight = pointPosition[i] - fragPosition;
        float distance = length(toLight);
        float attenuation = clamp(1.0 - distance / pointRadius[i], 0.0, 1.0);
        if (attenuation > 0.0) {
            color += pointColor[i] * attenuation * attenuation * shine(normal, view, toLight / max(distance, 0.0001), max(roughness, 0.18), mirror) * open;
        }
    }

    float edge = pow(1.0 - max(dot(normal, view), 0.0), 5.0);
    vec3 mirrored = reflect(-view, normal);
    color += mix(groundAmbient, skyAmbient * 1.6, smoothstep(-0.2, 0.6, mirrored.y)) * (mirror * (1.0 + metallic) + 0.28 * edge) * (1.0 - roughness * 0.75) * open;
    color += albedo * skyAmbient * pow(1.0 - max(dot(up, view), 0.0), 3.0) * 0.35 * open;

    color += albedo * data.b * 0.35 + glow * pow(data.b, 5.0) * 3.0;
    color += albedo * pow(data.b, 2.5) * ember;
    color += glow * pow(1.0 - max(dot(up, view), 0.0), 4.0) * 0.45;

    color += skin.light;

    float veil = data.r + 0.5 * (1.0 - pow(abs(dot(up, view)), 0.7));
    finalColor = finish(presence < 1.0 ? melt(color) : color, glass > 0.5 ? clamp(veil, 0.0, 1.0) : 1.0);
}
