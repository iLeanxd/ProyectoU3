#include "Navegacion.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>

static float distancia(const glm::vec3& a, const glm::vec3& b) { return glm::length(a - b); }

static bool segmentoTocaCajaXZ(const glm::vec3& a, const glm::vec3& b, const CajaAABB& c, float margen) {
    if (c.max.y < 0.30f) return false;
    const float minX = c.min.x - margen, maxX = c.max.x + margen;
    const float minZ = c.min.z - margen, maxZ = c.max.z + margen;

    float t0 = 0.0f, t1 = 1.0f;
    const float dx = b.x - a.x;
    const float dz = b.z - a.z;
    auto clip = [&](float p, float q) {
        if (std::fabs(p) < 1e-6f) return q >= 0.0f;
        const float r = q / p;
        if (p < 0.0f) {
            if (r > t1) return false;
            if (r > t0) t0 = r;
        } else {
            if (r < t0) return false;
            if (r < t1) t1 = r;
        }
        return true;
    };
    return clip(-dx, a.x - minX) && clip(dx, maxX - a.x) &&
           clip(-dz, a.z - minZ) && clip(dz, maxZ - a.z);
}

int GrafoNavegacion::agregar(const std::string& nombre, const glm::vec3& pos) {
    nodos_.push_back({nombre, pos, {}});
    return static_cast<int>(nodos_.size()) - 1;
}

void GrafoNavegacion::unir(int a, int b) {
    nodos_[static_cast<size_t>(a)].vecinos.push_back(b);
    nodos_[static_cast<size_t>(b)].vecinos.push_back(a);
}

GrafoNavegacion GrafoNavegacion::desdePlano(const PlanoEdificio& p) {
    GrafoNavegacion g;
    const float L = p.largoPasillo();

    const int zona = g.agregar("zona_segura", glm::vec3(-3.0f, 0.f, -p.zonaSeguraDist - 1.4f));
    const int zonaEste = g.agregar("zona_segura_este", glm::vec3(3.5f, 0.f, -p.zonaSeguraDist - 1.4f));
    const int puerta = g.agregar("puerta_principal", glm::vec3(0.f, 0.f, -p.grosorMuro * 0.5f));
    g.unir(zona, puerta);
    g.unir(zonaEste, puerta);

    // Eje del pasillo: entrada, una parada frente a cada puerta de aula y el fondo
    std::vector<int> eje;
    eje.push_back(g.agregar("pasillo_entrada", glm::vec3(0.f, 0.f, 1.5f)));
    for (int i = 0; i < p.aulasPorLado; ++i)
        eje.push_back(g.agregar("pasillo_" + std::to_string(i + 1),
                                glm::vec3(0.f, 0.f, p.centroPuertaAula(i))));
    eje.push_back(g.agregar("pasillo_fondo", glm::vec3(0.f, 0.f, L - 1.5f)));
    g.unir(puerta, eje.front());
    for (size_t k = 1; k < eje.size(); ++k) g.unir(eje[k - 1], eje[k]);

    if (p.salidaEmergencia) {
        const int salidaPost = g.agregar("salida_emergencia", glm::vec3(0.f, 0.f, L + p.grosorMuro * 0.5f));
        const int zonaPost = g.agregar("zona_segura_posterior", glm::vec3(0.f, 0.f, L + 5.0f));
        g.unir(eje.back(), salidaPost);
        g.unir(salidaPost, zonaPost);
    } else {
        const int zonaPost = g.agregar("zona_segura_posterior", glm::vec3(3.5f, 0.f, -p.zonaSeguraDist - 1.4f));
        g.unir(puerta, zonaPost);
    }

    // Puertas de aula: nodo en la puerta, entrada interior (pasando la hoja abierta) y frente del aula
    for (const Conexion& c : p.conexiones()) {
        if (c.nombre.rfind("puerta_aula_", 0) != 0) continue;
        const float signo = c.centro.x < 0.f ? -1.f : 1.f;
        const float xi = p.anchoPasillo * 0.5f + p.grosorMuro;
        const int nPuerta = g.agregar(c.nombre, c.centro);
        const int nAula = g.agregar(c.hasta, glm::vec3(signo * (xi + 1.12f), 0.f, c.centro.z));
        // se une al nodo del eje que tenga la misma z
        int mejor = eje.front();
        for (int e : eje)
            if (std::fabs(g.posicion(e).z - c.centro.z) < std::fabs(g.posicion(mejor).z - c.centro.z))
                mejor = e;
        g.unir(mejor, nPuerta);
        g.unir(nPuerta, nAula);

        // Número de aula (1..aulasPorLado) a partir del nombre "aula_O1" / "aula_E1"
        int idxAula = 0;
        if (c.hasta.size() > 6) {
            idxAula = std::max(0, std::atoi(c.hasta.substr(6).c_str()) - 1);
        }
        const float zFrente = p.zFrenteAula(idxAula) + 1.25f;
        const int nFrente = g.agregar(c.hasta + "_frente",
                                      glm::vec3(signo * (xi + 1.12f), 0.f, zFrente));
        const int nPizarra = g.agregar(c.hasta + "_pizarra",
                                       glm::vec3(signo * (xi + p.profundidadAula * 0.5f), 0.f, zFrente));
        g.unir(nAula, nFrente);
        g.unir(nFrente, nPizarra);
    }
    return g;
}

