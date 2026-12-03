#ifdef _WIN32
#include "CapturaMicro.h"

CapturaMicro::CapturaMicro() = default;
CapturaMicro::~CapturaMicro() { detener(); }
bool CapturaMicro::iniciar(const std::string&) {
    disponible_ = false;
    return false;
}
void CapturaMicro::detener() {
    capturando_ = false;
    disponible_ = false;
}
void CapturaMicro::bucleCaptura() {}

#else
#include "CapturaMicro.h"
#include <alsa/asoundlib.h>
#include <cmath>
#include <iostream>
#include <vector>

CapturaMicro::CapturaMicro() = default;

CapturaMicro::~CapturaMicro() {
    detener();
}

bool CapturaMicro::iniciar(const std::string& dispositivo) {
    if (capturando_) return true;

    snd_pcm_t* handle = nullptr;
    int err = snd_pcm_open(&handle, dispositivo.c_str(), SND_PCM_STREAM_CAPTURE, 0);
    if (err < 0) {
        std::cerr << "[Micro] No se pudo abrir \"" << dispositivo
                  << "\": " << snd_strerror(err) << "\n";
        // Intento con plughw:0,0 por si "default" falla
        err = snd_pcm_open(&handle, "plughw:0,0", SND_PCM_STREAM_CAPTURE, 0);
        if (err < 0) {
            std::cerr << "[Micro] Tampoco plughw:0,0. Micrófono no disponible.\n";
            disponible_ = false;
            return false;
        }
    }

    err = snd_pcm_set_params(handle,
                             SND_PCM_FORMAT_FLOAT_LE,
                             SND_PCM_ACCESS_RW_INTERLEAVED,
                             1,          // mono
                             16000,      // 16 kHz (bueno para STT)
                             1,          // allow resampling
                             100000);    // 100 ms latency
    if (err < 0) {
        std::cerr << "[Micro] set_params falló: " << snd_strerror(err) << "\n";
        snd_pcm_close(handle);
        disponible_ = false;
        return false;
    }

    handle_ = handle;
    disponible_ = true;
    salir_ = false;
    capturando_ = true;
    hilo_ = std::thread(&CapturaMicro::bucleCaptura, this);
    std::cout << "[Micro] Captura iniciada (16 kHz mono)\n";
    return true;
}

void CapturaMicro::detener() {
    if (!capturando_) return;
    salir_ = true;
    if (hilo_.joinable()) hilo_.join();
    if (handle_) {
        snd_pcm_close(static_cast<snd_pcm_t*>(handle_));
        handle_ = nullptr;
    }
    capturando_ = false;
    std::cout << "[Micro] Captura detenida\n";
}

void CapturaMicro::bucleCaptura() {
    auto* handle = static_cast<snd_pcm_t*>(handle_);
    const size_t frames = 512;
    std::vector<float> buffer(frames);

    while (!salir_) {
        snd_pcm_sframes_t leidos = snd_pcm_readi(handle, buffer.data(), frames);
        if (leidos == -EPIPE) {
            snd_pcm_prepare(handle);
            continue;
        }
        if (leidos < 0) {
            std::cerr << "[Micro] Error de lectura: " << snd_strerror(static_cast<int>(leidos)) << "\n";
            break;
        }
        if (leidos == 0) continue;

        // Energía RMS
        double sum = 0.0;
        for (snd_pcm_sframes_t i = 0; i < leidos; ++i)
            sum += double(buffer[static_cast<size_t>(i)]) * buffer[static_cast<size_t>(i)];
        float rms = static_cast<float>(std::sqrt(sum / leidos));
        // Suavizado simple
        float prev = energia_.load();
        energia_ = prev * 0.7f + std::min(rms * 8.f, 1.f) * 0.3f;

        if (callback_) callback_(buffer.data(), static_cast<size_t>(leidos));
    }
}
#endif