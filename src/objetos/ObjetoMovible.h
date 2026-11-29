#pragma once
#include "ObjetoEscena.h"
#include <glm/glm.hpp>

// Geometría dinámica: personajes, objeto de cámara, obstáculos dinámicos, luces de emergencia.
// Se actualiza en cada paso fijo de simulación (60 Hz) y dispara recálculo de rutas si cambia.
class ObjetoMovible : public ObjetoEscena {
public:
    using ObjetoEscena::ObjetoEscena;
    virtual ~ObjetoMovible() = default;

    void actualizar(double dt) override;

    // Cinemática física
    void establecerVelocidad(const glm::vec3& vel) { velocidad_ = vel; }
    void establecerAceleracion(const glm::vec3& acel) { aceleracion_ = acel; }
    void establecerVelocidadAngular(const glm::vec3& velAng) { velocidadAngular_ = velAng; }

    const glm::vec3& velocidad() const { return velocidad_; }
    const glm::vec3& aceleracion() const { return aceleracion_; }
    const glm::vec3& velocidadAngular() const { return velocidadAngular_; }

    // Control de estado y navegación
    void establecerActivo(bool activo) { activo_ = activo; }
    bool estaActivo() const { return activo_; }

    // Indica si el objeto cambió de posición/rotación en el último paso (útil para recalcular A*)
    bool requiereRecalculoRuta() const { return dirtyRuta_; }
    void limpiarRecalculoRuta() { dirtyRuta_ = false; }

protected:
    glm::vec3 velocidad_{0.0f};         // m/s
    glm::vec3 aceleracion_{0.0f};       // m/s^2
    glm::vec3 velocidadAngular_{0.0f};  // grados/s (Euler XYZ)

    bool activo_ = true;
    bool dirtyRuta_ = false;
};