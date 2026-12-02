#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aUV;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

out vec3 vPosMundo;
out vec3 vNormal;
out vec2 vUV;

void main() {
    // p_mundo = M * p_local ; p_clip = P * V * p_mundo
    vec4 pMundo = model * vec4(aPos, 1.0);
    vPosMundo = pMundo.xyz;
    vNormal = mat3(transpose(inverse(model))) * aNormal;  // (M^-1)^T
    vUV = aUV;
    gl_Position = projection * view * pMundo;
}
