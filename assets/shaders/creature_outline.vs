// Same outline as outline.vs, around a creature moved by its bones.
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec2 vertexTexCoord;

out vec2 uv;

uniform mat4 mvp;
uniform vec2 pixelSize;

void main()
{
    mat4 skin = skinMatrix();
    vec4 clip = mvp * skin * vec4(vertexPosition, 1.0);
    vec4 normal = mvp * vec4(mat3(skin) * vertexNormal, 0.0);
    vec2 outward = (normal.xy * clip.w - clip.xy * normal.w) / pixelSize;
    clip.xy += outward / max(length(outward), 0.00001) * pixelSize * (2.0 * clip.w);
    gl_Position = clip;
    uv = vertexTexCoord;
}
