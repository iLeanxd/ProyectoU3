#pragma once
#include <GL/glew.h>
#include <glm/glm.hpp>
#include <string>
#include <vector>

// Objeto inamovible: edificio de dos pisos con una textura por cara de pared.
// Crear despues de glewInit() y destruir antes de glfwTerminate().
class Edificio {
public:
    explicit Edificio(const std::string& rutaPlano = "config/escenarios/edificio.txt",
                      const std::string& carpetaTexturas = "Texturas/paredes");
    ~Edificio();
    Edificio(const Edificio&) = delete;
    Edificio& operator=(const Edificio&) = delete;

    void dibujar(const glm::mat4& vista, const glm::mat4& proyeccion,
                 const glm::vec3& posCamara,
                 const glm::vec3& dirLuz = glm::vec3(-0.4f, -1.0f, -0.6f),
                 const glm::vec3& colorLuz = glm::vec3(1.0f)) const;

private:
    struct Parte {
        GLuint vao = 0, vbo = 0, textura = 0;   // textura 0 = color plano
        GLsizei vertices = 0;
        glm::vec3 color{0.8f};
    };
    GLuint cargarTextura(const std::string& nombreSinExtension);

    std::vector<Parte> partes_;
    std::vector<GLuint> texturas_;
    std::string carpeta_;
    GLuint programa_ = 0;
};
