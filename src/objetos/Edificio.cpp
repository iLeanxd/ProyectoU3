#include "Edificio.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

#include <glm/gtc/type_ptr.hpp>

#include "../render/Textura.h"

// ---------------------------------------------------------------------------
// Construcción / destrucción
// ---------------------------------------------------------------------------

Edificio::Edificio(const std::string& rutaConfig)
    : plano_(PlanoEdificio::desdeArchivo(rutaConfig)) {
    crearPrograma();
    crearPartes();           // partes con textura y escala por defecto
    leerConfig(rutaConfig);  // edificio.txt puede cambiar archivo, escala y modo
    construirGeometria();    // las uv dependen de la escala ya definida
    construirMobiliario();
    crearSenales();
    subirMallas();
    cargarTexturas();
}

Edificio::~Edificio() {
    if (programa_) glDeleteProgram(programa_);
    for (auto& p : partes_) {
        if (p->ebo) glDeleteBuffers(1, &p->ebo);
        if (p->vbo) glDeleteBuffers(1, &p->vbo);
        if (p->vao) glDeleteVertexArrays(1, &p->vao);
    }
    // Las texturas pertenecen a la caché de Textura.
}

static GLuint compilarShader(GLenum tipo, const std::string& ruta) {
    std::ifstream f(ruta);
    if (!f) throw std::runtime_error("No se pudo abrir el shader " + ruta);
    std::stringstream ss;
    ss << f.rdbuf();
    const std::string fuente = ss.str();
    const char* texto = fuente.c_str();
    GLuint s = glCreateShader(tipo);
    glShaderSource(s, 1, &texto, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        glDeleteShader(s);
        throw std::runtime_error("Error compilando " + ruta + ": " + log);
    }
    return s;
}

void Edificio::crearPrograma() {
    GLuint vs = compilarShader(GL_VERTEX_SHADER, "Shaders/basicos/edificio.vert");
    GLuint fs = compilarShader(GL_FRAGMENT_SHADER, "Shaders/basicos/edificio.frag");
    programa_ = glCreateProgram();
    glAttachShader(programa_, vs);
    glAttachShader(programa_, fs);
    glLinkProgram(programa_);
    GLint ok = 0;
    glGetProgramiv(programa_, GL_LINK_STATUS, &ok);
    glDeleteShader(vs);
    glDeleteShader(fs);
    if (!ok) {
        char log[2048];
        glGetProgramInfoLog(programa_, sizeof(log), nullptr, log);
        throw std::runtime_error(std::string("Error enlazando el shader del edificio: ") + log);
    }
}

Edificio::Parte* Edificio::nuevaParte(const std::string& nombre, const std::string& archivo,
                                      const glm::vec3& color, float escala, Modo modo) {
    auto p = std::make_unique<Parte>();
    p->nombre = nombre;
    p->archivo = archivo;
    p->color = color;
    p->escalaUV = escala;
    p->modo = modo;
    partes_.push_back(std::move(p));
    return partes_.back().get();
}

Edificio::Parte* Edificio::buscar(const std::string& nombre) {
    for (auto& p : partes_)
        if (p->nombre == nombre) return p.get();
    return nullptr;
}

std::vector<std::string> Edificio::nombresPartes() const {
    std::vector<std::string> r;
    for (const auto& p : partes_) r.push_back(p->nombre);
    return r;
}

