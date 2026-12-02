#pragma once
#include "Malla.h"
#include "CargadorModelo.h"
#include <memory>
#include <vector>
#include <glm/glm.hpp>

// Genera un personaje simple (cápsula + cabeza) cuando no hay modelo .glb.
// Así los NPC siempre se ven aunque falten los archivos de assets.
class MallaProcedural {
public:
    // Crea un humanoide muy simple (cuerpo + cabeza) del color indicado.
    // Escala aproximada de 1.7 m de alto.
    static std::vector<SubMallaCargada> crearPersonaje(const glm::vec3& colorCuerpo,
                                                       const glm::vec3& colorCabeza = glm::vec3(0.92f, 0.78f, 0.65f));
};
