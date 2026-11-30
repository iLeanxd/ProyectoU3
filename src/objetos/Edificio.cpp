#include "Edificio.h"
#include "PlanoEdificio.h"

#include <glm/gtc/type_ptr.hpp>

#include <cstddef>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

#define STB_IMAGE_IMPLEMENTATION
#if __has_include(<stb_image.h>)
#include <stb_image.h>
#else
#include <stb/stb_image.h>
#endif

namespace {

GLuint compilar(GLenum tipo, const std::string& ruta) {
    std::ifstream f(ruta);
    if (!f) throw std::runtime_error("No se pudo abrir " + ruta);
    std::stringstream ss;
    ss << f.rdbuf();
    const std::string codigo = ss.str();
    const char* fuente = codigo.c_str();

    GLuint s = glCreateShader(tipo);
    glShaderSource(s, 1, &fuente, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        throw std::runtime_error(ruta + ": " + log);
    }
    return s;
}

}  // namespace

Edificio::Edificio(const std::string& rutaPlano, const std::string& carpetaTexturas)
    : carpeta_(carpetaTexturas) {
    PlanoEdificio plano;
    plano.cargar(rutaPlano);

    GLuint vs = compilar(GL_VERTEX_SHADER, "Shaders/basicos/phong.vert");
    GLuint fs = compilar(GL_FRAGMENT_SHADER, "Shaders/basicos/phong.frag");
    programa_ = glCreateProgram();
    glAttachShader(programa_, vs);
    glAttachShader(programa_, fs);
    glLinkProgram(programa_);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(programa_, GL_LINK_STATUS, &ok);
    if (!ok) throw std::runtime_error("No se pudo enlazar el shader del edificio");

    const GLuint defecto = cargarTextura("defecto");
    const GLuint suelo = cargarTextura("piso");

    for (const auto& [nombre, datos] : plano.generar()) {
        Parte parte;
        parte.vertices = static_cast<GLsizei>(datos.size());
        if (nombre == "canto") {
            parte.color = {0.55f, 0.55f, 0.58f};
        } else if (nombre == "piso") {
            parte.color = {0.62f, 0.56f, 0.48f};
            parte.textura = suelo;
        } else {
            parte.color = {0.85f, 0.82f, 0.74f};
            parte.textura = cargarTextura(nombre);
            if (!parte.textura) parte.textura = defecto;
        }

        glGenVertexArrays(1, &parte.vao);
        glGenBuffers(1, &parte.vbo);
        glBindVertexArray(parte.vao);
        glBindBuffer(GL_ARRAY_BUFFER, parte.vbo);
        glBufferData(GL_ARRAY_BUFFER, datos.size() * sizeof(VerticeEdificio), datos.data(),
                     GL_STATIC_DRAW);
        const GLsizei paso = sizeof(VerticeEdificio);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, paso,
                              reinterpret_cast<void*>(offsetof(VerticeEdificio, x)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, paso,
                              reinterpret_cast<void*>(offsetof(VerticeEdificio, nx)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, paso,
                              reinterpret_cast<void*>(offsetof(VerticeEdificio, u)));
        partes_.push_back(parte);
    }
    glBindVertexArray(0);
}

GLuint Edificio::cargarTextura(const std::string& nombre) {
    stbi_set_flip_vertically_on_load(1);
    for (const char* ext : {".jpg", ".jpeg", ".png", ".JPG"}) {
        const std::string ruta = carpeta_ + "/" + nombre + ext;
        int ancho = 0, alto = 0, canales = 0;
        unsigned char* pixeles = stbi_load(ruta.c_str(), &ancho, &alto, &canales, 3);
        if (!pixeles) continue;

        GLuint t = 0;
        glGenTextures(1, &t);
        glBindTexture(GL_TEXTURE_2D, t);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, ancho, alto, 0, GL_RGB, GL_UNSIGNED_BYTE, pixeles);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        stbi_image_free(pixeles);
        texturas_.push_back(t);
        std::cout << "Textura cargada: " << ruta << '\n';
        return t;
    }
    return 0;
}

void Edificio::dibujar(const glm::mat4& vista, const glm::mat4& proyeccion,
                       const glm::vec3& posCamara, const glm::vec3& dirLuz,
                       const glm::vec3& colorLuz) const {
    glUseProgram(programa_);
    glUniformMatrix4fv(glGetUniformLocation(programa_, "uVista"), 1, GL_FALSE, glm::value_ptr(vista));
    glUniformMatrix4fv(glGetUniformLocation(programa_, "uProyeccion"), 1, GL_FALSE,
                       glm::value_ptr(proyeccion));
    // La geometria ya esta en coordenadas de mundo: M = identidad
    const glm::mat4 modelo(1.0f);
    glUniformMatrix4fv(glGetUniformLocation(programa_, "uModelo"), 1, GL_FALSE, glm::value_ptr(modelo));
    glUniform3fv(glGetUniformLocation(programa_, "uPosCamara"), 1, glm::value_ptr(posCamara));
    glUniform3fv(glGetUniformLocation(programa_, "uDirLuz"), 1, glm::value_ptr(dirLuz));
    glUniform3fv(glGetUniformLocation(programa_, "uColorLuz"), 1, glm::value_ptr(colorLuz));
    glUniform1i(glGetUniformLocation(programa_, "uCuadricula"), 0);
    glUniform1f(glGetUniformLocation(programa_, "uAmbienteExtra"), 0.30f);
    glUniform1i(glGetUniformLocation(programa_, "uTextura"), 0);
    const GLint uColor = glGetUniformLocation(programa_, "uColor");
    const GLint uUsa = glGetUniformLocation(programa_, "uUsaTextura");

    glActiveTexture(GL_TEXTURE0);
    for (const Parte& p : partes_) {
        glUniform3fv(uColor, 1, glm::value_ptr(p.color));
        glUniform1i(uUsa, p.textura != 0);
        glBindTexture(GL_TEXTURE_2D, p.textura);
        glBindVertexArray(p.vao);
        glDrawArrays(GL_TRIANGLES, 0, p.vertices);
    }
    glBindVertexArray(0);
}

Edificio::~Edificio() {
    for (Parte& p : partes_) {
        glDeleteBuffers(1, &p.vbo);
        glDeleteVertexArrays(1, &p.vao);
    }
    if (!texturas_.empty())
        glDeleteTextures(static_cast<GLsizei>(texturas_.size()), texturas_.data());
    glDeleteProgram(programa_);
}
