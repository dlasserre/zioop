// Shadow of the creatures: what is gone from the body is gone from its shadow. Put after melt.glsl.
in vec3 fragRest;
in float fragFlight;
in vec3 fragPiece;
flat in vec3 cornerPiece;

out vec4 finalColor;

void main()
{
    if (presence < 1.0 && isGone(fragRest, fragFlight, fragPiece - cornerPiece)) {
        discard;
    }
    finalColor = vec4(1.0);
}
