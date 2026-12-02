#pragma once
#include <future>
#include <memory>
#include <vector>

#include "ClienteLLM.h"

class Npc;

// Envía las preguntas de los NPC al servicio de lenguaje en hilos aparte (el juego no se
// congela mientras llega la respuesta) y las entrega de vuelta en el hilo principal.
class GestorDialogo {
public:
    explicit GestorDialogo(std::shared_ptr<ClienteLLM> cliente);
    ~GestorDialogo();

    void preguntar(Npc* npc, std::vector<MensajeLLM> mensajes);
    // Llamar una vez por cuadro desde el hilo principal.
    void procesar();

private:
    struct Pendiente {
        Npc* npc;
        std::future<std::string> futuro;
    };
    std::shared_ptr<ClienteLLM> cliente_;
    std::vector<Pendiente> pendientes_;
};
