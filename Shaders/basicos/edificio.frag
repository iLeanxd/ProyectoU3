#version 330 core
in vec3 vPosMundo;
in vec3 vNormal;
in vec2 vUV;

out vec4 FragColor;

uniform sampler2D textura0;
uniform vec3 colorBase;   // color si la parte no tiene textura
uniform int usaTextura;   // 0: color base, 1: textura
uniform int modoAlpha;    // 0: opaco, 1: recorte (alpha test), 2: mezcla (vidrio)

uniform vec3 camaraPos;
uniform vec3 luzDir;      // hacia donde apunta la luz (la luz llega en esa dirección)
uniform vec3 luzColor;

void main() {
    vec4 tex = (usaTextura == 1) ? texture(textura0, vUV) : vec4(colorBase, 1.0);

    if (modoAlpha == 1 && tex.a < 0.5) discard;
    float alfa = (modoAlpha == 2) ? ((usaTextura == 1 ? tex.a : 1.0) * 0.4) : 1.0;

    // Geometría delgada (hojas de puerta, señales): se invierte la normal por la cara trasera
    vec3 N = normalize(vNormal);
    if (!gl_FrontFacing) N = -N;

    // Blinn-Phong con una luz direccional
    vec3 L = normalize(-luzDir);
    vec3 V = normalize(camaraPos - vPosMundo);
    vec3 H = normalize(L + V);

    float ka = 0.20, ks = 0.25, brillo = 32.0;
    float difusa = max(dot(N, L), 0.0);
    float especular = (difusa > 0.0) ? pow(max(dot(N, H), 0.0), brillo) : 0.0;

    vec3 color = tex.rgb * (ka + difusa) * luzColor + ks * especular * luzColor;
    FragColor = vec4(color, alfa);
}
