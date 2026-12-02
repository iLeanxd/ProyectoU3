#pragma once
#include <glm/glm.hpp>
#include <vector>

#include "../objetos/Edificio.h"

// Choque horizontal (círculo) contra las cajas del edificio.
// Se ignoran las losas (el piso) y las cajas que no cruzan la altura del cuerpo.
namespace Colisiones {

inline bool solapa(const CajaAABB& c, const glm::vec3& p, float radio, float y0, float y1) {
    if (c.max.y < 0.30f) return false;                 // piso, no es un obstáculo
    if (c.max.y < y0 || c.min.y > y1) return false;    // no llega a esta altura
    const float x = glm::clamp(p.x, c.min.x, c.max.x);
    const float z = glm::clamp(p.z, c.min.z, c.max.z);
    const float dx = p.x - x;
    const float dz = p.z - z;
    return dx * dx + dz * dz < radio * radio;
}

inline bool bloqueado(const std::vector<CajaAABB>& cajas, const glm::vec3& p,
                      float radio, float bajo, float alto) {
    const float y0 = p.y - bajo;
    const float y1 = p.y + alto;
    for (const CajaAABB& c : cajas)
        if (solapa(c, p, radio, y0, y1)) return true;
    return false;
}

// Intenta el movimiento completo y, si choca, se desliza por X, Z y Y.
// `bajo`/`alto` son la extensión del cuerpo respecto a la posición (hacia abajo / hacia arriba).
inline glm::vec3 deslizar(const std::vector<CajaAABB>& cajas, const glm::vec3& desde,
                          const glm::vec3& hasta, float radio, float bajo, float alto) {
    auto libre = [&](const glm::vec3& p) { return !bloqueado(cajas, p, radio, bajo, alto); };
    if (libre(hasta)) return hasta;

    glm::vec3 pos = desde;
    glm::vec3 soloX = pos;
    soloX.x = hasta.x;
    if (libre(soloX)) pos = soloX;

    glm::vec3 soloZ = pos;
    soloZ.z = hasta.z;
    if (libre(soloZ)) pos = soloZ;

    glm::vec3 soloY = pos;
    soloY.y = hasta.y;
    if (libre(soloY)) pos = soloY;
    return pos;
}

}  // namespace Colisiones
