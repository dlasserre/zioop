// water_waves.glsl is placed above this text when the shader is loaded, see water.cpp.

in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;

uniform mat4 mvp;
uniform mat4 matModel;

out vec3 fragPosition;
out vec3 fragLocal;
out vec3 fragNormal; // In model space.
flat out int fragStream;

void main()
{
    vec3 position = vertexPosition;
    // The right edge of the picture belongs to the falling water, the rest to the basin.
    fragStream = vertexTexCoord.x > 0.82 ? 1 : 0;
    if (fragStream == 1) {
        // The further it has fallen, the more the stream trembles. The bumps fall with the water.
        float fall = fallTime(position.y);
        float bump = sin((fall - time) * 31.0 + position.x * 23.0 + seed) * 0.6
                   + sin((fall - time) * 53.0 - position.x * 41.0) * 0.4;
        position += vertexNormal * bump * 0.022 * fall;
        position.x += sin((fall - time) * 6.0 + seed) * 0.05 * fall * fall;
    } else {
        // The edge is hidden inside the stones: it stays still and a little lower, not to come out through them.
        float edge = smoothstep(0.95, 1.25, length(position.xz));
        position.y += surfaceAt(position.xz).height * (1.0 - edge) - 0.012 * edge;
    }

    fragLocal = position;
    fragNormal = vertexNormal;
    fragPosition = vec3(matModel * vec4(position, 1.0));
    gl_Position = mvp * vec4(position, 1.0);
}
