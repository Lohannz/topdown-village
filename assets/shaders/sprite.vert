#version 330 core

layout(location = 0) in vec2 aPosition;
layout(location = 1) in vec2 aTexCoord;
layout(location = 2) in vec4 aColor;

uniform mat4 uProjection;

// Disponível para animações baseadas em tempo. O ciclo dia/noite usa
// uAmbient no fragment shader; se ninguém usar uTime, o driver remove a
// uniform e setFloat vira no-op.
uniform float uTime;

out vec2 vTexCoord;
out vec4 vColor;

void main() {
    vTexCoord = aTexCoord;
    vColor = aColor;
    gl_Position = uProjection * vec4(aPosition, 0.0, 1.0);
}
