#pragma once
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "../objetos/PlanoEdificio.h"

// Grafo de navegación del edificio: nodos en el eje del pasillo, frente a cada puerta de aula,
// justo dentro de cada aula, la puerta principal y la zona segura exterior.
// Se construye a partir del PlanoEdificio, así que sigue las medidas de edificio.txt.
//
// Límite actual: dentro de las aulas solo hay un nodo junto a la puerta; los pupitres
// no están en el grafo, así que los NPC no recorren las filas (todavía).
class GrafoNavegacion {
public:
    static GrafoNavegacion desdePlano(const PlanoEdificio& plano);

    int indice(const std::string& nombre) const;  // -1 si no existe
    int masCercano(const glm::vec3& p) const;     // -1 si el grafo está vacío
    const glm::vec3& posicion(int i) const { return nodos_[static_cast<size_t>(i)].pos; }
    const std::string& nombre(int i) const { return nodos_[static_cast<size_t>(i)].nombre; }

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
};
