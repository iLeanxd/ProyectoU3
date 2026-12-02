#include "Npc.h"
#include "../navegacion/Colisiones.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iostream>

#include <glm/gtc/matrix_transform.hpp>

namespace {
void reemplazarTodo(std::string& s, const char* de, const char* a) {
    size_t pos = 0;
    const size_t lenDe = std::char_traits<char>::length(de);
    const size_t lenA = std::char_traits<char>::length(a);
    while ((pos = s.find(de, pos)) != std::string::npos) {
        s.replace(pos, lenDe, a);
        pos += lenA;
    }
}

std::string minusculas(std::string s) {
    reemplazarTodo(s, "Á", "a"); reemplazarTodo(s, "á", "a");
    reemplazarTodo(s, "É", "e"); reemplazarTodo(s, "é", "e");
    reemplazarTodo(s, "Í", "i"); reemplazarTodo(s, "í", "i");
    reemplazarTodo(s, "Ó", "o"); reemplazarTodo(s, "ó", "o");
    reemplazarTodo(s, "Ú", "u"); reemplazarTodo(s, "ú", "u");
    reemplazarTodo(s, "Ü", "u"); reemplazarTodo(s, "ü", "u");
    reemplazarTodo(s, "Ñ", "n"); reemplazarTodo(s, "ñ", "n");
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}
bool contiene(const std::string& texto, const char* clave) {
    return texto.find(clave) != std::string::npos;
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
        calcularCaminoPatrulla();
    }
}

void Npc::calcularCaminoPatrulla() {
    camino_.clear();
    paso_ = 0;
    if (ruta_.empty() && nodoObjetivoTemporal_.empty()) return;
    if (!nodoObjetivoTemporal_.empty()) {
        camino_ = grafo_->camino(pos_, nodoObjetivoTemporal_);
    } else {
        for (size_t intento = 0; intento < ruta_.size(); ++intento) {
            camino_ = grafo_->camino(pos_, ruta_[static_cast<size_t>(idx_)]);
            if (!camino_.empty()) break;
            if (ruta_.size() > 1) {
                const int sig = idx_ + sentido_;
                if (sig < 0 || sig >= static_cast<int>(ruta_.size())) sentido_ = -sentido_;
                idx_ += sentido_;
            }
        }
    }
    if (camino_.empty()) return;
    for (glm::vec3& p : camino_) {
        p.y = 0.01f;
        // Solo aplica desfase lateral en nodos centrales del pasillo para no chocar con marcos de puerta.
        if (std::fabs(p.x) < 0.1f && p.z > 0.f && !grafo_->puntoBloqueado(p + glm::vec3(desfaseX_, 0.f, 0.f), 0.25f))
            p.x += desfaseX_;
    }
}

