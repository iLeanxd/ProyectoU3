#pragma once
#include <GL/glew.h>
#include <string>

// Carga de texturas 2D con stb_image (un solo header, dominio público).
// Las texturas se guardan en una caché por ruta: pedir dos veces el mismo archivo
// devuelve el mismo identificador de OpenGL.
class Textura {
public:
    // Devuelve el id de la textura, o 0 si el archivo no existe o no se puede leer.
    static GLuint cargar(const std::string& ruta);
};
