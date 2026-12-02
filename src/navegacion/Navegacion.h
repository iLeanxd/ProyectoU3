#pragma once
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "../objetos/PlanoEdificio.h"
#include "../objetos/Edificio.h"

// Grafo de navegación del edificio: nodos en el eje del pasillo, frente a cada puerta de aula,
// justo dentro de cada aula, la puerta principal y la zona segura exterior.
// Se construye a partir del PlanoEdificio, así que sigue las medidas de edificio.txt.
class GrafoNavegacion {
public:
    static GrafoNavegacion desdePlano(const PlanoEdificio& plano);

    int indice(const std::string& nombre) const;  // -1 si no existe
    int masCercano(const glm::vec3& p) const;     // -1 si el grafo está vacío
    int masCercanoLibre(const glm::vec3& p) const;
    const glm::vec3& posicion(int i) const { return nodos_[static_cast<size_t>(i)].pos; }
    const std::string& nombre(int i) const { return nodos_[static_cast<size_t>(i)].nombre; }

    void establecerObstaculos(std::vector<CajaAABB> obs) { obstaculos_ = std::move(obs); }
    const std::vector<CajaAABB>& obstaculos() const { return obstaculos_; }
    bool puntoBloqueado(const glm::vec3& p, float margen = 0.25f) const;
    bool segmentoBloqueado(const glm::vec3& a, const glm::vec3& b, float margen = 0.25f) const;

    // A*: puntos a seguir desde 'desde' hasta el nodo 'destino'. Vacío si no hay camino.
    std::vector<glm::vec3> camino(const glm::vec3& desde, const std::string& destino) const;

private:
    struct Nodo {
        std::string nombre;
        glm::vec3 pos;
        std::vector<int> vecinos;
    };
    int agregar(const std::string& nombre, const glm::vec3& pos);
    void unir(int a, int b);

    std::vector<Nodo> nodos_;
    std::vector<CajaAABB> obstaculos_;
};
