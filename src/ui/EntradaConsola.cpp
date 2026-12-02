#include "EntradaConsola.h"

#include <iostream>
#include <mutex>
#include <queue>
#include <thread>

namespace {
// Estado en el heap y sin destruir: el hilo puede seguir bloqueado en getline al cerrar el programa
struct Estado {
    std::mutex m;
    std::queue<std::string> cola;
};
Estado& estado() {
    static Estado* e = new Estado;
    return *e;
}
}  // namespace

void EntradaConsola::iniciar() {
    static bool iniciado = false;
    if (iniciado) return;
    iniciado = true;
    std::thread([] {
        std::string linea;
        while (std::getline(std::cin, linea)) {
            if (linea.empty()) continue;
            std::lock_guard<std::mutex> lk(estado().m);
            estado().cola.push(linea);
        }
    }).detach();
}

bool EntradaConsola::tomar(std::string& linea) {
    std::lock_guard<std::mutex> lk(estado().m);
    if (estado().cola.empty()) return false;
    linea = std::move(estado().cola.front());
    estado().cola.pop();
    return true;
}
