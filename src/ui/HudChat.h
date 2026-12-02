#pragma once
#include "TextoPantalla.h"
#include <deque>
#include <mutex>
#include <string>
#include <vector>

// Mensajes de diálogo que se muestran dentro de la ventana OpenGL.
struct MensajeHud {
    std::string quien;   // "Tú", "Burgos", "Sistema"...
    std::string texto;
    float tiempoRestante = 12.f;   // segundos visibles
    glm::vec3 color{1.f};
};

class HudChat {
public:
    void agregar(const std::string& quien, const std::string& texto,
                 const glm::vec3& color = glm::vec3(1.f));
    void actualizar(float dt);
    void dibujar(TextoPantalla& texto, int anchoVentana, int altoVentana) const;

    // Línea que se está escribiendo (Enter abre el chat). Vacía y activa=false = sin foco.
    void establecerEntrada(bool activa, const std::string& texto);
    // Cartel fijo arriba (emergencia). Vacío = no se muestra.
    void establecerEstado(const std::string& linea, const glm::vec3& color = glm::vec3(1.f));
    void establecerAyuda(const std::string& linea);

    // Últimos mensajes (para depuración o log)
    std::vector<std::string> ultimos(int n = 8) const;

private:
    mutable std::mutex mutex_;
    std::deque<MensajeHud> mensajes_;
    static constexpr size_t MAX_MENSAJES = 8;
    bool entradaActiva_ = false;
    std::string entrada_;
    std::string estado_;
    glm::vec3 colorEstado_{1.f, 0.35f, 0.25f};
    std::string ayuda_ = "Enter: chat   1 libre   2 personaje   3 orbital   E sismo   F incendio   R calma";
};
