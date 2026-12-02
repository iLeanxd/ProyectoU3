#include "HudChat.h"
#include <algorithm>

void HudChat::agregar(const std::string& quien, const std::string& texto,
                      const glm::vec3& color) {
    std::lock_guard<std::mutex> lock(mutex_);
    MensajeHud m;
    m.quien = quien;
    m.texto = texto;
    m.color = color;
    m.tiempoRestante = 18.f;
    mensajes_.push_back(std::move(m));
    while (mensajes_.size() > MAX_MENSAJES) mensajes_.pop_front();
}

void HudChat::establecerEntrada(bool activa, const std::string& texto) {
    std::lock_guard<std::mutex> lock(mutex_);
    entradaActiva_ = activa;
    entrada_ = texto;
}

void HudChat::establecerEstado(const std::string& linea, const glm::vec3& color) {
    std::lock_guard<std::mutex> lock(mutex_);
    estado_ = linea;
    colorEstado_ = color;
}

void HudChat::establecerAyuda(const std::string& linea) {
    std::lock_guard<std::mutex> lock(mutex_);
    ayuda_ = linea;
}

void HudChat::actualizar(float dt) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& m : mensajes_) m.tiempoRestante -= dt;
    while (!mensajes_.empty() && mensajes_.front().tiempoRestante <= 0.f)
        mensajes_.pop_front();
}

void HudChat::dibujar(TextoPantalla& texto, int anchoVentana, int altoVentana) const {
    std::lock_guard<std::mutex> lock(mutex_);

    const float margen = 18.f;
    if (!estado_.empty())
        texto.dibujar(estado_, margen, 36.f, 0.95f, colorEstado_);
    if (!ayuda_.empty())
        texto.dibujar(ayuda_, margen, estado_.empty() ? 28.f : 58.f, 0.52f,
                      glm::vec3(0.78f, 0.84f, 0.9f));

    const float yEntrada = float(altoVentana) - 28.f;
    if (entradaActiva_) {
        std::string linea = "> " + entrada_ + "_";
        if (linea.size() > 90) linea = linea.substr(linea.size() - 90);
        texto.dibujar(linea, margen, yEntrada, 0.95f, glm::vec3(1.f, 0.95f, 0.55f));
    } else {
        texto.dibujar("Enter: escribir en el chat", margen, yEntrada, 0.62f,
                      glm::vec3(0.75f, 0.82f, 0.88f));
    }

    float y = yEntrada - texto.altoLinea() * 1.6f;
    for (auto it = mensajes_.rbegin(); it != mensajes_.rend(); ++it) {
        std::string linea = it->quien.empty() ? it->texto : ("[" + it->quien + "] " + it->texto);
        if (linea.size() > 96) linea = linea.substr(0, 93) + "...";
        texto.dibujar(linea, margen, y, 0.82f, it->color);
        y -= texto.altoLinea() * 0.82f * 1.35f;
        if (y < 80.f) break;
    }

    (void)anchoVentana;
}

std::vector<std::string> HudChat::ultimos(int n) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> out;
    int desde = std::max(0, static_cast<int>(mensajes_.size()) - n);
    for (int i = desde; i < static_cast<int>(mensajes_.size()); ++i) {
        const auto& m = mensajes_[static_cast<size_t>(i)];
        out.push_back("[" + m.quien + "] " + m.texto);
    }
    return out;
}
