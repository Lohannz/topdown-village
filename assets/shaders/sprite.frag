#version 330 core

in vec2 vTexCoord;
in vec4 vColor;

uniform sampler2D uTexture;

// Cor da luz ambiente do horário atual (dia/noite). Branco = sem alteração.
uniform vec4 uAmbient;

out vec4 FragColor;

void main() {
    vec4 texel = texture(uTexture, vTexCoord);

    // Pixels totalmente transparentes não entram no blend: evita
    // halo escuro nas bordas do sprite.
    if (texel.a < 0.004) {
        discard;
    }

    FragColor = texel * vColor * uAmbient;
}
