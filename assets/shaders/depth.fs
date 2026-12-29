#version 330

in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;
uniform vec4 colDiffuse;

out vec4 finalColor;

void main()
{
    // Same cut-out as lit.fs, so leaves cast the shadow of leaves.
    if (texture(texture0, fragTexCoord).a * colDiffuse.a * fragColor.a < 0.4) {
        discard;
    }
    finalColor = vec4(1.0);
}
