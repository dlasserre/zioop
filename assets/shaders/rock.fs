// The stone under the island. Put after pond_light.glsl. fragTexCoord: depth under the edge, distance back from it; fragColor.r: 0 in the cracks.
uniform sampler2D texture0; // Color of the stone.
uniform sampler2D texture2; // Its relief.

vec3 bumps(vec2 uv)
{
    return texture(texture2, uv).xyz * 2.0 - 1.0;
}

void main()
{
    vec3 normal = normalize(fragNormal);
    vec3 p = fragPosition;

    // The same picture seen from the three sides, so that it never stretches.
    vec3 weight = pow(abs(normal), vec3(5.0));
    weight /= weight.x + weight.y + weight.z;
    const float SCALE = 0.27;
    vec2 sideX = p.zy * SCALE, sideY = p.xz * SCALE, sideZ = p.xy * SCALE;
    vec3 stone = toLinear(texture(texture0, sideX).rgb) * weight.x + toLinear(texture(texture0, sideY).rgb) * weight.y
               + toLinear(texture(texture0, sideZ).rgb) * weight.z;
    vec3 wide = toLinear(texture(texture0, sideX * 0.23 + 0.3).rgb) * weight.x + toLinear(texture(texture0, sideY * 0.23 + 0.3).rgb) * weight.y
              + toLinear(texture(texture0, sideZ * 0.23 + 0.3).rgb) * weight.z;
    // From far away, broad patches replace the small grains.
    stone = mix(stone, wide * 1.05, 0.62 * smoothstep(9.0, 32.0, length(viewPos - p)));
    vec3 bx = bumps(sideX), by = bumps(sideY), bz = bumps(sideZ);
    normal = normalize(normal + 0.95 * (vec3(0.0, bx.y, bx.x) * weight.x + vec3(by.x, 0.0, by.y) * weight.y + vec3(bz.x, bz.y, 0.0) * weight.z));

    // Layers of ochre, grey and dark stone, a little folded.
    float folded = p.y * 0.62 + 1.5 * cloud(p.xz * 0.13 + 11.0) + 0.35 * cloud(p.xz * 0.6 + p.y * 0.2);
    float layer = noise(vec2(folded * 1.3, 3.0)) * 0.6 + noise(vec2(folded * 3.7, 9.0)) * 0.4;
    vec3 tint = mix(vec3(0.58, 0.60, 0.66), vec3(1.42, 1.20, 0.92), smoothstep(0.28, 0.72, layer));
    float light = dot(wide, vec3(0.33)) / 0.16;
    vec3 albedo = stone * tint * mix(0.78, 1.22, clamp(light, 0.0, 1.0));

    // Earth and roots just under the grass, moss on the ledges.
    float depth = fragTexCoord.x;
    float ragged = 0.55 * cloud(vec2(atan(p.x, p.z) * 40.0, p.y * 0.8)) + 0.35 * cloud(p.xz * 2.3 + p.y);
    vec3 soil = mix(vec3(0.060, 0.030, 0.014), vec3(0.150, 0.080, 0.040), cloud(p.xz * 6.0 + p.y * 9.0)) * (0.55 + 3.0 * dot(stone, vec3(0.33)));
    albedo = mix(soil, albedo, smoothstep(0.12, 0.34, depth - ragged * 0.75));
    float moss = smoothstep(0.10, 0.62, normal.y + 0.50 * (cloud(p.xz * 1.4 + p.y) - 0.5)) * smoothstep(7.0, 0.5, depth) * smoothstep(0.38, 0.55, cloud(p.xz * 0.7 + p.y * 0.4 + 5.0) + 0.12);
    albedo = mix(albedo, vec3(0.050, 0.095, 0.018) * (0.6 + 2.4 * dot(stone, vec3(0.33))), moss * 0.85);

    float open = mix(0.34, 1.0, fragColor.r);

    // The island hides the sun from what hangs far under it.
    float back = fragTexCoord.y;
    float height = max(keyDirection.y, 0.05) / max(length(keyDirection.xz), 0.05);
    float lit = smoothstep(-1.4, 0.6, depth - back * height * 0.55) * visibility();
    float facing = max(dot(normal, keyDirection), 0.0);

    // The sea of clouds sends light back up.
    float day = smoothstep(0.0, 0.35, keyDirection.y);
    vec3 below = skyAmbient * 0.62 + keyColor * 0.10 * day;
    vec3 ambient = mix(below, skyAmbient * 1.05, normal.y * 0.5 + 0.5) * open;
    vec3 color = albedo * (keyColor * facing * lit * mix(0.55, 1.0, fragColor.r) + ambient + lamps(normal));

    // The lowest rocks are already in the haze.
    vec3 haze = fogColor * 0.75 + keyColor * 0.05 * day;
    color = mix(color, haze, 0.55 * smoothstep(-5.0, -17.0, p.y));
    finalColor = finish(color, 1.0);
}
