#include "ObjetoMovible.h"

void ObjetoMovible::actualizar(double dt) {
    if (!activo_ || dt <= 0.0) return;

    float dtf = static_cast<float>(dt);
    glm::vec3 posAnterior = transform.posicion;
    glm::vec3 rotAnterior = transform.rotacionGrados;

    // Integración semi-implícita de Euler (físicamente consistente a paso fijo)
    velocidad_ += aceleracion_ * dtf;
    transform.posicion += velocidad_ * dtf;
    transform.rotacionGrados += velocidadAngular_ * dtf;

    // Detectar si hubo desplazamiento significativo para notificar al grafo de navegación
    glm::vec3 deltaPos = transform.posicion - posAnterior;
    glm::vec3 deltaRot = transform.rotacionGrados - rotAnterior;

    if (glm::dot(deltaPos, deltaPos) > 1e-6f ||
        glm::dot(deltaRot, deltaRot) > 1e-4f) {
        dirtyRuta_ = true;
    }
}