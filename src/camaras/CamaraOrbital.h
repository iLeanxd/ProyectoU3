#pragma once
#include "Camara.h"

// Órbita alrededor de la zona (el pabellón). Gira sola.
// Botón derecho o A/D y W/S (o flechas) la orientan. Q aleja, Ctrl acerca, rueda del mouse también.
class CamaraOrbital : public Camara {
public:
    CamaraOrbital();
    void actualizar(GLFWwindow* ventana, double dt) override;

    void setObjetivo(const glm::vec3& o) { objetivo_ = o; }
    void setDistancia(float d) { distancia_ = d; }
    void acercar(float delta);

private:
    void recalcular();

    glm::vec3 objetivo_{0.0f, 1.6f, 12.0f};
    float yaw_ = 35.0f;
    float pitch_ = 32.0f;
    float distancia_ = 28.0f;
    float sensibilidad_ = 0.15f;
    bool arrastrando_ = false;
    double ultimoX_ = 0.0;
    double ultimoY_ = 0.0;
};
