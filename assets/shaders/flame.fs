#version 330

// Plays a fire filmed in 64 pictures (8 x 8 in one texture), smoothly blended.
in vec2 fragTexCoord;
in vec4 fragColor; // r: where this flame starts in the film, g: brightness, b: what is left of it.

uniform sampler2D texture0;
uniform float time;

out vec4 finalColor;

const float GRID = 8.0;
const float PICTURES = 64.0;
const float PICTURES_PER_SECOND = 30.0;

float picture(float index)
{
    index = mod(index, PICTURES);
    vec2 cell = vec2(mod(index, GRID), floor(index / GRID));
    return texture(texture0, (cell + fragTexCoord) / GRID).r;
}

void main()
{
    float film = time * PICTURES_PER_SECOND + fragColor.r * PICTURES;
    float heat = mix(picture(floor(film)), picture(floor(film) + 1.0), fract(film)) * fragColor.b;
    if (heat < 0.004) {
        discard;
    }

    // Hot parts saturate red, then green, then blue: dark red tips, orange body, pale yellow heart.
    vec3 light = pow(heat, 1.5) * vec3(7.0, 2.7, 0.55) * fragColor.g;
    vec3 color = 1.0 - exp(-light);

    // Premultiplied alpha: thin parts add light, thick parts also hide the background in daylight.
    finalColor = vec4(color, smoothstep(0.04, 0.55, heat) * 0.9);
}
