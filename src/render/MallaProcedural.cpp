#include "MallaProcedural.h"
#include <cmath>
#include <vector>

namespace {

void agregarCilindro(std::vector<Vertice>& verts, std::vector<unsigned>& idx,
                     float radio, float y0, float y1, int segmentos) {
    const size_t base = verts.size();
    for (int i = 0; i <= segmentos; ++i) {
        float a = float(i) / segmentos * 6.2831853f;
        float x = std::cos(a) * radio;
        float z = std::sin(a) * radio;
        glm::vec3 n = glm::normalize(glm::vec3(x, 0.f, z));
        Vertice v0, v1;
        v0.posicion = {x, y0, z}; v0.normal = n; v0.uv = {float(i)/segmentos, 0.f};
        v1.posicion = {x, y1, z}; v1.normal = n; v1.uv = {float(i)/segmentos, 1.f};
        verts.push_back(v0);
        verts.push_back(v1);
    }
    for (int i = 0; i < segmentos; ++i) {
        unsigned a = static_cast<unsigned>(base + i * 2);
        unsigned b = a + 1;
        unsigned c = a + 2;
        unsigned d = a + 3;
        idx.push_back(a); idx.push_back(c); idx.push_back(b);
        idx.push_back(b); idx.push_back(c); idx.push_back(d);
    }
}

void agregarEsfera(std::vector<Vertice>& verts, std::vector<unsigned>& idx,
                   float radio, float cy, int segmentos, int anillos) {
    const size_t base = verts.size();
    for (int y = 0; y <= anillos; ++y) {
        float v = float(y) / anillos;
        float phi = v * 3.14159265f;
        for (int x = 0; x <= segmentos; ++x) {
            float u = float(x) / segmentos;
            float theta = u * 6.2831853f;
            float sx = std::sin(phi) * std::cos(theta);
            float sy = std::cos(phi);
            float sz = std::sin(phi) * std::sin(theta);
            Vertice vert;
            vert.posicion = {sx * radio, cy + sy * radio, sz * radio};
            vert.normal   = {sx, sy, sz};
            vert.uv       = {u, v};
            verts.push_back(vert);
        }
    }
    for (int y = 0; y < anillos; ++y) {
        for (int x = 0; x < segmentos; ++x) {
            unsigned i0 = static_cast<unsigned>(base + y * (segmentos + 1) + x);
            unsigned i1 = i0 + static_cast<unsigned>(segmentos + 1);
            idx.push_back(i0); idx.push_back(i1); idx.push_back(i0 + 1);
            idx.push_back(i0 + 1); idx.push_back(i1); idx.push_back(i1 + 1);
        }
    }
}

}  // namespace

std::vector<SubMallaCargada> MallaProcedural::crearPersonaje(const glm::vec3& colorCuerpo,
                                                             const glm::vec3& colorCabeza) {
    std::vector<SubMallaCargada> partes;

    // Cuerpo
    {
        std::vector<Vertice> v;
        std::vector<unsigned> i;
        agregarCilindro(v, i, 0.22f, 0.05f, 1.15f, 14);
        SubMallaCargada p;
        p.nombre = "cuerpo";
        p.malla = std::make_shared<Malla>(v, i);
        p.material.color = colorCuerpo;
        partes.push_back(std::move(p));
    }
    // Cabeza
    {
        std::vector<Vertice> v;
        std::vector<unsigned> i;
        agregarEsfera(v, i, 0.17f, 1.35f, 14, 10);
        SubMallaCargada p;
        p.nombre = "cabeza";
        p.malla = std::make_shared<Malla>(v, i);
        p.material.color = colorCabeza;
        partes.push_back(std::move(p));
    }
    return partes;
}
