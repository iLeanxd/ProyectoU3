#pragma once
#include <atomic>
#include <memory>
#include <string>

#include "ClienteLLM.h"

// Cliente de la API de DeepSeek (compatible con OpenAI) con libcurl.
// La clave NUNCA va en el código: se lee de la variable de entorno DEEPSEEK_API_KEY.
class ClienteDeepSeek : public ClienteLLM {
public:
    ClienteDeepSeek(std::string apiKey, std::string modelo = "deepseek-flash");
    ~ClienteDeepSeek() override = default;

    // nullptr si DEEPSEEK_API_KEY no existe. DEEPSEEK_MODEL (opcional) cambia el modelo.
    static std::unique_ptr<ClienteDeepSeek> desdeEntorno();

    std::string completar(const std::vector<MensajeLLM>& mensajes) override;
    void cancelar() override { cancelado_ = true; }

    int maxTokens = 150;          // respuestas cortas: 1-2 frases habladas
    double temperatura = 0.8;
    long tiempoLimiteSeg = 20;

private:
    std::string apiKey_;
    std::string modelo_;
    std::atomic<bool> cancelado_{false};
};
