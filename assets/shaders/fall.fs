void main()
{
    float sheet = floor(fragTexCoord.x);
    float across = fract(fragTexCoord.x);
    float fall = 1.0 - fragTexCoord.y;
    float broken = smoothstep(0.05, 0.95, fragColor.r);
    vec3 normal = normalize(fragNormal);
    vec3 view = normalize(viewPos - fragPosition);
    if (dot(normal, view) < 0.0) {
        normal = -normal;
    }

    bool fountain = sheet > 3.5;
    bool narrow = fountain && fragColor.b > 0.75;

    bool brook = sheet < 0.0;
    float side = across * (brook || sheet == 3.0 ? 0.28 : 1.0) + sheet * 13.7;
    float moving = fall - time;
    if (fountain) {
        side = abs(across - 0.5) * (narrow ? 0.24 : 1.3) + sheet * 13.7;
        moving *= 2.6;
    }
    float sway = 0.05 * noise(vec2(side * 3.0, moving * 2.0));
    float threads = noise(vec2((side + sway) * 16.0, moving * 3.2)) * 0.42
                  + noise(vec2((side + sway) * 41.0, moving * 6.5)) * 0.33
                  + noise(vec2((side - sway) * 95.0, moving * 13.0)) * 0.25;
    float curtains = noise(vec2(side * 5.0 + sheet, moving * 1.6));
    float streaks = threads * 0.72 + curtains * 0.28;

    float lit = visibility();
    float day = clamp(keyDirection.y * 1.5 + 0.2, 0.0, 1.0);
    vec3 light = mix(groundAmbient, skyAmbient, 0.75) * 1.15 + keyColor * (0.22 + 0.45 * max(dot(normal, keyDirection), 0.0)) * day * lit + lamps(normal);

    float white = smoothstep(0.52 - 0.20 * broken, 0.74 - 0.18 * broken, streaks);
    vec3 clear = vec3(0.10, 0.27, 0.27);
    vec3 color = mix(clear, vec3(0.86, 0.93, 0.95), white * mix(0.40, 1.0, broken)) * light;
    vec3 ripples = normalize(normal + vec3(threads - 0.5, 0.0, curtains - 0.5) * 0.7);
    float mirror = pow(1.0 - max(dot(ripples, view), 0.0), 4.0);
    color += skyAmbient * (0.12 + mirror * 0.8) * (1.0 - white) * (1.0 - broken);
    color += keyColor * lit * pow(max(dot(ripples, normalize(keyDirection + view)), 0.0), 90.0) * 0.7 * (1.0 - 0.6 * broken);

    float border = min(across, 1.0 - across) * 2.0;
    float edge = smoothstep(0.0, 0.20, border + 0.30 * (threads - 0.5));
    float torn = smoothstep(0.26, 0.52, streaks + 0.34 * (1.0 - broken) + (sheet == 0.0 ? 0.22 : 0.04));
    float alpha = mix(0.62, mix(0.50, 0.94, white), broken) * mix(1.0, torn, broken) * edge;
    if (brook) {
        float falling = smoothstep(0.40, 0.60, fragColor.r);
        color = mix(mix(clear * 0.8, vec3(0.86, 0.93, 0.95), white * 0.8) * light, color, falling);
        alpha = mix(mix(0.42, 0.72, white) * edge, alpha, falling);
    }
    if (fountain) {
        float facing = max(dot(normal, view), 0.0);
        alpha = mix(0.34, 0.95, white) * mix(1.0, torn, broken * 0.8);
        alpha *= narrow ? smoothstep(0.05, 0.55, facing) : mix(0.45, 0.80, 1.0 - facing);
        color *= 1.12;
    }
    alpha *= smoothstep(0.0, fountain ? 0.03 : 0.12, fall) * fragColor.a;
    finalColor = finish(color, clamp(alpha, 0.0, 1.0));
}