void Npc::calcularCaminoA(const glm::vec3& objetivo) {
    camino_.clear();
    paso_ = 0;
    const int cercano = grafo_->masCercano(objetivo);
    if (cercano >= 0) {
        camino_ = grafo_->camino(pos_, grafo_->nombre(cercano));
    }
    if (camino_.size() > 1) {
        const glm::vec3 d0 = camino_.front() - pos_;
        if (d0.x * d0.x + d0.z * d0.z < 0.25f) {
            camino_.erase(camino_.begin());
        }
    }
    glm::vec3 fin = objetivo;
    fin.y = 0.01f;
    camino_.push_back(fin);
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
    glm::vec3 destinoPaso = (dist <= paso || dist < 1e-4f)
                                ? glm::vec3(objetivo.x, pos_.y, objetivo.z)
                                : pos_ + (d / dist) * paso;

    if (!grafo_->obstaculos().empty()) {
        destinoPaso = Colisiones::deslizar(grafo_->obstaculos(), pos_, destinoPaso, 0.25f, 0.0f, 1.70f);
    }

    const glm::vec3 mov = destinoPaso - pos_;
    const float movLen = glm::length(glm::vec2(mov.x, mov.z));
    if (movLen > 1e-4f) {
        pos_.x = destinoPaso.x;
        pos_.z = destinoPaso.z;
        yaw_ = std::atan2(mov.x, mov.z);
        velocidad_ = vel;
    } else if (dist > paso && !grafo_->obstaculos().empty()) {
        velocidad_ = 0.f;
        return false;
    }
    return glm::length(glm::vec2(objetivo.x - pos_.x, objetivo.z - pos_.z)) <= 0.12f || dist <= paso;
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
        if (paso_ >= camino_.size()) {
            pausa_ = pausaEnParada;
            velocidad_ = 0.f;
            if (!nodoObjetivoTemporal_.empty()) {
                nodoObjetivoTemporal_.clear();
            } else if (ruta_.size() > 1) {
                const int sig = idx_ + sentido_;
                if (sig < 0 || sig >= static_cast<int>(ruta_.size())) sentido_ = -sentido_;
                idx_ += sentido_;
            }
            calcularCaminoPatrulla();
        } else if (avanzar(camino_[paso_], velCaminar, dt)) {
            ++paso_;
        }
        break;

    case EstadoNpc::Conversando:
        velocidad_ = 0.f;
        tiempoConversacion_ -= dt;
        if (tiempoConversacion_ <= 0.f) estado_ = EstadoNpc::Patrullando;
        break;

    case EstadoNpc::Siguiendo: {
        const glm::vec3 objetivo = obtenerObjetivo_ ? obtenerObjetivo_() : pos_;
        glm::vec3 dv = objetivo - pos_;
        dv.y = 0.f;
        const float dist = glm::length(dv);
        if (dist <= 1.65f) {
            velocidad_ = 0.f;
            mirarA(objetivo);
            camino_.clear();
            paso_ = 0;
            break;
        }
        tiempoRecalculoSeguir_ -= dt;
        if (paso_ >= camino_.size() || tiempoRecalculoSeguir_ <= 0.f) {
            calcularCaminoA(objetivo);
            tiempoRecalculoSeguir_ = 0.55f;
        }
        const float velSeguir = 1.75f;
        if (paso_ < camino_.size() && avanzar(camino_[paso_], velSeguir, dt)) {
            ++paso_;
        }
        break;
    }

    case EstadoNpc::Evacuando:
        if (bloqueadoEvacuacion_) {
            velocidad_ = 0.f;
            break;
        }
        if (paso_ >= camino_.size()) {
            estado_ = EstadoNpc::EnZonaSegura;
            velocidad_ = 0.f;
            decir("Ya llegué a mi zona segura.");
        } else {
            const bool llego = avanzar(camino_[paso_], evacuandoCorriendo_ ? velCorrer : velCaminar, dt);
            if (llego) {
                ++paso_;
            } else if (velocidad_ == 0.f && !grafo_->obstaculos().empty()) {
                analizarEvacuacion(true);
            }
        }
        break;

    case EstadoNpc::EnZonaSegura:
        velocidad_ = 0.f;
        break;
    }
}

