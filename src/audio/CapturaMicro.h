#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <thread>
#include <vector>

// Captura de audio del micrófono con ALSA (Linux).
// Detecta si hay micrófono y entrega buffers de PCM para un futuro STT.
// Por ahora calcula energía (RMS) para indicar "está hablando".
class CapturaMicro {
public:
    using CallbackAudio = std::function<void(const float* muestras, size_t n)>;

    CapturaMicro();
    ~CapturaMicro();

    // Intenta abrir el dispositivo por defecto. Devuelve true si hay micrófono usable.
    bool iniciar(const std::string& dispositivo = "default");
    void detener();

    bool disponible() const { return disponible_.load(); }
    bool capturando() const { return capturando_.load(); }

    // Energía reciente (0..1 aprox). Útil para mostrar "escuchando...".
    float energia() const { return energia_.load(); }

    // Se llama desde el hilo de captura cuando llega un bloque de audio.
    void alAudio(CallbackAudio cb) { callback_ = std::move(cb); }

private:
    void bucleCaptura();

    std::atomic<bool> disponible_{false};
    std::atomic<bool> capturando_{false};
    std::atomic<bool> salir_{false};
    std::atomic<float> energia_{0.f};
    std::thread hilo_;
    CallbackAudio callback_;
    void* handle_ = nullptr;   // snd_pcm_t*
};
