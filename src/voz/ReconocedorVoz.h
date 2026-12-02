#pragma once
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// Convierte segmentos de voz capturados por CapturaMicro (16 kHz mono float32) en texto.
// Detecta actividad vocal (VAD) y transcribe en un hilo secundario usando:
//  1) API compatible con Whisper (OPENAI_API_KEY o GROQ_API_KEY), o
//  2) Motores locales si están disponibles (whisper-cli, vosk, faster-whisper, SpeechRecognition).
class ReconocedorVoz {
public:
    ReconocedorVoz();
    ~ReconocedorVoz();

    bool iniciar();
    void detener();

    // Llamado desde el hilo de CapturaMicro con bloques PCM 16 kHz mono.
    void procesarAudio(const float* muestras, size_t n);

    // Llamado desde el hilo principal; devuelve true si había una frase transcrita.
    bool tomarTexto(std::string& out);

    bool disponible() const { return disponible_.load(); }
    bool grabando() const { return grabando_.load(); }
    const std::string& backend() const { return backendNombre_; }

private:
    enum class Backend { Ninguno, OpenAI, Groq, WhisperCli, PythonVosk, PythonWhisper, PythonSR };

    void detectarBackend();
    void bucleTranscripcion();
    std::string transcribir(const std::vector<float>& pcm) const;
    std::string transcribirCurl(const std::vector<uint8_t>& wav, const std::string& url,
                                const std::string& apiKey, const std::string& modelo) const;
    std::string transcribirLocal(const std::vector<uint8_t>& wav) const;
    bool iniciarWorkerVosk();
    void cerrarWorkerVosk();
    std::string transcribirVosk(const std::vector<float>& pcm);

    static std::vector<uint8_t> codificarWav(const std::vector<float>& pcm);

    Backend backend_ = Backend::Ninguno;
    std::string backendNombre_;
    std::string apiKey_;
    std::string rutaModelo_;
    std::string binarioCli_;
    int voskPid_ = -1;
    int voskInFd_ = -1;
    int voskOutFd_ = -1;

    std::atomic<bool> disponible_{false};
    std::atomic<bool> salir_{false};
    std::atomic<bool> grabando_{false};

    // Estado de VAD (solo usado desde el hilo de CapturaMicro)
    std::vector<float> preRoll_;
    size_t preRollPos_ = 0;
    bool preRollLleno_ = false;
    std::vector<float> bufferVoz_;
    size_t silencioMuestras_ = 0;

    std::mutex colaMutex_;
    std::condition_variable colaCv_;
    std::deque<std::vector<float>> colaPcm_;
    std::thread hilo_;

    std::mutex salidaMutex_;
    std::deque<std::string> textos_;
};
