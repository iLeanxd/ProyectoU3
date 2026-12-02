#include "Navegacion.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>

static float distancia(const glm::vec3& a, const glm::vec3& b) { return glm::length(a - b); }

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

    const int zona = g.agregar("zona_segura", p.zonaSegura());
    const int puerta = g.agregar("puerta_principal", glm::vec3(0.f, 0.f, -p.grosorMuro * 0.5f));
    g.unir(zona, puerta);

    // Eje del pasillo: entrada, una parada frente a cada puerta de aula y el fondo
    std::vector<int> eje;
    eje.push_back(g.agregar("pasillo_entrada", glm::vec3(0.f, 0.f, 1.5f)));
    for (int i = 0; i < p.aulasPorLado; ++i)
        eje.push_back(g.agregar("pasillo_" + std::to_string(i + 1),
                                glm::vec3(0.f, 0.f, p.centroPuertaAula(i))));
    eje.push_back(g.agregar("pasillo_fondo", glm::vec3(0.f, 0.f, L - 1.5f)));
    g.unir(puerta, eje.front());
    for (size_t k = 1; k < eje.size(); ++k) g.unir(eje[k - 1], eje[k]);

    // Puertas de aula: nodo en la puerta y otro 0,9 m dentro del aula
    for (const Conexion& c : p.conexiones()) {
        if (c.nombre.rfind("puerta_aula_", 0) != 0) continue;
        const float signo = c.centro.x < 0.f ? -1.f : 1.f;
        const int nPuerta = g.agregar(c.nombre, c.centro);
        const int nAula = g.agregar(c.hasta, glm::vec3(c.centro.x + signo * 0.9f, 0.f, c.centro.z));
        // se une al nodo del eje que tenga la misma z
        int mejor = eje.front();
        for (int e : eje)
            if (std::fabs(g.posicion(e).z - c.centro.z) < std::fabs(g.posicion(mejor).z - c.centro.z))
                mejor = e;
        g.unir(mejor, nPuerta);
        g.unir(nPuerta, nAula);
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

std::vector<glm::vec3> GrafoNavegacion::camino(const glm::vec3& desde,
                                               const std::string& destino) const {
    const int inicio = masCercano(desde), meta = indice(destino);
    if (inicio < 0 || meta < 0) return {};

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
        for (int v : nodos_[static_cast<size_t>(actual)].vecinos) {
            const float nuevo = g[static_cast<size_t>(actual)] +
                                distancia(nodos_[static_cast<size_t>(actual)].pos, nodos_[static_cast<size_t>(v)].pos);
            if (nuevo < g[static_cast<size_t>(v)]) {
                g[static_cast<size_t>(v)] = nuevo;
                previo[static_cast<size_t>(v)] = actual;
                abiertos.push({nuevo + distancia(nodos_[static_cast<size_t>(v)].pos, nodos_[static_cast<size_t>(meta)].pos), v});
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
