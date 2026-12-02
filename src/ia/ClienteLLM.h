#pragma once
#include <string>
#include <vector>

struct MensajeLLM {
    std::string rol;        // "system", "user" o "assistant"
    std::string contenido;
};

// Cualquier servicio de lenguaje (DeepSeek hoy, otro mañana). completar() BLOQUEA mientras
// espera la red, por eso solo se llama desde un hilo aparte (lo hace GestorDialogo).
class ClienteLLM {
public:
    virtual ~ClienteLLM() = default;
    // Devuelve el texto de la respuesta; lanza std::runtime_error si falla.
    virtual std::string completar(const std::vector<MensajeLLM>& mensajes) = 0;
    // Pide abortar las peticiones en curso (al cerrar el programa).
    virtual void cancelar() {}
};