void Npc::analizarEvacuacion(bool anunciar) {
    const std::string anterior = destinoActivo_;
    const std::string preferido = destinoActivo_.empty() ? destinoEvacuacion_ : destinoActivo_;

    std::vector<std::string> candidatos = {
        destinoEvacuacion_, "zona_segura", "zona_segura_posterior", "zona_segura_este"
    };

    auto longitud = [](const std::vector<glm::vec3>& c) {
        float total = 0.f;
        for (size_t i = 1; i < c.size(); ++i) total += glm::length(c[i] - c[i - 1]);
        return total;
    };

    std::string mejorDestino;
    std::vector<glm::vec3> mejorCamino;
    float mejorLargo = 1e9f;

    // Primero prueba su destino asignado si está despejado
    if (grafo_->indice(preferido) >= 0) {
        auto c = grafo_->camino(pos_, preferido);
        if (!c.empty()) {
            mejorDestino = preferido;
            mejorCamino = std::move(c);
        }
    }

    // Si está bloqueado (o el preferido ya no es viable), analiza rutas alternativas
    if (mejorCamino.empty()) {
        for (const std::string& cand : candidatos) {
            if (grafo_->indice(cand) < 0) continue;
            auto c = grafo_->camino(pos_, cand);
            if (c.empty()) continue;
            const float l = longitud(c);
            if (l < mejorLargo) {
                mejorLargo = l;
                mejorDestino = cand;
                mejorCamino = std::move(c);
            }
        }
    }

    if (mejorCamino.empty()) {
        camino_.clear();
        paso_ = 0;
        velocidad_ = 0.f;
        if (!bloqueadoEvacuacion_) {
            bloqueadoEvacuacion_ = true;
            if (anunciar) decir("¡Obstáculos bloqueando todas las salidas! Buscando resguardo.");
        }
        return;
    }

    if (mejorCamino.size() > 1) {
        const glm::vec3 d0 = mejorCamino.front() - pos_;
        if (d0.x * d0.x + d0.z * d0.z < 0.25f) mejorCamino.erase(mejorCamino.begin());
    }
    if (!mejorCamino.empty()) {
        glm::vec3 fin = mejorCamino.back() + glm::vec3(desfaseX_ * 1.5f, 0.f, 0.f);
        if (!grafo_->puntoBloqueado(fin, 0.25f)) mejorCamino.back() = fin;
    }

    const bool cambioSalida = (!anterior.empty() && mejorDestino != anterior) || bloqueadoEvacuacion_;
    destinoActivo_ = mejorDestino;
    camino_ = std::move(mejorCamino);
    paso_ = 0;
    bloqueadoEvacuacion_ = false;
    if (anunciar && cambioSalida) {
        const char* etiqueta = (mejorDestino == "zona_segura_posterior") ? "la salida trasera"
                             : (mejorDestino == "zona_segura_este")      ? "la plaza este"
                                                                         : "la salida principal";
        decir(std::string("¡Ruta obstruida! Recalculando evacuación hacia ") + etiqueta + ".");
    }
}

void Npc::revaluarRuta() {
    switch (estado_) {
    case EstadoNpc::Evacuando:
        analizarEvacuacion(true);
        break;
    case EstadoNpc::Patrullando:
        calcularCaminoPatrulla();
        break;
    case EstadoNpc::Siguiendo:
        camino_.clear();
        paso_ = 0;
        tiempoRecalculoSeguir_ = 0.f;
        break;
    default:
        break;
    }
}

void Npc::iniciarEvacuacion(const std::string& destino, bool correr) {
    if (estado_ == EstadoNpc::Evacuando || estado_ == EstadoNpc::EnZonaSegura) return;
    destinoActivo_ = destino.empty() ? destinoEvacuacion_ : destino;
    bloqueadoEvacuacion_ = false;
    evacuandoCorriendo_ = correr;
    nodoObjetivoTemporal_.clear();
    estado_ = EstadoNpc::Evacuando;
    analizarEvacuacion(true);
}

void Npc::terminarEmergencia() {
    if (estado_ != EstadoNpc::Evacuando && estado_ != EstadoNpc::EnZonaSegura) return;
    camino_.clear();
    destinoActivo_.clear();
    bloqueadoEvacuacion_ = false;
    // retoma la ruta desde el punto más cercano
    float mejor = 1e9f;
    for (int i = 0; i < static_cast<int>(ruta_.size()); ++i) {
        const float d = glm::length(puntoRuta(i) - pos_);
        if (d < mejor) { mejor = d; idx_ = i; }
    }
    pausa_ = 0.f;
    estado_ = EstadoNpc::Patrullando;
    calcularCaminoPatrulla();
}

void Npc::decir(const std::string& texto) {
    if (alResponder_) alResponder_(nombre_, texto);
}