void Edificio::crearPartes() {
    const glm::vec3 gris(0.78f, 0.78f, 0.76f);
    pPisoPasillo_ = nuevaParte("piso_pasillo", "Texturas/pisos/terrazo.jpg", gris, 1.0f);
    pPisoAula_ = nuevaParte("piso_aula", "Texturas/pisos/piso_aula.jpg", {0.55f, 0.55f, 0.55f}, 1.0f);
    pPisoExterior_ = nuevaParte("piso_exterior", "Texturas/pisos/exterior.jpg",
                                {0.42f, 0.48f, 0.38f}, 2.0f);
    pCesped_ = nuevaParte("cesped", "Texturas/pisos/cesped.jpg", {0.20f, 0.48f, 0.18f}, 2.0f);
    pVereda_ = nuevaParte("vereda", "Texturas/pisos/vereda.jpg", {0.72f, 0.72f, 0.69f}, 1.5f);
    pSardinel_ = nuevaParte("sardinel", "Texturas/pisos/sardinel.jpg", {0.58f, 0.58f, 0.56f}, 1.0f);
    pPista_ = nuevaParte("pista", "Texturas/pisos/pista.jpg", {0.16f, 0.17f, 0.19f}, 2.0f);
    pLineaPista_ = nuevaParte("linea_pista", "", {0.93f, 0.93f, 0.91f}, 1.0f);
    pLineaAmarilla_ = nuevaParte("linea_amarilla", "", {0.92f, 0.74f, 0.16f}, 1.0f);
    pTecho_ = nuevaParte("techo", "Texturas/techos/concreto.jpg", {0.70f, 0.70f, 0.70f}, 2.0f);
    pAlta_ = nuevaParte("pared_alta", "Texturas/paredes/pared_alta.jpg", {0.92f, 0.89f, 0.78f}, 2.0f);
    pBaja_ = nuevaParte("pared_baja", "Texturas/paredes/pared_baja.jpg", {0.76f, 0.72f, 0.58f}, 2.0f);
    pFachada_ = nuevaParte("fachada", "Texturas/paredes/fachada.jpg", {0.95f, 0.75f, 0.15f}, 2.0f);
    pPuerta_ = nuevaParte("puerta_madera", "Texturas/puertas/madera.jpg", {0.55f, 0.28f, 0.12f}, 1.0f);
    pMarco_ = nuevaParte("marco_aluminio", "Texturas/metales/aluminio.jpg", {0.70f, 0.72f, 0.75f}, 0.5f);
    pVidrio_ = nuevaParte("vidrio", "Texturas/vidrio/vidrio.png", {0.60f, 0.75f, 0.85f}, 1.0f, Modo::Mezcla);

    pPizarra_ = nuevaParte("pizarra", "Texturas/muebles/pizarra.jpg", {0.95f, 0.95f, 0.92f}, 1.0f);
    pArmario_ = nuevaParte("armario", "Texturas/muebles/armario.jpg", {0.60f, 0.45f, 0.30f}, 1.0f);
    pTacho_ = nuevaParte("tacho", "Texturas/muebles/tacho.jpg", {0.25f, 0.30f, 0.35f}, 1.0f);
    pBanca_ = nuevaParte("banca_madera", "Texturas/muebles/banca_madera.jpg", {0.55f, 0.30f, 0.12f}, 0.5f);
    pPupMad_ = nuevaParte("pupitre_madera", "Texturas/muebles/pupitre_madera.jpg", {0.85f, 0.80f, 0.68f}, 0.5f);
    pPupMet_ = nuevaParte("pupitre_metal", "Texturas/muebles/pupitre_metal.jpg", {0.25f, 0.25f, 0.27f}, 0.3f);
}

// Lee lo que queda de una línea "textura": [metros_por_repeticion] [opaco|recorte|mezcla]
void Edificio::aplicarOpciones(Parte& p, std::istringstream& ss) {
    std::string extra;
    while (ss >> extra) {
        if (extra == "opaco") p.modo = Modo::Opaco;
        else if (extra == "recorte") p.modo = Modo::Recorte;
        else if (extra == "mezcla") p.modo = Modo::Mezcla;
        else {
            try {
                const float e = std::stof(extra);
                if (e > 0.f) p.escalaUV = e;
            } catch (...) {
                std::cerr << "[Edificio] Valor no válido '" << extra << "' en la parte "
                          << p.nombre << "\n";
            }
        }
    }
}

void Edificio::leerConfig(const std::string& ruta) {
    std::ifstream f(ruta);
    if (!f) {
        std::cerr << "[Edificio] No se pudo abrir " << ruta << ", se usan texturas por defecto\n";
        return;
    }
    std::string linea;
    while (std::getline(f, linea)) {
        std::istringstream ss(linea);
        std::string tipo, nombre, archivo;
        if (!(ss >> tipo) || tipo != "textura") continue;
        if (!(ss >> nombre >> archivo)) continue;
        Parte* p = buscar(nombre);
        if (!p) {
            // Los carteles se crean después; se aplican en crearSenales().
            pendientes_.push_back({nombre, archivo, linea});
            continue;
        }
        p->archivo = archivo;
        aplicarOpciones(*p, ss);
    }
}

// ---------------------------------------------------------------------------
// Primitivas
// ---------------------------------------------------------------------------

