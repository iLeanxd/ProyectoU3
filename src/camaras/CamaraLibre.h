#pragma once
#include "Camara.h"
#include <functional>

// WASD mueve, Espacio sube, Ctrl baja (eje vertical del mundo), Shift acelera.
// Botón derecho o flechas: rotación en X (pitch) y Y (yaw).
// Z/C o botón central: roll, el eje Z de la cámara.
class CamaraLibre : public Camara {
public:
    using Resolver = std::function<glm::vec3(const glm::vec3& desde, const glm::vec3& hasta)>;

    CamaraLibre();
    void actualizar(GLFWwindow* ventana, double dt) override;
    void establecerResolver(Resolver r) { resolver_ = std::move(r); }
    // Suelta el cursor si se cambia de cámara con el botón derecho pulsado.
    void soltarCursor(GLFWwindow* ventana);

private:
    void recalcularFrente();
    float yaw_ = -90.0f;     // -90° = mirando hacia -Z
    float pitch_ = -10.0f;
    float roll_ = 0.0f;      // rotación sobre el eje de mirada
    float velocidad_ = 4.0f;       // m/s
    float sensibilidad_ = 0.12f;
    bool  mirando_ = false;
    bool  rolando_ = false;
    double ultimoX_ = 0, ultimoY_ = 0;
    double ultimoRollX_ = 0;
    Resolver resolver_;
};
