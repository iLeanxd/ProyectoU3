#include "PlanoEdificio.h"

#include <fstream>
#include <iostream>
#include <sstream>

PlanoEdificio PlanoEdificio::desdeArchivo(const std::string& ruta) {
    PlanoEdificio p;
    std::ifstream f(ruta);
    if (!f) {
        std::cerr << "[PlanoEdificio] No se pudo abrir " << ruta
                  << ", se usan las medidas provisionales\n";
        return p;
    }
    std::string linea;
    while (std::getline(f, linea)) {
        std::istringstream ss(linea);
        std::string tipo, clave;
        float v = 0.f;
        if (!(ss >> tipo) || tipo != "medida") continue;
        if (!(ss >> clave >> v)) continue;

        if (clave == "anchoPasillo") p.anchoPasillo = v;
        else if (clave == "aulasPorLado") p.aulasPorLado = static_cast<int>(v);
        else if (clave == "largoAula") p.largoAula = v;
        else if (clave == "profundidadAula") p.profundidadAula = v;
        else if (clave == "altoPiso") p.altoPiso = v;
        else if (clave == "grosorMuro") p.grosorMuro = v;
        else if (clave == "alturaZocalo") p.alturaZocalo = v;
        else if (clave == "anchoPuerta") p.anchoPuerta = v;
        else if (clave == "altoPuerta") p.altoPuerta = v;
        else if (clave == "anchoPuertaPrincipal") p.anchoPuertaPrincipal = v;
        else if (clave == "altoPuertaPrincipal") p.altoPuertaPrincipal = v;
        else if (clave == "salidaEmergencia") p.salidaEmergencia = static_cast<int>(v);
        else if (clave == "anchoSalidaEmergencia") p.anchoSalidaEmergencia = v;
        else if (clave == "ventanasPorAula") p.ventanasPorAula = static_cast<int>(v);
        else if (clave == "anchoVentana") p.anchoVentana = v;
        else if (clave == "alturaAntepecho") p.alturaAntepecho = v;
        else if (clave == "alturaVentana") p.alturaVentana = v;
        else if (clave == "pupitresFilas") p.pupitresFilas = static_cast<int>(v);
        else if (clave == "pupitresColumnas") p.pupitresColumnas = static_cast<int>(v);
        else if (clave == "zonaSeguraDist") p.zonaSeguraDist = v;
        else std::cerr << "[PlanoEdificio] Medida desconocida: " << clave << "\n";
    }
    return p;
}

std::vector<Ambiente> PlanoEdificio::ambientes() const {
    const float hw = anchoPasillo * 0.5f, t = grosorMuro;
    const float xi = hw + t, xo = xi + profundidadAula;
    const float L = largoPasillo();

    std::vector<Ambiente> r;
    r.push_back({"pasillo", {-hw, 0.f}, {hw, L}});
    for (int i = 0; i < aulasPorLado; ++i) {
        const float z0 = zFrenteAula(i), z1 = zFondoAula(i);
        r.push_back({"aula_O" + std::to_string(i + 1), {-xo, z0}, {-xi, z1}});
        r.push_back({"aula_E" + std::to_string(i + 1), {xi, z0}, {xo, z1}});
    }
    return r;
}

std::vector<Conexion> PlanoEdificio::conexiones() const {
    const float hw = anchoPasillo * 0.5f, t = grosorMuro;
    const float L = largoPasillo();

    std::vector<Conexion> r;
    r.push_back({"puerta_principal", "exterior", "pasillo",
                 {0.f, 0.f, -t * 0.5f}, anchoPuertaPrincipal, true});
    if (salidaEmergencia)
        r.push_back({"salida_emergencia", "pasillo", "exterior",
                     {0.f, 0.f, L + t * 0.5f}, anchoSalidaEmergencia, true});
    for (int i = 0; i < aulasPorLado; ++i) {
        const float zc = centroPuertaAula(i);
        r.push_back({"puerta_aula_O" + std::to_string(i + 1), "pasillo",
                     "aula_O" + std::to_string(i + 1),
                     {-(hw + t * 0.5f), 0.f, zc}, anchoPuerta, false});
        r.push_back({"puerta_aula_E" + std::to_string(i + 1), "pasillo",
                     "aula_E" + std::to_string(i + 1),
                     {(hw + t * 0.5f), 0.f, zc}, anchoPuerta, false});
    }
    return r;
}

