#include "GestorDialogo.h"

#include <chrono>
#include <exception>
#include <iostream>

#include "Npc.h"

GestorDialogo::GestorDialogo(std::shared_ptr<ClienteLLM> cliente) : cliente_(std::move(cliente)) {}

GestorDialogo::~GestorDialogo() {
    if (cliente_) cliente_->cancelar();  // los hilos en curso terminan enseguida
    pendientes_.clear();                  // el destructor de cada future espera a su hilo
}

void GestorDialogo::preguntar(Npc* npc, std::vector<MensajeLLM> mensajes) {
    auto cliente = cliente_;
    pendientes_.push_back(
        {npc, std::async(std::launch::async,
                         [cliente, m = std::move(mensajes)]() { return cliente->completar(m); })});
}

void GestorDialogo::procesar() {
    for (size_t i = 0; i < pendientes_.size();) {
        Pendiente& p = pendientes_[i];
        if (p.futuro.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            ++i;
            continue;
        }
        std::string texto;
        try {
            texto = p.futuro.get();
        } catch (const std::exception& e) {
            std::cerr << "[IA] " << p.npc->nombre() << ": " << e.what()
                      << " (responde por reglas)" << std::endl;
        }
        p.npc->recibirRespuesta(texto);  // texto vacío = falló: el NPC usa su respaldo
        pendientes_.erase(pendientes_.begin() + static_cast<long>(i));
    }
}
