#include "Npc.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iostream>

#include <glm/gtc/matrix_transform.hpp>

namespace {
std::string minusculas(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}
bool contiene(const std::string& texto, const std::string& clave) {
    return texto.find(clave) != std::string::npos;
}
}  // namespace

Npc::Npc(std::string nombre, const GrafoNavegacion& grafo, std::vector<std::string> ruta,
         float desfaseX)
    : nombre_(std::move(nombre)), grafo_(&grafo), ruta_(std::move(ruta)), desfaseX_(desfaseX) {
    if (!ruta_.empty()) {
        pos_ = puntoRuta(0);
        idx_ = ruta_.size() > 1 ? 1 : 0;
    }
}

glm::vec3 Npc::puntoRuta(int i) const {
    const int n = grafo_->indice(ruta_[static_cast<size_t>(i)]);
    if (n < 0) {
        std::cerr << "[Npc " << nombre_ << "] Nodo inexistente: " << ruta_[static_cast<size_t>(i)] << "\n";
        return pos_;
    }
    glm::vec3 p = grafo_->posicion(n) + glm::vec3(desfaseX_, 0.f, 0.f);
    p.y = 0.01f;
    return p;
}

bool Npc::avanzar(const glm::vec3& objetivo, float vel, float dt) {
    glm::vec3 d = objetivo - pos_;
    d.y = 0.f;
    const float dist = glm::length(d);
    const float paso = vel * dt;
    if (dist <= paso || dist < 1e-4f) {
        pos_.x = objetivo.x;
        pos_.z = objetivo.z;
        return true;
    }
    d = d * (1.f / dist);
    pos_ = pos_ + d * paso;
    yaw_ = std::atan2(d.x, d.z);
    velocidad_ = vel;
    return false;
}

void Npc::mirarA(const glm::vec3& p) {
    const glm::vec3 d = p - pos_;
    if (std::fabs(d.x) > 1e-4f || std::fabs(d.z) > 1e-4f) yaw_ = std::atan2(d.x, d.z);
}

void Npc::actualizar(float dt) {
    switch (estado_) {
    case EstadoNpc::Patrullando:
        if (ruta_.empty()) { velocidad_ = 0.f; break; }
        if (pausa_ > 0.f) {
            pausa_ -= dt;
            velocidad_ = 0.f;
            break;
        }
        if (avanzar(puntoRuta(idx_), velCaminar, dt)) {
            pausa_ = pausaEnParada;
            velocidad_ = 0.f;
            if (ruta_.size() > 1) {
                const int sig = idx_ + sentido_;
                if (sig < 0 || sig >= static_cast<int>(ruta_.size())) sentido_ = -sentido_;
                idx_ += sentido_;
            }
        }
        break;

    case EstadoNpc::Conversando:
        velocidad_ = 0.f;
        tiempoConversacion_ -= dt;
        if (tiempoConversacion_ <= 0.f) estado_ = EstadoNpc::Patrullando;
        break;

    case EstadoNpc::Evacuando:
        if (paso_ >= camino_.size()) {
            estado_ = EstadoNpc::EnZonaSegura;
            velocidad_ = 0.f;
        } else if (avanzar(camino_[paso_], velCorrer, dt)) {
            ++paso_;
        }
        break;

    case EstadoNpc::EnZonaSegura:
        velocidad_ = 0.f;
        break;
    }
}

void Npc::iniciarEvacuacion(const std::string& destino) {
    if (estado_ == EstadoNpc::Evacuando || estado_ == EstadoNpc::EnZonaSegura) return;
    camino_ = grafo_->camino(pos_, destino);
    if (!camino_.empty()) camino_.back().x += desfaseX_ * 2.f;  // no se amontonan en el mismo punto
    paso_ = 0;
    estado_ = EstadoNpc::Evacuando;
}

void Npc::terminarEmergencia() {
    if (estado_ != EstadoNpc::Evacuando && estado_ != EstadoNpc::EnZonaSegura) return;
    camino_.clear();
    // retoma la ruta desde el punto más cercano
    float mejor = 1e9f;
    for (int i = 0; i < static_cast<int>(ruta_.size()); ++i) {
        const float d = glm::length(puntoRuta(i) - pos_);
        if (d < mejor) { mejor = d; idx_ = i; }
    }
    pausa_ = 0.f;
    estado_ = EstadoNpc::Patrullando;
}

void Npc::decir(const std::string& texto) {
    if (alResponder_) alResponder_(nombre_, texto);
}