std::vector<Senal> PlanoEdificio::senales() const {
    const float hw = anchoPasillo * 0.5f, t = grosorMuro;
    const float L = largoPasillo();
    const float d = 0.02f;  // separación del muro para evitar z-fighting
    const float ySalida = altoPuertaPrincipal + 0.25f;
    const float zA = centroPuertaAula(0) + anchoPuerta * 0.5f + 0.25f;
    const float zMural = largoAula;        // entre la 1.ª y la 2.ª puerta
    const float zMural2 = largoAula * 2.f; // entre la 2.ª y la 3.ª puerta

    const glm::vec3 verde(0.10f, 0.60f, 0.25f);
    const glm::vec3 azul(0.10f, 0.20f, 0.60f);
    const glm::vec3 rojo(0.75f, 0.10f, 0.10f);
    const glm::vec3 naranja(0.90f, 0.55f, 0.10f);
    const glm::vec3 blanco(0.95f);
    const glm::vec3 vino(0.50f, 0.08f, 0.10f);
    const glm::vec3 negro(0.08f, 0.09f, 0.14f);

    std::vector<Senal> r;
    r.push_back({"senal_salida_principal", "Texturas/senaleticas/salida.png", verde,
                 {0.f, ySalida, d}, {0, 0, 1}, 0.45f, 0.22f});
    if (salidaEmergencia)
        r.push_back({"senal_salida_posterior", "Texturas/senaleticas/salida.png", verde,
                     {0.f, altoPuerta + 0.25f, L - d}, {0, 0, -1}, 0.45f, 0.22f});
    r.push_back({"senal_salida_flecha", "Texturas/senaleticas/salida_flecha.png", verde,
                 {-hw + d, 2.6f, L - 3.0f}, {1, 0, 0}, 0.40f, 0.20f});
    r.push_back({"senal_aforo_O1", "Texturas/senaleticas/aforo.png", azul,
                 {-hw + d, 1.5f, zA}, {1, 0, 0}, 0.30f, 0.20f});
    r.push_back({"senal_aforo_E1", "Texturas/senaleticas/aforo.png", azul,
                 {hw - d, 1.5f, zA}, {-1, 0, 0}, 0.30f, 0.20f});
    r.push_back({"senal_extintor", "Texturas/senaleticas/extintor.png", rojo,
                 {hw - d, 1.4f, 6.5f}, {-1, 0, 0}, 0.25f, 0.40f});
    r.push_back({"senal_luz_emergencia", "Texturas/senaleticas/luz_emergencia.png", verde,
                 {-hw + d, 2.7f, 12.0f}, {1, 0, 0}, 0.30f, 0.20f});
    r.push_back({"senal_leyenda", "Texturas/senaleticas/leyenda.png", blanco,
                 {-hw + d, 1.5f, 2.0f}, {1, 0, 0}, 0.60f, 0.90f});
    r.push_back({"senal_zona_segura", "Texturas/senaleticas/zona_segura.png", naranja,
                 {2.6f, 2.0f, -t - d}, {0, 0, -1}, 0.50f, 0.50f});

    // Fotos de los murales, placas y plano del pabellón (opacas)
    r.push_back({"mural_informatica", "Texturas/murales/mural_informatica.jpg", vino,
                 {-hw + d, 1.6f, zMural}, {1, 0, 0}, 1.50f, 0.68f, false});
    r.push_back({"placas_promociones", "Texturas/murales/placas_promociones.jpg", negro,
                 {hw - d, 1.6f, zMural}, {-1, 0, 0}, 1.40f, 0.63f, false});
    r.push_back({"mural_escuela", "Texturas/murales/mural_escuela.jpg", vino,
                 {hw - d, 1.6f, zMural2}, {-1, 0, 0}, 1.60f, 0.72f, false});
    r.push_back({"plano_pabellon", "Texturas/murales/plano_pabellon.jpg", blanco,
                 {-hw + d, 1.6f, zMural2}, {1, 0, 0}, 0.90f, 0.40f, false});
    return r;
}
