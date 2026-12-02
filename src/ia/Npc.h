#pragma once
#include <functional>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "../navegacion/Navegacion.h"
#include "ClienteLLM.h"

enum class EstadoNpc { Patrullando, Conversando, Siguiendo, Evacuando, EnZonaSegura };

// Personaje no jugable. Máquina de estados:
//   Patrullando --(le hablan)--> Conversando --(3 s)--> Patrullando
//   cualquiera  --(emergencia)-> Evacuando --(llega)--> EnZonaSegura
// No dibuja nada: la aplicación pide matrizModelo() y dibuja su modelo 3D con ella.
class Npc {
public:
    using AlResponder = std::function<void(const std::string& npc, const std::string& texto)>;

    // 'ruta' = nombres de nodos del grafo por los que patrulla (va y vuelve).
    // 'desfaseX' separa a los NPC dentro del pasillo para que no se atraviesen.
    // El grafo debe seguir vivo mientras exista el NPC.
    Npc(std::string nombre, const GrafoNavegacion& grafo, std::vector<std::string> ruta,
        float desfaseX);

    void actualizar(float dt);

    // Lo que dice el jugador (texto escrito o transcrito de la voz) y desde dónde lo dice.
    void escuchar(const std::string& frase, const glm::vec3& posEmisor);
    void iniciarEvacuacion(const std::string& destino = "", bool correr = true);
    void analizarEvacuacion(bool anunciar = true);
    void revaluarRuta();
    void terminarEmergencia();  // vuelve a patrullar desde donde está

    void establecerDestinoEvacuacion(std::string destino) { destinoEvacuacion_ = std::move(destino); }
    const std::string& destinoEvacuacion() const { return destinoEvacuacion_; }

    using ObtenerObjetivo = std::function<glm::vec3()>;
    void conectarObjetivoSeguimiento(ObtenerObjetivo f) { obtenerObjetivo_ = std::move(f); }

    void alResponder(AlResponder f) { alResponder_ = std::move(f); }

    // IA de lenguaje (opcional). Con ella conectada, las conversaciones las genera el modelo;
    // sin ella (o si falla la red) responde por reglas. La emergencia SIEMPRE va por reglas:
    // evacuar no puede depender de internet.
    using SolicitarIA = std::function<void(Npc&, std::vector<MensajeLLM>)>;
    void conectarIA(SolicitarIA f) { solicitarIA_ = std::move(f); }
    void establecerPersonalidad(std::string p) { personalidad_ = std::move(p); }
    // La entrega GestorDialogo en el hilo principal. Texto vacío = la IA falló.
    void recibirRespuesta(const std::string& texto);
    bool esperandoIA() const { return esperandoIA_; }

    const std::string& nombre() const { return nombre_; }
    const glm::vec3& posicion() const { return pos_; }
    float yaw() const { return yaw_; }                // radianes; 0 = mirando hacia +Z
    float velocidad() const { return velocidad_; }    // m/s, para elegir animación (0, caminar, correr)
    EstadoNpc estado() const { return estado_; }
    glm::mat4 matrizModelo() const;

    // Ajustables
    float velCaminar = 1.2f;
    float velCorrer = 3.2f;
    float radioAudicion = 8.f;        // no oye a más distancia que esta
    float radioConversacion = 2.5f;   // responde sin que lo nombren si está así de cerca
    float pausaEnParada = 1.5f;

private:
    glm::vec3 puntoRuta(int i) const;
    void calcularCaminoPatrulla();
    void calcularCaminoA(const glm::vec3& objetivo);
    bool avanzar(const glm::vec3& objetivo, float vel, float dt);  // true al llegar
    void mirarA(const glm::vec3& p);
    void decir(const std::string& texto);
    std::string generarRespuesta(const std::string& fraseMinusculas) const;
    std::string promptSistema() const;

    std::string nombre_;
    const GrafoNavegacion* grafo_;
    std::vector<std::string> ruta_;
    float desfaseX_;

    EstadoNpc estado_ = EstadoNpc::Patrullando;
    glm::vec3 pos_{0.f, 0.01f, 0.f};  // 1 cm sobre el piso, como el edificio
    float yaw_ = 0.f;
    float velocidad_ = 0.f;

    int idx_ = 0, sentido_ = 1;
    float pausa_ = 0.f;
    float tiempoConversacion_ = 0.f;
    float tiempoRecalculoSeguir_ = 0.f;
    bool evacuandoCorriendo_ = true;
    bool bloqueadoEvacuacion_ = false;
    std::string destinoEvacuacion_ = "zona_segura";
    std::string destinoActivo_;
    std::string nodoObjetivoTemporal_;

    std::vector<glm::vec3> camino_;
    size_t paso_ = 0;

    AlResponder alResponder_;
    ObtenerObjetivo obtenerObjetivo_;

    // Conversación con IA
    SolicitarIA solicitarIA_;
    std::string personalidad_;               // texto libre que se añade al prompt del sistema
    std::vector<MensajeLLM> historial_;      // últimos turnos (máx. 8 mensajes)
    std::string ultimaFrase_;
    bool esperandoIA_ = false;
};
