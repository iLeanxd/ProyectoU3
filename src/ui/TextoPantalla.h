#pragma once
#include <GL/glew.h>
#include <string>
#include <vector>
#include <glm/glm.hpp>

// Renderizado de texto en pantalla con FreeType (HUD / chat de los NPC).
// Usa un atlas de glifos generado al iniciar.
class TextoPantalla {
public:
    TextoPantalla();
    ~TextoPantalla();

    // Carga una fuente TTF. Devuelve false si falla (sigue funcionando sin texto).
    bool cargarFuente(const std::string& rutaTtf, int pixelHeight = 28);

    // Dibuja una cadena en coordenadas de pantalla (origen arriba-izquierda, Y hacia abajo).
    void dibujar(const std::string& texto, float x, float y, float escala,
                 const glm::vec3& color) const;

    // Dibuja varias líneas apiladas hacia arriba desde (x, yBase).
    void dibujarLineas(const std::vector<std::string>& lineas, float x, float yBase,
                       float escala, const glm::vec3& color, float interlineado = 1.35f) const;

    int altoLinea() const { return altoLinea_; }

private:
    struct Glifo {
        GLuint textura = 0;
        int ancho = 0, alto = 0;
        int bearingX = 0, bearingY = 0;
        int advance = 0;
    };

    GLuint vao_ = 0, vbo_ = 0;
    GLuint programa_ = 0;
    GLint uProyeccion_ = -1, uTextoColor_ = -1;
    Glifo glifos_[256]{};         // Latin-1: ASCII + tildes y ñ
    int altoLinea_ = 28;
    bool listo_ = false;

    void crearPrograma();
};