void Edificio::quadUV(Parte& p, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c,
                      const glm::vec3& d, const glm::vec3& n, const glm::vec2* uv) {
    const unsigned base = static_cast<unsigned>(p.vertices.size() / 8);
    const glm::vec3* v[4] = {&a, &b, &c, &d};
    for (int i = 0; i < 4; ++i)
        p.vertices.insert(p.vertices.end(),
                          {v[i]->x, v[i]->y, v[i]->z, n.x, n.y, n.z, uv[i].x, uv[i].y});
    p.indices.insert(p.indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
}

void Edificio::quad(Parte& p, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c,
                    const glm::vec3& d, const glm::vec3& n) {
    const glm::vec3 an = glm::abs(n);
    auto proy = [&](const glm::vec3& v) {
        glm::vec2 r;
        if (an.x >= an.y && an.x >= an.z) r = glm::vec2(v.z, v.y);
        else if (an.y >= an.z) r = glm::vec2(v.x, v.z);
        else r = glm::vec2(v.x, v.y);
        return r / p.escalaUV;
    };
    const glm::vec2 uv[4] = {proy(a), proy(b), proy(c), proy(d)};
    quadUV(p, a, b, c, d, n, uv);
}

void Edificio::quadDecal(Parte& p, const glm::vec3& centro, const glm::vec3& normal, float ancho,
                         float alto) {
    const glm::vec3 arriba(0.f, 1.f, 0.f);
    const glm::vec3 der = glm::normalize(glm::cross(arriba, normal)) * (ancho * 0.5f);
    const glm::vec3 up = arriba * (alto * 0.5f);
    const glm::vec2 uv[4] = {glm::vec2(0.f, 0.f), glm::vec2(1.f, 0.f), glm::vec2(1.f, 1.f),
                             glm::vec2(0.f, 1.f)};
    quadUV(p, centro - der - up, centro + der - up, centro + der + up, centro - der + up, normal, uv);
}

void Edificio::caja(Parte& p, glm::vec3 mn, glm::vec3 mx, Parte* pExt, int caraExt) {
    auto P = [&](int cara) -> Parte& { return (cara == caraExt && pExt) ? *pExt : p; };
    const float x0 = mn.x, y0 = mn.y, z0 = mn.z, x1 = mx.x, y1 = mx.y, z1 = mx.z;
    // Orden antihorario visto desde fuera de cada cara
    quad(P(0), {x1, y0, z1}, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, {1.f, 0.f, 0.f});
    quad(P(1), {x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, {-1.f, 0.f, 0.f});
    quad(P(2), {x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0}, {0.f, 1.f, 0.f});
    quad(P(3), {x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1}, {0.f, -1.f, 0.f});
    quad(P(4), {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, {0.f, 0.f, 1.f});
    quad(P(5), {x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, {0.f, 0.f, -1.f});
}

// Prisma de `lados` caras (cilindro) con tapa superior; para tachos.
void Edificio::cilindro(Parte& p, float cx, float cz, float r, float y0, float y1, int lados) {
    const float dosPi = 6.2831853f;
    const float circ = dosPi * r;
    for (int i = 0; i < lados; ++i) {
        const float t0 = dosPi * i / lados, t1 = dosPi * (i + 1) / lados;
        const float tm = (t0 + t1) * 0.5f;
        const glm::vec3 n(std::cos(tm), 0.f, std::sin(tm));
        const glm::vec3 a(cx + r * std::cos(t1), y0, cz + r * std::sin(t1));
        const glm::vec3 b(cx + r * std::cos(t0), y0, cz + r * std::sin(t0));
        const glm::vec3 c(b.x, y1, b.z), d(a.x, y1, a.z);
        const float u0 = circ * i / lados / p.escalaUV, u1 = circ * (i + 1) / lados / p.escalaUV;
        const glm::vec2 uv[4] = {glm::vec2(u1, y0 / p.escalaUV), glm::vec2(u0, y0 / p.escalaUV),
                                 glm::vec2(u0, y1 / p.escalaUV), glm::vec2(u1, y1 / p.escalaUV)};
        quadUV(p, a, b, c, d, n, uv);
    }
    const unsigned c0 = static_cast<unsigned>(p.vertices.size() / 8);
    p.vertices.insert(p.vertices.end(), {cx, y1, cz, 0.f, 1.f, 0.f, cx / p.escalaUV, cz / p.escalaUV});
    for (int i = 0; i < lados; ++i) {
        const float t = dosPi * i / lados;
        const float x = cx + r * std::cos(t), z = cz + r * std::sin(t);
        p.vertices.insert(p.vertices.end(), {x, y1, z, 0.f, 1.f, 0.f, x / p.escalaUV, z / p.escalaUV});
    }
    for (int i = 0; i < lados; ++i)
        p.indices.insert(p.indices.end(),
                         {c0, c0 + 1 + static_cast<unsigned>((i + 1) % lados),
                          c0 + 1 + static_cast<unsigned>(i)});
    colisiones_.push_back({{cx - r, y0, cz - r}, {cx + r, y1, cz + r}});
}

// ---------------------------------------------------------------------------
// Muros
// ---------------------------------------------------------------------------

void Edificio::muroCaja(glm::vec3 mn, glm::vec3 mx, int caraExt) {
    if (mx.x - mn.x < 1e-4f || mx.y - mn.y < 1e-4f || mx.z - mn.z < 1e-4f) return;
    colisiones_.push_back({mn, mx});
    Parte* ext = caraExt >= 0 ? pFachada_ : nullptr;
    const float zo = plano_.alturaZocalo;
    if (mx.y <= zo) {
        caja(*pBaja_, mn, mx, ext, caraExt);
    } else if (mn.y >= zo) {
        caja(*pAlta_, mn, mx, ext, caraExt);
    } else {
        caja(*pBaja_, mn, {mx.x, zo, mx.z}, ext, caraExt);
        caja(*pAlta_, {mn.x, zo, mn.z}, mx, ext, caraExt);
    }
}

void Edificio::muroZ(float xMin, float xMax, float z0, float z1, float alto,
                     const std::vector<Abertura>& ab, int caraExt) {
    float cur = z0;
    for (const Abertura& a : ab) {
        muroCaja({xMin, 0.f, cur}, {xMax, alto, a.inicio}, caraExt);
        if (a.base > 0.f) muroCaja({xMin, 0.f, a.inicio}, {xMax, a.base, a.fin}, caraExt);  // antepecho
        muroCaja({xMin, a.alto, a.inicio}, {xMax, alto, a.fin}, caraExt);                   // dintel
        cur = a.fin;
    }
    muroCaja({xMin, 0.f, cur}, {xMax, alto, z1}, caraExt);
}

void Edificio::muroX(float zMin, float zMax, float x0, float x1, float alto,
                     const std::vector<Abertura>& ab, int caraExt) {
    float cur = x0;
    for (const Abertura& a : ab) {
        muroCaja({cur, 0.f, zMin}, {a.inicio, alto, zMax}, caraExt);
        if (a.base > 0.f) muroCaja({a.inicio, 0.f, zMin}, {a.fin, a.base, zMax}, caraExt);
        muroCaja({a.inicio, a.alto, zMin}, {a.fin, alto, zMax}, caraExt);
        cur = a.fin;
    }
    muroCaja({cur, 0.f, zMin}, {x1, alto, zMax}, caraExt);
}

// Hoja de puerta de vidrio: 4 listones de aluminio + un panel de vidrio.
void Edificio::hojaVidrio(float x0, float x1, float z0, float z1, float alto, bool alargadaZ) {
    const float b = 0.05f;  // ancho del marco
    if (alargadaZ) {
        const float xm = (x0 + x1) * 0.5f;
        caja(*pMarco_, {x0, 0.f, z0}, {x1, b, z1});
        caja(*pMarco_, {x0, alto - b, z0}, {x1, alto, z1});
        caja(*pMarco_, {x0, 0.f, z0}, {x1, alto, z0 + b});
        caja(*pMarco_, {x0, 0.f, z1 - b}, {x1, alto, z1});
        caja(*pVidrio_, {xm - 0.005f, b, z0 + b}, {xm + 0.005f, alto - b, z1 - b});
    } else {
        const float zm = (z0 + z1) * 0.5f;
        caja(*pMarco_, {x0, 0.f, z0}, {x1, b, z1});
        caja(*pMarco_, {x0, alto - b, z0}, {x1, alto, z1});
        caja(*pMarco_, {x0, 0.f, z0}, {x0 + b, alto, z1});
        caja(*pMarco_, {x1 - b, 0.f, z0}, {x1, alto, z1});
        caja(*pVidrio_, {x0 + b, b, zm - 0.005f}, {x1 - b, alto - b, zm + 0.005f});
    }
}

// Ventana en un muro que corre a lo largo de Z (centro del muro en x = xc)
void Edificio::ventanaZ(float xc, float z0, float z1, float y0, float y1) {
    const float b = 0.05f, e = 0.03f;
    const float zm = (z0 + z1) * 0.5f;
    caja(*pMarco_, {xc - e, y0, z0}, {xc + e, y0 + b, z1});
    caja(*pMarco_, {xc - e, y1 - b, z0}, {xc + e, y1, z1});
    caja(*pMarco_, {xc - e, y0, z0}, {xc + e, y1, z0 + b});
    caja(*pMarco_, {xc - e, y0, z1 - b}, {xc + e, y1, z1});
    caja(*pMarco_, {xc - e, y0, zm - b * 0.5f}, {xc + e, y1, zm + b * 0.5f});  // parante central
    caja(*pVidrio_, {xc - 0.005f, y0 + b, z0 + b}, {xc + 0.005f, y1 - b, z1 - b});
}

// ---------------------------------------------------------------------------
// Geometría del edificio
// ---------------------------------------------------------------------------

void Edificio::construirGeometria() {
    const PlanoEdificio& P = plano_;
    const float hw = P.anchoPasillo * 0.5f;
    const float t = P.grosorMuro, H = P.altoPiso, L = P.largoPasillo();
    const float xi = hw + t;                  // cara interior del aula (lado pasillo)
    const float xo = xi + P.profundidadAula;  // cara interior del muro exterior
    const float xe = xo + t;                  // cara exterior
    const float dP = P.anchoPuertaPrincipal * 0.5f;
    const float dE = P.anchoSalidaEmergencia * 0.5f;
    const float py = 0.0f;
    const std::vector<Abertura> sinHuecos;

    // Un solo piso interior (pasillo + aulas). El perímetro de afuera va en otra parte,
    // fuera de la huella, para no apilar un segundo suelo encima.
    caja(*pPisoPasillo_, {-xi, -0.2f, -t}, {xi, py, L + t});
    caja(*pPisoAula_, {-xe, -0.2f, -t}, {-xi, py, L + t});
    caja(*pPisoAula_, {xi, -0.2f, -t}, {xe, py, L + t});
    caja(*pTecho_, {-xe, H, -t}, {xe, H + 0.2f, L + t});

    const float m = 22.f;
    // Vereda rodeando el pabellón y sardinel frente a la pista
    caja(*pVereda_, {-xe - 2.8f, -0.08f, -3.65f}, {xe + 2.8f, 0.00f, -t - 0.02f});
    caja(*pSardinel_, {-xe - 2.8f, -0.08f, -3.80f}, {xe + 2.8f, 0.02f, -3.65f});
    caja(*pVereda_, {-xe - 2.8f, -0.08f, -3.65f}, {-xe - 0.02f, 0.00f, L + t + 2.6f});
    caja(*pVereda_, {xe + 0.02f, -0.08f, -3.65f}, {xe + 2.8f, 0.00f, L + t + 2.6f});
    caja(*pVereda_, {-xe - 0.02f, -0.08f, L + t + 0.02f}, {xe + 0.02f, 0.00f, L + t + 2.6f});

    // Césped a los costados y detrás del pabellón
    caja(*pCesped_, {-xe - m, -0.14f, -3.80f}, {-xe - 2.8f, -0.05f, L + t + m});
    caja(*pCesped_, {xe + 2.8f, -0.14f, -3.80f}, {xe + m, -0.05f, L + t + m});
    caja(*pCesped_, {-xe - 2.8f, -0.14f, L + t + 2.6f}, {xe + 2.8f, -0.05f, L + t + m});

    // Pista de asfalto frente al pabellón, paso peatonal y línea central
    caja(*pPista_, {-xe - m, -0.14f, -10.20f}, {xe + m, -0.05f, -3.80f});
    for (int c = -2; c <= 2; ++c) {
        const float cx = static_cast<float>(c) * 0.85f;
        caja(*pLineaPista_, {cx - 0.22f, -0.05f, -9.60f}, {cx + 0.22f, -0.044f, -4.40f});
    }
    for (float x = -xe - m + 1.0f; x < xe + m - 2.0f; x += 4.2f) {
        if (x + 2.2f > -2.6f && x < 2.6f) continue;  // deja libre el paso peatonal
        caja(*pLineaAmarilla_, {x, -0.05f, -7.08f}, {x + 2.2f, -0.044f, -6.92f});
    }

    // Vereda opuesta y área verde frontal (zona segura)
    caja(*pSardinel_, {-xe - m, -0.08f, -10.35f}, {xe + m, 0.02f, -10.20f});
    caja(*pVereda_, {-xe - m, -0.08f, -12.60f}, {xe + m, 0.00f, -10.35f});
    caja(*pCesped_, {-xe - m, -0.14f, -t - m}, {xe + m, -0.05f, -12.60f});

    // Muros del pasillo, con un hueco por cada aula
    std::vector<Abertura> huecosAulas;
    for (int i = 0; i < P.aulasPorLado; ++i) {
        const float c = P.centroPuertaAula(i);
        huecosAulas.push_back({c - P.anchoPuerta * 0.5f, c + P.anchoPuerta * 0.5f, P.altoPuerta});
    }
    muroZ(-xi, -hw, 0.f, L, H, huecosAulas);
    muroZ(hw, xi, 0.f, L, H, huecosAulas);

    // Fachada con la puerta principal (cara exterior = fachada)
    std::vector<Abertura> huecoPrincipal;
    huecoPrincipal.push_back({-dP, dP, P.altoPuertaPrincipal});
    muroX(-t, 0.f, -xe, xe, H, huecoPrincipal, 5);

    // Muro del fondo, con salida de emergencia opcional
    std::vector<Abertura> huecoFondo;
    if (P.salidaEmergencia) huecoFondo.push_back({-dE, dE, P.altoPuerta});
    muroX(L, L + t, -xe, xe, H, huecoFondo, 4);

    // Muros exteriores laterales con ventanas
    std::vector<Abertura> ventanas;
    for (int i = 0; i < P.aulasPorLado; ++i) {
        const float zF = P.zFrenteAula(i), largo = P.zFondoAula(i) - zF;
        const int nv = std::max(0, P.ventanasPorAula);
        for (int k = 0; k < nv; ++k) {
            const float zw = zF + largo * (static_cast<float>(k) + 0.5f) / static_cast<float>(nv);
            ventanas.push_back({zw - P.anchoVentana * 0.5f, zw + P.anchoVentana * 0.5f,
                                P.alturaVentana, P.alturaAntepecho});
        }
    }
    muroZ(-xe, -xo, -t, L + t, H, ventanas, 1);
    muroZ(xo, xe, -t, L + t, H, ventanas, 0);
    for (const Abertura& v : ventanas) {
        ventanaZ(-(xo + xe) * 0.5f, v.inicio, v.fin, v.base, v.alto);
        ventanaZ((xo + xe) * 0.5f, v.inicio, v.fin, v.base, v.alto);
    }

    // Divisiones entre aulas
    for (int i = 1; i < P.aulasPorLado; ++i) {
        const float z = P.largoAula * i;
        muroX(z - t * 0.5f, z + t * 0.5f, -xo, -xi, H, sinHuecos);
        muroX(z - t * 0.5f, z + t * 0.5f, xi, xo, H, sinHuecos);
    }

    // Puertas de aula abiertas hacia dentro del aula
    for (int i = 0; i < P.aulasPorLado; ++i) {
        const float zi = P.centroPuertaAula(i) - P.anchoPuerta * 0.5f;
        caja(*pPuerta_, {-xi - P.anchoPuerta, 0.f, zi}, {-xi, P.altoPuerta, zi + 0.05f});
        caja(*pPuerta_, {xi, 0.f, zi}, {xi + P.anchoPuerta, P.altoPuerta, zi + 0.05f});
    }

    // Puerta principal: dos hojas de vidrio abiertas hacia afuera
    const float b = 0.05f;
    hojaVidrio(-dP, -dP + b, -t - dP, -t, P.altoPuertaPrincipal, true);
    hojaVidrio(dP - b, dP, -t - dP, -t, P.altoPuertaPrincipal, true);
    // Salida de emergencia: dos hojas abiertas hacia afuera
    if (P.salidaEmergencia) {
        hojaVidrio(-dE, -dE + b, L + t, L + t + dE, P.altoPuerta, true);
        hojaVidrio(dE - b, dE, L + t, L + t + dE, P.altoPuerta, true);
    }
}

// ---------------------------------------------------------------------------
// Mobiliario
// ---------------------------------------------------------------------------

void Edificio::cajaSolida(Parte& p, glm::vec3 mn, glm::vec3 mx) {
    caja(p, mn, mx);
    colisiones_.push_back({mn, mx});
}

// Caja en coordenadas de aula: u desde el muro del pasillo, v desde el muro frontal.
void Edificio::cajaLocal(Parte* p, int lado, float zF, float u0, float u1, float y0, float y1,
                         float v0, float v1, bool colision) {
    const float xi = plano_.anchoPasillo * 0.5f + plano_.grosorMuro;
    const float xa = static_cast<float>(lado) * (xi + u0), xb = static_cast<float>(lado) * (xi + u1);
    const glm::vec3 mn(std::min(xa, xb), y0, zF + v0), mx(std::max(xa, xb), y1, zF + v1);
    if (p) caja(*p, mn, mx);
    if (colision) colisiones_.push_back({mn, mx});
}

// Pupitre: asiento, respaldo, paleta delante (hacia la pizarra) y patas de metal.
void Edificio::pupitre(int lado, float zF, float u, float v) {
    auto B = [&](Parte& p, float u0, float u1, float y0, float y1, float v0, float v1) {
        cajaLocal(&p, lado, zF, u0, u1, y0, y1, v0, v1, false);
    };
    B(*pPupMad_, u - 0.20f, u + 0.20f, 0.43f, 0.47f, v - 0.20f, v + 0.20f);  // asiento
    B(*pPupMad_, u - 0.19f, u + 0.19f, 0.47f, 0.85f, v + 0.19f, v + 0.22f);  // respaldo
    B(*pPupMad_, u - 0.24f, u + 0.24f, 0.72f, 0.75f, v - 0.47f, v - 0.07f);  // paleta
    for (float du : {-0.17f, 0.17f})
        for (float dv : {-0.17f, 0.17f})
            B(*pPupMet_, u + du - 0.015f, u + du + 0.015f, 0.f, 0.43f, v + dv - 0.015f,
              v + dv + 0.015f);
    for (float du : {-0.22f, 0.22f})
        B(*pPupMet_, u + du - 0.015f, u + du + 0.015f, 0.f, 0.72f, v - 0.465f, v - 0.435f);
    cajaLocal(nullptr, lado, zF, u - 0.25f, u + 0.25f, 0.f, 0.9f, v - 0.48f, v + 0.22f, true);
}

void Edificio::amueblarAula(int i, int lado) {
    const PlanoEdificio& P = plano_;
    const float zF = P.zFrenteAula(i);
    const float largo = P.zFondoAula(i) - zF;
    const float prof = P.profundidadAula;
    const float xi = P.anchoPasillo * 0.5f + P.grosorMuro;
    const float s = static_cast<float>(lado);

    // Pizarra centrada en el muro frontal
    cajaLocal(pPizarra_, lado, zF, prof * 0.5f - 1.8f, prof * 0.5f + 1.8f, 1.0f, 2.2f, 0.005f,
              0.035f, false);
    // Dos armarios en las esquinas del muro frontal
    cajaLocal(pArmario_, lado, zF, 0.05f, 0.95f, 0.f, 1.9f, 0.05f, 0.55f, true);
    cajaLocal(pArmario_, lado, zF, prof - 0.95f, prof - 0.05f, 0.f, 1.9f, 0.05f, 0.55f, true);
    // Tacho en la esquina del fondo, junto al pasillo
    tacho(s * (xi + 0.35f), zF + largo - 0.35f);

    // Pupitres mirando a la pizarra
    const int filas = std::max(1, P.pupitresFilas), cols = std::max(1, P.pupitresColumnas);
    const float du = cols > 1 ? (prof - 3.1f) / static_cast<float>(cols - 1) : 0.f;
    const float dv = filas > 1 ? (largo - 3.4f) / static_cast<float>(filas - 1) : 0.f;
    for (int r = 0; r < filas; ++r)
        for (int c = 0; c < cols; ++c)
            pupitre(lado, zF, 1.5f + du * static_cast<float>(c), 2.4f + dv * static_cast<float>(r));
}

// Banca larga de madera pegada al muro del pasillo, centrada en z = zc
void Edificio::banca(int lado, float zc) {
    const float hw = plano_.anchoPasillo * 0.5f, f = static_cast<float>(lado);
    auto B = [&](float d0, float d1, float y0, float y1, float z0, float z1) {
        const float xa = f * (hw - d0), xb = f * (hw - d1);  // d = distancia al muro
        caja(*pBanca_, {std::min(xa, xb), y0, z0}, {std::max(xa, xb), y1, z1});
    };
    B(0.00f, 0.45f, 0.43f, 0.47f, zc - 0.9f, zc + 0.9f);    // asiento
    B(0.00f, 0.05f, 0.47f, 0.95f, zc - 0.9f, zc + 0.9f);    // respaldo
    B(0.00f, 0.45f, 0.00f, 0.43f, zc - 0.90f, zc - 0.86f);  // laterales
    B(0.00f, 0.45f, 0.00f, 0.43f, zc + 0.86f, zc + 0.90f);
    const float xa = f * hw, xb = f * (hw - 0.45f);
    colisiones_.push_back({{std::min(xa, xb), 0.f, zc - 0.9f}, {std::max(xa, xb), 0.95f, zc + 0.9f}});
}

void Edificio::tacho(float x, float z) {
    cilindro(*pTacho_, x, z, 0.17f, 0.f, 0.50f, 12);
}

void Edificio::construirMobiliario() {
    const PlanoEdificio& P = plano_;
    const float hw = P.anchoPasillo * 0.5f, L = P.largoPasillo();

    for (int i = 0; i < P.aulasPorLado; ++i) {
        amueblarAula(i, -1);
        amueblarAula(i, +1);
    }
    // Bancas del pasillo entre puertas
    for (int i = 1; i < P.aulasPorLado; ++i) {
        banca(-1, P.largoAula * static_cast<float>(i));
        banca(+1, P.largoAula * static_cast<float>(i));
    }
    // Tachos y un armario en el pasillo
    tacho(hw - 0.30f, 1.2f);
    tacho(-hw + 0.30f, L - 1.2f);
    if (P.aulasPorLado >= 2) {
        const float z = P.centroPuertaAula(1) + 2.0f;
        cajaSolida(*pArmario_, {-hw, 0.f, z - 0.6f}, {-hw + 0.5f, 1.9f, z + 0.6f});
    }
}

void Edificio::crearSenales() {
    for (const Senal& s : plano_.senales()) {
        Parte* p = nuevaParte(s.nombre, s.archivo, s.color, 1.0f,
                              s.recorte ? Modo::Recorte : Modo::Opaco);
        // Si edificio.txt ya pidió otro archivo para este cartel, se aplica ahora
        for (const auto& pen : pendientes_) {
            if (pen.nombre != s.nombre) continue;
            p->archivo = pen.archivo;
            std::istringstream ss(pen.linea);
            std::string tipo, nombre, archivo;
            ss >> tipo >> nombre >> archivo;
            aplicarOpciones(*p, ss);
        }
        quadDecal(*p, s.centro, s.normal, s.ancho, s.alto);
    }
    pendientes_.clear();
}

// ---------------------------------------------------------------------------
// OpenGL
// ---------------------------------------------------------------------------

void Edificio::subirMallas() {
    for (auto& up : partes_) {
        Parte& p = *up;
        if (p.indices.empty()) continue;
        glGenVertexArrays(1, &p.vao);
        glGenBuffers(1, &p.vbo);
        glGenBuffers(1, &p.ebo);
        glBindVertexArray(p.vao);
        glBindBuffer(GL_ARRAY_BUFFER, p.vbo);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(p.vertices.size() * sizeof(float)),
                     p.vertices.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, p.ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(p.indices.size() * sizeof(unsigned)),
                     p.indices.data(), GL_STATIC_DRAW);
        const GLsizei stride = 8 * sizeof(float);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(0));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<void*>(3 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<void*>(6 * sizeof(float)));
        glBindVertexArray(0);
    }
}

void Edificio::cargarTexturas() {
    for (auto& p : partes_) {
        if (p->indices.empty()) continue;
        p->textura = Textura::cargar(p->archivo);  // 0 si no existe: se usa el color base
    }
}

void Edificio::dibujar(const glm::mat4& vista, const glm::mat4& proyeccion,
                       const glm::vec3& posCamara, const glm::vec3& dirLuz,
                       const glm::vec3& colorLuz, const std::vector<LuzPuntual>& luces,
                       float intensidadAmbiente, bool mostrarTecho) const {
    glUseProgram(programa_);
    auto loc = [&](const char* n) { return glGetUniformLocation(programa_, n); };
    glUniformMatrix4fv(loc("model"), 1, GL_FALSE, glm::value_ptr(glm::mat4(1.0f)));
    glUniformMatrix4fv(loc("view"), 1, GL_FALSE, glm::value_ptr(vista));
    glUniformMatrix4fv(loc("projection"), 1, GL_FALSE, glm::value_ptr(proyeccion));
    glUniform3fv(loc("camaraPos"), 1, glm::value_ptr(posCamara));
    glUniform3fv(loc("luzDir"), 1, glm::value_ptr(dirLuz));
    glUniform3fv(loc("luzColor"), 1, glm::value_ptr(colorLuz));
    glUniform1f(loc("intensidadAmbiente"), intensidadAmbiente);
    const int nLuces = std::min<int>(static_cast<int>(luces.size()), 8);
    glUniform1i(loc("uNumLuces"), nLuces);
    if (nLuces > 0) {
        std::vector<glm::vec3> pos(nLuces), col(nLuces);
        std::vector<float> rad(nLuces);
        for (int i = 0; i < nLuces; ++i) {
            pos[i] = luces[i].posicion;
            col[i] = luces[i].color;
            rad[i] = luces[i].radio;
        }
        glUniform3fv(loc("uLuzPos"), nLuces, glm::value_ptr(pos[0]));
        glUniform3fv(loc("uLuzColor"), nLuces, glm::value_ptr(col[0]));
        glUniform1fv(loc("uLuzRadio"), nLuces, rad.data());
    }
    glUniform1i(loc("textura0"), 0);
    glActiveTexture(GL_TEXTURE0);

    for (int pasada = 0; pasada < 2; ++pasada) {  // 0: opacas y recortadas, 1: mezcla (vidrio)
        if (pasada == 1) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
        }
        for (const auto& up : partes_) {
            const Parte& p = *up;
            if (!mostrarTecho && &p == pTecho_) continue;
            if (p.indices.empty() || (p.modo == Modo::Mezcla) != (pasada == 1)) continue;
            glUniform3fv(loc("colorBase"), 1, glm::value_ptr(p.color));
            glUniform1i(loc("usaTextura"), p.textura ? 1 : 0);
            glUniform1i(loc("modoAlpha"), static_cast<int>(p.modo));
            glBindTexture(GL_TEXTURE_2D, p.textura);
            glBindVertexArray(p.vao);
            glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(p.indices.size()), GL_UNSIGNED_INT,
                           nullptr);
        }
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glBindVertexArray(0);
    glUseProgram(0);
}
