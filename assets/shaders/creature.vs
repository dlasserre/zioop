// Put after the version line, skin.glsl and melt.glsl by the program.
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexTangent;

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;

out vec3 fragPosition;
out vec2 fragTexCoord;
out vec4 fragColor;
out vec3 fragNormal;
out vec4 fragTangent;
out vec3 fragRest;
out float fragFlight;
out vec3 fragPiece; // Middle of the shard.
flat out vec3 cornerPiece; // The same, taken from one corner of the triangle.

vec3 turn(vec3 v, vec3 axis, float angle)
{
    return v * cos(angle) + cross(axis, v) * sin(angle) + axis * dot(axis, v) * (1.0 - cos(angle));
}

void main()
{
    mat4 skin = skinMatrix();
    vec4 position = skin * vec4(vertexPosition, 1.0);
    vec3 normal = mat3(skin) * vertexNormal;
    fragRest = vertexPosition;
    fragFlight = 0.0;
    fragPiece = vec3(0.0);
    if (shards > 0.5 && presence < 1.0) {
        // Each shard turns around its own middle, shrinks, and is sucked up to the sky.
        Shard shard = findShard(vertexPosition);
        fragFlight = shardFlight(shard);
        fragPiece = shard.middle;
        vec3 axis = normalize(shard.random - 0.5 + vec3(0.01));
        float angle = fragFlight * (3.0 + 5.0 * shard.random.y);
        vec3 middle = (skin * vec4(shard.middle, 1.0)).xyz;
        vec3 way = vec3(shard.random.y - 0.5, 0.0, shard.random.z - 0.5) * 0.7 * fragFlight;
        way.y = 1.5 * fragFlight * fragFlight;
        position.xyz = middle + turn(position.xyz - middle, axis, angle) * (1.0 - fragFlight) + way * restHeight;
        normal = turn(normal, axis, angle);
    }
    cornerPiece = fragPiece;
    fragPosition = vec3(matModel * position);
    fragTexCoord = vertexTexCoord;
    fragColor = vec4(1.0);
    fragNormal = normalize(mat3(matNormal) * normal);
    fragTangent = vec4(normalize(mat3(matModel) * (mat3(skin) * vertexTangent.xyz)), vertexTangent.w);
    gl_Position = mvp * position;
}
