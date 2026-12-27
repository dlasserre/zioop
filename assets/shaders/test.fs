#version 330

out vec4 finalColor;

uniform float time;
uniform vec2 resolution;

struct Circle {
    vec2 center;
    float radius;
};

bool insideCircle(vec2 pixel, Circle circle) {
    return distance(pixel, circle.center) < circle.radius;
}

float randomValue(vec2 cell) {
    return fract(sin(dot(cell, vec2(12.9898, 78.233))) * 43758.5453);
}

void main() {
    vec4 night = vec4(0.02, 0.03, 0.12, 1.0);
    vec4 day = vec4(0.35, 0.70, 1.00, 1.0);

    vec2 screenCenter = resolution * 0.5;
    float light = (sin(time) + 1.0) / 2.0;

    vec4 twilight = vec4(1.0, 0.4, 0.1, 1.0);
    if (light < 0.5) {
        finalColor = mix(night, twilight, light * 2.0);

        float cellSize = 40.0;
        vec2 cell = floor(gl_FragCoord.xy / cellSize);
        vec2 pixelInCell = mod(gl_FragCoord.xy, cellSize);

        if(randomValue(cell) < 0.3) {
            float starX = mix(3.0, cellSize - 3.0, randomValue(cell + vec2(17.0, 0.0)));
            float starY = mix(3.0, cellSize - 3.0, randomValue(cell + vec2(0.0, 29.0)));
            Circle star = Circle(vec2(starX, starY), 2.0);
            if(insideCircle(pixelInCell, star)) {
                float starVisibility = 1.0 - smoothstep(0.0, 0.5, light);
                finalColor = mix(finalColor, vec4(1.0), starVisibility);
            }
        }

    } else {
        finalColor = mix(twilight, day, (light - 0.5) * 2.0);
    }

    float sunY = 255.0 + 200.0 * sin(time);
    float sunX = 400.0 + 300.0 * cos(time);
    vec2 sunCenter = vec2(sunX, sunY);
    float sunradius = 60.0;
    vec2 sunOffset = sunCenter - screenCenter;
    float dist = distance(gl_FragCoord.xy, sunCenter);
    float halo = sunradius + 10.0;

    Circle moon = Circle(screenCenter - sunOffset, 30.0);

    if (dist < sunradius) {
        finalColor = vec4(1.0, 1.0, 0.0, 1.0);
    } else if (dist < halo) {
        float t = smoothstep(sunradius, halo, dist);
        finalColor = mix(vec4(1.0, 1.0, 0.0, 1.0), finalColor, t);
    }

    if (insideCircle(gl_FragCoord.xy, moon)) {
        finalColor = vec4(0.8, 0.85, 1.0, 1.0);
    }

    Circle craters[2];
    craters[0] = Circle(moon.center + vec2(-10.0, 6.0), 5.0);
    craters[1] = Circle(moon.center + vec2(8.0, -10.0), 5.0);

    for (int i = 0; i < craters.length(); i++) {
        if (insideCircle(gl_FragCoord.xy, craters[i])) {
            finalColor = vec4(0.45, 0.50, 0.65, 1.0);
        }
    }

    if (gl_FragCoord.y < 150.0) {
        finalColor = vec4(0.08, 0.18, 0.10, 1.0);
    }
}