void Npc::escuchar(const std::string& frase, const glm::vec3& posEmisor) {
    const std::string f = minusculas(frase);
    const bool lonombran = contiene(f, minusculas(nombre_));

    glm::vec3 dv = posEmisor - pos_;
    dv.y = 0.f;  // la altura de la cámara no cuenta como distancia
    const float d = glm::length(dv);
    const float alcance = lonombran ? 24.f : radioAudicion;
    if (d > alcance) return;

    const bool calma = contiene(f, "fin de") || contiene(f, "falsa") || contiene(f, "calma") ||
                       contiene(f, "se acabo");

    if (estado_ == EstadoNpc::Evacuando || estado_ == EstadoNpc::EnZonaSegura) {
        if (!calma && (contiene(f, "auxilio") || contiene(f, "ayuda") || contiene(f, "atrapado"))) {
            decir("Sigue las luces de emergencia hacia la puerta principal o la salida trasera.");
        }
        return;  // en emergencia no se detiene a conversar
    }

    if (!calma && (contiene(f, "incendio") || contiene(f, "fuego") || contiene(f, "llamas"))) {
        decir("¡Incendio! Voy hacia mi punto de evacuación.");
        iniciarEvacuacion("", true);
        return;
    }
    if (!calma && (contiene(f, "sismo") || contiene(f, "temblor") || contiene(f, "terremoto") ||
                   contiene(f, "emergencia") || contiene(f, "alarma"))) {
        decir("¡Sismo! Evacuando a la zona segura.");
        iniciarEvacuacion("", true);
        return;
    }
    if (!calma && (contiene(f, "fuga") || contiene(f, "gas") || contiene(f, "toxica"))) {
        decir("¡Fuga de gas! Salgamos del pabellón rápido.");
        iniciarEvacuacion("", true);
        return;
    }
    if (!calma && (contiene(f, "apagon") || contiene(f, "corte de luz") || contiene(f, "sin luz"))) {
        decir("Se fue la luz, avancemos con cuidado hacia la salida.");
        iniciarEvacuacion("", false);
        return;
    }
    if (!calma && contiene(f, "simulacro")) {
        decir("Simulacro iniciado. Caminando en orden al punto de reunión.");
        iniciarEvacuacion("", false);
        return;
    }

    if (!lonombran && d > radioConversacion) return;  // solo responde si lo llaman o lo tiene cerca

    // Comandos directos cuando dicen su nombre
    if (lonombran) {
        if (contiene(f, "sigueme") || contiene(f, "ven conmigo") || contiene(f, "acompaname")) {
            mirarA(posEmisor);
            estado_ = EstadoNpc::Siguiendo;
            camino_.clear();
            paso_ = 0;
            tiempoRecalculoSeguir_ = 0.f;
            decir("Claro, te sigo.");
            return;
        }
        if (contiene(f, "detente") || contiene(f, "para") || contiene(f, "quedate") ||
            contiene(f, "deja de seguir") || contiene(f, "no me sigas") || contiene(f, "patrulla")) {
            estado_ = EstadoNpc::Patrullando;
            nodoObjetivoTemporal_.clear();
            pausa_ = 0.f;
            calcularCaminoPatrulla();
            decir("De acuerdo, retomo mi recorrido.");
            return;
        }
        std::string destinoAula;
        if (contiene(f, "aula 1") || contiene(f, "aula e1")) destinoAula = "aula_E1_pizarra";
        else if (contiene(f, "aula 2") || contiene(f, "aula e2")) destinoAula = "aula_E2_pizarra";
        else if (contiene(f, "aula 3") || contiene(f, "aula e3")) destinoAula = "aula_E3_pizarra";
        else if (contiene(f, "aula o1")) destinoAula = "aula_O1_pizarra";
        else if (contiene(f, "aula o2")) destinoAula = "aula_O2_pizarra";
        else if (contiene(f, "aula o3")) destinoAula = "aula_O3_pizarra";
        else if (contiene(f, "entrada")) destinoAula = "pasillo_entrada";
        else if (contiene(f, "fondo")) destinoAula = "pasillo_fondo";

        if (!destinoAula.empty() && grafo_->indice(destinoAula) >= 0) {
            estado_ = EstadoNpc::Patrullando;
            nodoObjetivoTemporal_ = destinoAula;
            pausa_ = 0.f;
            calcularCaminoPatrulla();
            decir("Voy hacia allá.");
            return;
        }
    }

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
