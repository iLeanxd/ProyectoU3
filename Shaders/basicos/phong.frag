#version 330 core
in vec3 vPosMundo;
in vec3 vNormal;
in vec2 vUV;

const int MAX_LUCES = 8;

uniform vec3  uColor;
uniform bool  uCuadricula;
uniform bool  uUsaTextura;      // false por defecto: lo demas se dibuja como antes
uniform sampler2D uTextura;
uniform float uAmbienteExtra;   // 0 por defecto
uniform float uIntensidadAmbiente;
uniform vec3  uPosCamara;
uniform vec3  uDirLuz;      //dirección HACIA donde apunta la luz
uniform vec3  uColorLuz;

uniform int   uNumLuces;
uniform vec3  uLuzPos[MAX_LUCES];
uniform vec3  uLuzColor[MAX_LUCES];
uniform float uLuzRadio[MAX_LUCES];

out vec4 fragColor;

void main() {
    vec4 muestra = uUsaTextura ? texture(uTextura, vUV) : vec4(uColor, 1.0);
    if (muestra.a < 0.5) discard;
    vec3 base = muestra.rgb;
    
    if (uCuadricula) {
        float c = mod(floor(vPosMundo.x) + floor(vPosMundo.z), 2.0);
        base *= mix(0.65, 1.0, c);
    }

    vec3 N = normalize(vNormal);
    vec3 L = normalize(-uDirLuz);
    vec3 V = normalize(uPosCamara - vPosMundo);
    vec3 H = normalize(L + V);                         // Blinn-Phong

    float hemi = 0.5 * N.y + 0.5;
    vec3 ambBase = mix(vec3(0.20, 0.18, 0.16), vec3(0.32, 0.36, 0.44), hemi) * uIntensidadAmbiente;
    vec3 ambiente = (ambBase + vec3(uAmbienteExtra)) * uColorLuz;

    float dif = max(dot(N, L), 0.0);
    float difFill = max(dot(N, normalize(vec3(0.45, 0.70, 0.50))), 0.0) * 0.22;
    float spec = (dif > 0.0) ? pow(max(dot(N, H), 0.0), 48.0) * 0.28 : 0.0;

    vec3 iluminacion = ambiente + (dif + difFill) * uColorLuz;
    vec3 especular = spec * uColorLuz;

    for (int i = 0; i < uNumLuces && i < MAX_LUCES; ++i) {
        vec3 delta = uLuzPos[i] - vPosMundo;
        float dist = length(delta);
        if (dist >= uLuzRadio[i]) continue;
        vec3 Lp = delta / max(dist, 0.0001);
        vec3 Hp = normalize(Lp + V);
        float factor = clamp(1.0 - dist / uLuzRadio[i], 0.0, 1.0);
        float atenuacion = (factor * factor) / (1.0 + 0.16 * dist * dist);

        float difP = max(dot(N, Lp), 0.0);
        float specP = (difP > 0.0) ? pow(max(dot(N, Hp), 0.0), 32.0) * 0.30 : 0.0;
        iluminacion += uLuzColor[i] * difP * atenuacion;
        especular += uLuzColor[i] * specP * atenuacion;
    }

    fragColor = vec4(iluminacion * base + especular, 1.0);
}