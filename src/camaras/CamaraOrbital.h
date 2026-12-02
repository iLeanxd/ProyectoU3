#pragma once
#include "Camara.h"

// Órbita alrededor de la zona (el pabellón). Gira sola.
// Botón derecho o A/D y W/S (o flechas) la orientan. Q aleja, Ctrl acerca, rueda del mouse también.
class CamaraOrbital : public Camara {
public:
    CamaraOrbital();
    void actualizar(GLFWwindow* ventana, double dt) override;

    void setObjetivo(const glm::vec3& o) { objetivo_ = o; recalcular(); }
    void setDistancia(float d) { distancia_ = d; recalcular(); }
    void setLimitesDistancia(float minD, float maxD) { minDistancia_ = minD; maxDistancia_ = maxD; }
    void setAutoRotar(bool activo) { autoRotar_ = activo; }
    void setAngulos(float yawGrados, float pitchGrados) { yaw_ = yawGrados; pitch_ = pitchGrados; recalcular(); }
    void acercar(float delta);

private:
    void recalcular();

    glm::vec3 objetivo_{0.0f, 1.6f, 12.0f};
    float yaw_ = 35.0f;
    float pitch_ = 32.0f;
    float distancia_ = 28.0f;
    float minDistancia_ = 6.0f;
    float maxDistancia_ = 90.0f;
    bool autoRotar_ = true;
    float sensibilidad_ = 0.15f;
    bool arrastrando_ = false;
    double ultimoX_ = 0.0;
    double ultimoY_ = 0.0;
};