int GrafoNavegacion::indice(const std::string& nombre) const {
    for (size_t i = 0; i < nodos_.size(); ++i)
        if (nodos_[i].nombre == nombre) return static_cast<int>(i);
    return -1;
}

int GrafoNavegacion::masCercano(const glm::vec3& p) const {
    int mejor = -1;
    float dMejor = std::numeric_limits<float>::max();
    for (size_t i = 0; i < nodos_.size(); ++i) {
        const float d = distancia(nodos_[i].pos, p);
        if (d < dMejor) {
            dMejor = d;
            mejor = static_cast<int>(i);
        }
    }
    return mejor;
}

bool GrafoNavegacion::puntoBloqueado(const glm::vec3& p, float margen) const {
    for (const CajaAABB& c : obstaculos_) {
        if (c.max.y < 0.30f) continue;
        if (p.x >= c.min.x - margen && p.x <= c.max.x + margen &&
            p.z >= c.min.z - margen && p.z <= c.max.z + margen) {
            return true;
        }
    }
    return false;
}

bool GrafoNavegacion::segmentoBloqueado(const glm::vec3& a, const glm::vec3& b, float margen) const {
    for (const CajaAABB& c : obstaculos_) {
        if (segmentoTocaCajaXZ(a, b, c, margen)) return true;
    }
    return false;
}

int GrafoNavegacion::masCercanoLibre(const glm::vec3& p) const {
    int mejor = -1;
    float dMejor = std::numeric_limits<float>::max();
    for (size_t i = 0; i < nodos_.size(); ++i) {
        if (puntoBloqueado(nodos_[i].pos, 0.25f) || segmentoBloqueado(p, nodos_[i].pos, 0.20f)) continue;
        const float d = distancia(nodos_[i].pos, p);
        if (d < dMejor) {
            dMejor = d;
            mejor = static_cast<int>(i);
        }
    }
    if (mejor >= 0) return mejor;
    for (size_t i = 0; i < nodos_.size(); ++i) {
        if (puntoBloqueado(nodos_[i].pos, 0.25f)) continue;
        const float d = distancia(nodos_[i].pos, p);
        if (d < dMejor) {
            dMejor = d;
            mejor = static_cast<int>(i);
        }
    }
    return masCercano(p);
}

std::vector<glm::vec3> GrafoNavegacion::camino(const glm::vec3& desde,
                                               const std::string& destino) const {
    const int inicio = obstaculos_.empty() ? masCercano(desde) : masCercanoLibre(desde);
    const int meta = indice(destino);
    if (inicio < 0 || meta < 0) return {};
    if (!obstaculos_.empty() && puntoBloqueado(nodos_[static_cast<size_t>(meta)].pos, 0.25f)) return {};

    const float inf = std::numeric_limits<float>::max();
    std::vector<float> g(nodos_.size(), inf);
    std::vector<int> previo(nodos_.size(), -1);
    using Par = std::pair<float, int>;  // (f = g + h, nodo)
    std::priority_queue<Par, std::vector<Par>, std::greater<Par>> abiertos;

    g[static_cast<size_t>(inicio)] = 0.f;
    abiertos.push({distancia(nodos_[static_cast<size_t>(inicio)].pos, nodos_[static_cast<size_t>(meta)].pos), inicio});
    while (!abiertos.empty()) {
        const int actual = abiertos.top().second;
        abiertos.pop();
        if (actual == meta) break;
        const glm::vec3& posActual = nodos_[static_cast<size_t>(actual)].pos;
        for (int v : nodos_[static_cast<size_t>(actual)].vecinos) {
            const glm::vec3& posVecino = nodos_[static_cast<size_t>(v)].pos;
            if (!obstaculos_.empty() &&
                (puntoBloqueado(posVecino, 0.25f) || segmentoBloqueado(posActual, posVecino, 0.25f))) {
                continue;
            }
            const float nuevo = g[static_cast<size_t>(actual)] + distancia(posActual, posVecino);
            if (nuevo < g[static_cast<size_t>(v)]) {
                g[static_cast<size_t>(v)] = nuevo;
                previo[static_cast<size_t>(v)] = actual;
                abiertos.push({nuevo + distancia(posVecino, nodos_[static_cast<size_t>(meta)].pos), v});
            }
        }
    }
    if (g[static_cast<size_t>(meta)] == inf) return {};

    std::vector<glm::vec3> ruta;
    for (int n = meta; n != -1; n = previo[static_cast<size_t>(n)]) ruta.push_back(nodos_[static_cast<size_t>(n)].pos);
    std::reverse(ruta.begin(), ruta.end());
    // Si el NPC ya pasó el primer nodo, no retrocede hasta él
    if (ruta.size() > 1 && distancia(desde, ruta[1]) < distancia(ruta[0], ruta[1])) ruta.erase(ruta.begin());
    return ruta;
}
