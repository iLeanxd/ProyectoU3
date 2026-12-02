#pragma once
#include <memory>
#include <string>
#include <vector>
#include "render/Malla.h"

class Animador;

// Textura de OpenGL que se libera sola
struct Textura {
    GLuint id = 0;
    Textura() = default;
    ~Textura() { if (id) glDeleteTextures(1, &id); }
    Textura(const Textura&) = delete;
    Textura& operator=(const Textura&) = delete;
};

struct MaterialCargado {
    glm::vec3 color{0.8f};
    std::shared_ptr<Textura> textura;   // nullptr si no tiene
};

struct SubMallaCargada {
    std::string nombre;
    std::shared_ptr<Malla> malla;
    MaterialCargado material{};
};

class CargadorModelo {
public:
    // Importa un archivo 3D y devuelve sus mallas listas para renderizar
    static std::vector<SubMallaCargada> cargar(const std::string& rutaArchivo);
    // aabbMin/aabbMax (opcional) reciben la caja del bind pose, para escalar el GLB a metros.
    static std::vector<SubMallaCargada> cargarAnimado(const std::string& rutaArchivo, Animador& animadorOut,
                                                       glm::vec3* aabbMin = nullptr,
                                                       glm::vec3* aabbMax = nullptr);
};
