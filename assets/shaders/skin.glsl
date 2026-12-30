// Bends the skin of a creature with its bones, on the graphics card.
#define MAX_BONES 96

in vec4 vertexBoneIds;
in vec4 vertexBoneWeights;

uniform mat4 boneMatrices[MAX_BONES];

mat4 skinMatrix()
{
    ivec4 bone = ivec4(vertexBoneIds);
    return boneMatrices[bone.x] * vertexBoneWeights.x + boneMatrices[bone.y] * vertexBoneWeights.y
         + boneMatrices[bone.z] * vertexBoneWeights.z + boneMatrices[bone.w] * vertexBoneWeights.w;
}
