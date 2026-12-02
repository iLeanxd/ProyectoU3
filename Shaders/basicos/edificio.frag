#version 330 core
in vec3 vPosMundo;
in vec3 vNormal;
in vec2 vUV;

out vec4 FragColor;

const int MAX_LUCES = 8;

uniform sampler2D textura0;
uniform vec3 colorBase;   // color si la parte no tiene textura
uniform int usaTextura;   // 0: color base, 1: textura
uniform int modoAlpha;    // 0: opaco, 1: recorte (alpha test), 2: mezcla (vidrio)

uniform vec3 camaraPos;
uniform vec3 luzDir;      // hacia donde apunta la luz (la luz llega en esa dirección)
uniform vec3 luzColor;
uniform float intensidadAmbiente; // 1.0 normal, menor en apagón

uniform int uNumLuces;
uniform vec3 uLuzPos[MAX_LUCES];
uniform vec3 uLuzColor[MAX_LUCES];
uniform float uLuzRadio[MAX_LUCES];

void main() {
    vec4 tex = (usaTextura == 1) ? texture(textura0, vUV) : vec4(colorBase, 1.0);

    if (modoAlpha == 1 && tex.a < 0.5) discard;
    float alfa = (modoAlpha == 2) ? ((usaTextura == 1 ? tex.a : 1.0) * 0.42) : 1.0;

    // Geometría delgada (hojas de puerta, señales): se invierte la normal por la cara trasera
    vec3 N = normalize(vNormal);
    if (!gl_FrontFacing) N = -N;

    vec3 V = normalize(camaraPos - vPosMundo);
    vec3 L = normalize(-luzDir);
    vec3 H = normalize(L + V);

    // Iluminación ambiental hemisférica (cielo arriba, rebote cálido abajo)
    float hemi = 0.5 * N.y + 0.5;
    vec3 ambCielo = vec3(0.32, 0.36, 0.44);
    vec3 ambSuelo = vec3(0.20, 0.18, 0.16);
    vec3 ambiente = mix(ambSuelo, ambCielo, hemi) * luzColor * intensidadAmbiente;

    // Luz direccional principal (Blinn-Phong + Fresnel sutil)
    float difPrincipal = max(dot(N, L), 0.0);
    float specPrincipal = (difPrincipal > 0.0) ? pow(max(dot(N, H), 0.0), 48.0) : 0.0;
    float fresnel = pow(1.0 - max(dot(N, V), 0.0), 3.0) * 0.12;

    // Luz de relleno secundaria (rebote suave opuesto para dar volumen)
    vec3 Lfill = normalize(vec3(0.45, 0.70, 0.50));
    float difFill = max(dot(N, Lfill), 0.0) * 0.22;

    vec3 iluminacion = ambiente + (difPrincipal + difFill) * luzColor;
    vec3 especular = (specPrincipal * 0.30 + fresnel * difPrincipal) * luzColor;

    // Luces puntuales dinámicas (focos del pasillo, fuego o balizas de emergencia)
    for (int i = 0; i < uNumLuces && i < MAX_LUCES; ++i) {
        vec3 delta = uLuzPos[i] - vPosMundo;
        float dist = length(delta);
        if (dist >= uLuzRadio[i]) continue;
        vec3 Lp = delta / max(dist, 0.0001);
        vec3 Hp = normalize(Lp + V);
        float factor = clamp(1.0 - dist / uLuzRadio[i], 0.0, 1.0);
        float atenuacion = (factor * factor) / (1.0 + 0.16 * dist * dist);

        float difP = max(dot(N, Lp), 0.0);
        float specP = (difP > 0.0) ? pow(max(dot(N, Hp), 0.0), 32.0) * 0.35 : 0.0;
        iluminacion += uLuzColor[i] * difP * atenuacion;
        especular += uLuzColor[i] * specP * atenuacion;
    }

    vec3 color = tex.rgb * iluminacion + especular;
    FragColor = vec4(color, alfa);
}
