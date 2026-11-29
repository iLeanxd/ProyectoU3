#pragma once
#include <memory>
#include <string>
#include <vector>
#include "render/Malla.h"

struct SubMallaCargada {
    std::string nombre;
    std::shared_ptr<Malla> malla;
};

class CargadorModelo {
public:
    // Importa un archivo 3D (.glb, .gltf, .obj, .fbx) y devuelve sus mallas listas para renderizar
    static std::vector<SubMallaCargada> cargar(const std::string& rutaArchivo);
};