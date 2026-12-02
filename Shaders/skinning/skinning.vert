#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aUV;
layout (location = 3) in ivec4 aHuesosIds;
layout (location = 4) in vec4 aPesos;

const int MAX_HUESOS = 100;
uniform mat4 uHuesos[MAX_HUESOS];
uniform bool uAnimado;

uniform mat4 uModelo;
uniform mat4 uVista;
uniform mat4 uProyeccion;

out vec3 vPosMundo;
out vec3 vNormal;
out vec2 vUV;

void main() {
    vec4 posLocal = vec4(aPos, 1.0);
    vec3 normLocal = aNormal;

    if (uAnimado) {
        mat4 transformHueso = mat4(0.0);
        float pesoTotal = 0.0;
        for (int i = 0; i < 4; i++) {
            if (aHuesosIds[i] >= 0) {
                transformHueso += uHuesos[aHuesosIds[i]] * aPesos[i];
                pesoTotal += aPesos[i];
            }
        }
        if (pesoTotal > 0.0) {
            posLocal = transformHueso * posLocal;
            normLocal = mat3(transformHueso) * normLocal;
        }
    }

    vec4 pMundo = uModelo * posLocal;
    vPosMundo = pMundo.xyz;
    vNormal   = mat3(transpose(inverse(uModelo))) * normLocal;
    vUV       = aUV;
    gl_Position = uProyeccion * uVista * pMundo;
}