void Npc::escuchar(const std::string& frase, const glm::vec3& posEmisor) {
    if (estado_ == EstadoNpc::Evacuando || estado_ == EstadoNpc::EnZonaSegura) return;  // en emergencia no conversa
    glm::vec3 dv = posEmisor - pos_;
    dv.y = 0.f;  // la altura de la cámara no cuenta como distancia
    const float d = glm::length(dv);
    if (d > radioAudicion) return;

    const std::string f = minusculas(frase);
    const bool calma = contiene(f, "fin de") || contiene(f, "falsa") || contiene(f, "calma") ||
                       contiene(f, "se acabo");
    if (!calma && (contiene(f, "incendio") || contiene(f, "fuego") || contiene(f, "llamas"))) {
        decir("¡Incendio! Salgamos a la zona segura, frente a la puerta.");
        iniciarEvacuacion();
        return;
    }
    if (!calma && (contiene(f, "sismo") || contiene(f, "temblor") || contiene(f, "terremoto") ||
                   contiene(f, "emergencia") || contiene(f, "alarma"))) {
        decir("¡Sismo! A la zona segura, rápido.");
        iniciarEvacuacion();
        return;
    }

    const bool lonombran = contiene(f, minusculas(nombre_));
    if (!lonombran && d > radioConversacion) return;  // solo responde si lo llaman o lo tiene cerca
    mirarA(posEmisor);
    estado_ = EstadoNpc::Conversando;

    if (solicitarIA_) {
        if (esperandoIA_) return;  // sigue pensando la respuesta anterior
        ultimaFrase_ = frase;
        std::vector<MensajeLLM> mensajes;
        mensajes.push_back({"system", promptSistema()});
        for (const MensajeLLM& h : historial_) mensajes.push_back(h);
        mensajes.push_back({"user", frase});
        esperandoIA_ = true;
        tiempoConversacion_ = 30.f;  // se queda quieto esperando; recibirRespuesta() lo acorta
        solicitarIA_(*this, std::move(mensajes));
        return;
    }

    decir(generarRespuesta(f));
    tiempoConversacion_ = 3.f;
}

void Npc::recibirRespuesta(const std::string& texto) {
    esperandoIA_ = false;
    std::string t = texto;
    if (t.empty()) {
        t = generarRespuesta(minusculas(ultimaFrase_));  // respaldo si falló la IA
    } else {
        historial_.push_back({"user", ultimaFrase_});
        historial_.push_back({"assistant", t});
        while (historial_.size() > 8) historial_.erase(historial_.begin(), historial_.begin() + 2);
    }
    decir(t);
    if (estado_ == EstadoNpc::Conversando) tiempoConversacion_ = 3.f;
}

std::string Npc::promptSistema() const {
    return "Eres " + nombre_ +
           ", un estudiante de Ingeniería Informática dentro de un gemelo digital 3D de un "
           "pabellón universitario de un solo piso: un pasillo largo con tres aulas a cada lado "
           "y una puerta principal grande. Estás caminando por el pasillo y el jugador te habla. "
           "Responde SIEMPRE en español, en una o dos frases cortas, como en una conversación "
           "hablada, sin listas, sin emojis y sin comillas. Mantente en el personaje y no "
           "menciones que eres una IA. Si no sabes algo, dilo con naturalidad. Si hay sismo o "
           "incendio, tu deber es ir a la zona segura, afuera, frente a la puerta principal, "
           "sin detenerte a conversar." +
           (personalidad_.empty() ? std::string() : " " + personalidad_);
}

// Respuestas por reglas. Aquí se conectará después un modelo de lenguaje o el módulo de voz.
std::string Npc::generarRespuesta(const std::string& f) const {
    if (contiene(f, "hola") || contiene(f, "buenas"))
        return "Hola, soy " + nombre_ + ". ¿En qué te ayudo?";
    if (contiene(f, "como estas") || contiene(f, "cómo estás"))
        return "Bien, gracias. Estoy dando una vuelta por el pasillo.";
    if (contiene(f, "salida") || contiene(f, "zona segura"))
        return "La puerta principal está al inicio del pasillo; la zona segura queda afuera, frente a ella.";
    return "Disculpa, no te entendí.";
}

glm::mat4 Npc::matrizModelo() const {
    return glm::translate(glm::mat4(1.0f), pos_) *
           glm::rotate(glm::mat4(1.0f), yaw_, glm::vec3(0.f, 1.f, 0.f));
}
