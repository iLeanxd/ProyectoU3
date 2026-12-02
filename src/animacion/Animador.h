#pragma once
#include <assimp/scene.h>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <string>
#include <unordered_map>
#include <vector>

constexpr int MAX_HUESOS_SHADER = 100;

struct InfoHueso {
    int id = -1;
    glm::mat4 offset{1.0f};
};

class Animador {
public:
    Animador() = default;

    // Carga la primera animación y el mapa de huesos desde una escena Assimp ya leída
    bool cargarDesdeEscena(const aiScene* escena,
                           std::unordered_map<std::string, InfoHueso>& mapaHuesos,
                           int& contadorHuesos);

    // Avanza el reloj de la animación (en segundos) y recalcula las matrices finales
    void actualizar(double dt);

    // Reinicia al tiempo 0 (útil cuando el personaje se detiene)
    void reiniciar();

    bool tieneAnimacion() const { return !canales_.empty() && duracionSegundos_ > 0.0; }
    const std::vector<glm::mat4>& matricesHuesos() const { return matricesFinales_; }

private:
    struct ClavePos { double tiempo; glm::vec3 valor; };
    struct ClaveRot { double tiempo; glm::quat valor; };
    struct ClaveEsc { double tiempo; glm::vec3 valor; };

    struct CanalHueso {
        std::string nombre;
        std::vector<ClavePos> posiciones;
        std::vector<ClaveRot> rotaciones;
        std::vector<ClaveEsc> escalas;
    };

    struct NodoAnim {
        std::string nombre;
        glm::mat4 transformLocal{1.0f};
        std::vector<NodoAnim> hijos;
    };

    double ticksPorSegundo_ = 25.0;
    double duracionTicks_   = 0.0;
    double duracionSegundos_ = 0.0;
    double tiempoActual_    = 0.0;

    NodoAnim raiz_;
    bool tieneRaiz_ = false;
    glm::mat4 transformInversaRaiz_{1.0f};
    std::unordered_map<std::string, InfoHueso> huesos_;
    std::unordered_map<std::string, CanalHueso> canales_;
    std::vector<glm::mat4> matricesFinales_;

    static NodoAnim copiarNodo(const aiNode* nodo);
    glm::vec3 interpolarPos(const CanalHueso& c, double tick) const;
    glm::quat interpolarRot(const CanalHueso& c, double tick) const;
    glm::vec3 interpolarEsc(const CanalHueso& c, double tick) const;
    void recorrerNodo(const NodoAnim& nodo, const glm::mat4& transformPadre);
};