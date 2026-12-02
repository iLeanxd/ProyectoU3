#ifdef _WIN32
#include "ReconocedorVoz.h"

ReconocedorVoz::ReconocedorVoz() = default;
ReconocedorVoz::~ReconocedorVoz() { detener(); }
bool ReconocedorVoz::iniciar() {
    backendNombre_ = "No disponible en Windows";
    disponible_ = false;
    return false;
}
void ReconocedorVoz::detener() {
    salir_ = true;
    disponible_ = false;
    grabando_ = false;
}
void ReconocedorVoz::procesarAudio(const float*, size_t) {}
bool ReconocedorVoz::tomarTexto(std::string&) { return false; }
void ReconocedorVoz::detectarBackend() {}
void ReconocedorVoz::bucleTranscripcion() {}
std::string ReconocedorVoz::transcribir(const std::vector<float>&) const { return ""; }
std::string ReconocedorVoz::transcribirCurl(const std::vector<uint8_t>&, const std::string&, const std::string&, const std::string&) const { return ""; }
std::string ReconocedorVoz::transcribirLocal(const std::vector<uint8_t>&) const { return ""; }
bool ReconocedorVoz::iniciarWorkerVosk() { return false; }
void ReconocedorVoz::cerrarWorkerVosk() {}
std::string ReconocedorVoz::transcribirVosk(const std::vector<float>&) { return ""; }
std::vector<uint8_t> ReconocedorVoz::codificarWav(const std::vector<float>&) { return {}; }

#else
#include "ReconocedorVoz.h"
#include "../ia/JsonLLM.h"

#include <curl/curl.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sys/wait.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace {

constexpr int SAMPLE_RATE = 16000;
constexpr size_t PRE_ROLL_MUESTRAS = 4800;     // 0.3 s antes de detectar voz
constexpr size_t SILENCIO_FIN_MUESTRAS = 12000; // 0.75 s de silencio cierra la frase
constexpr size_t MIN_VOZ_MUESTRAS = 4800;      // 0.3 s mínimo para transcribir
constexpr size_t MAX_VOZ_MUESTRAS = 160000;    // 10 s máximo por frase
constexpr float UMBRAL_INICIO = 0.012f;
constexpr float UMBRAL_SILENCIO = 0.008f;

std::string recortar(std::string s) {
    const char* esp = " \t\r\n";
    const size_t a = s.find_first_not_of(esp);
    if (a == std::string::npos) return "";
    const size_t b = s.find_last_not_of(esp);
    return s.substr(a, b - a + 1);
}

bool comandoExiste(const std::string& cmd) {
    const std::string q = "command -v " + cmd + " >/dev/null 2>&1";
    return std::system(q.c_str()) == 0;
}

bool moduloPythonExiste(const std::string& mod) {
    const std::string q = "python3 -c \"import " + mod + "\" >/dev/null 2>&1";
    return std::system(q.c_str()) == 0;
}

std::string buscarEnAudioModelos(bool buscarDirectorio, const std::string& extension = "") {
    std::vector<std::string> bases = {
        "Audio/modelos",
        "../Audio/modelos",
        "../../Audio/modelos",
    };
    char buf[1024];
    const ssize_t n = ::readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
        std::string dir(buf);
        const auto barra = dir.find_last_of('/');
        if (barra != std::string::npos) dir.resize(barra);
        bases.push_back(dir + "/Audio/modelos");
        bases.push_back(dir + "/../Audio/modelos");
    }
    std::error_code ec;
    for (const std::string& base : bases) {
        if (!fs::exists(base, ec) || !fs::is_directory(base, ec)) continue;
        for (const auto& entry : fs::directory_iterator(base, ec)) {
            if (buscarDirectorio && entry.is_directory(ec)) {
                if (fs::exists(entry.path() / "am", ec) || fs::exists(entry.path() / "conf", ec)) {
                    return entry.path().string();
                }
            }
            if (!buscarDirectorio && entry.is_regular_file(ec)) {
                if (extension.empty() || entry.path().extension() == extension) {
                    return entry.path().string();
                }
            }
        }
    }
    return "";
}

size_t alRecibirCurl(char* datos, size_t tam, size_t n, void* usuario) {
    static_cast<std::string*>(usuario)->append(datos, tam * n);
    return tam * n;
}

std::string ejecutarYLeer(const std::string& cmd) {
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return "";
    std::string salida;
    char buf[512];
    while (std::fgets(buf, sizeof(buf), pipe)) {
        salida += buf;
    }
    pclose(pipe);
    return recortar(salida);
}

}  // namespace

ReconocedorVoz::ReconocedorVoz() : preRoll_(PRE_ROLL_MUESTRAS, 0.0f) {}

ReconocedorVoz::~ReconocedorVoz() {
    detener();
}

void ReconocedorVoz::detectarBackend() {
    backend_ = Backend::Ninguno;
    backendNombre_.clear();
    apiKey_.clear();
    rutaModelo_.clear();
    binarioCli_.clear();

    if (const char* k = std::getenv("GROQ_API_KEY"); k && *k) {
        backend_ = Backend::Groq;
        apiKey_ = k;
        backendNombre_ = "Groq Whisper API";
        return;
    }
    if (const char* k = std::getenv("OPENAI_API_KEY"); k && *k) {
        backend_ = Backend::OpenAI;
        apiKey_ = k;
        backendNombre_ = "OpenAI Whisper API";
        return;
    }

    const std::string modeloGgml = buscarEnAudioModelos(false, ".bin");
    if (!modeloGgml.empty()) {
        if (comandoExiste("whisper-cli")) {
            backend_ = Backend::WhisperCli;
            binarioCli_ = "whisper-cli";
            rutaModelo_ = modeloGgml;
            backendNombre_ = "whisper-cli";
            return;
        }
        if (comandoExiste("whisper-cpp")) {
            backend_ = Backend::WhisperCli;
            binarioCli_ = "whisper-cpp";
            rutaModelo_ = modeloGgml;
            backendNombre_ = "whisper-cpp";
            return;
        }
    }

    const std::string modeloVosk = buscarEnAudioModelos(true);
    if (!modeloVosk.empty() && moduloPythonExiste("vosk")) {
        backend_ = Backend::PythonVosk;
        rutaModelo_ = modeloVosk;
        backendNombre_ = "Vosk (local)";
        return;
    }

    if (moduloPythonExiste("faster_whisper")) {
        backend_ = Backend::PythonWhisper;
        backendNombre_ = "faster-whisper";
        return;
    }

    if (moduloPythonExiste("speech_recognition")) {
        backend_ = Backend::PythonSR;
        backendNombre_ = "SpeechRecognition";
        return;
    }
}

bool ReconocedorVoz::iniciar() {
    if (hilo_.joinable()) return disponible_.load();

    detectarBackend();
    if (backend_ == Backend::Ninguno) {
        disponible_ = false;
        std::cout << "[Voz] Sin motor STT (instala vosk + modelo en Audio/modelos/, "
                     "whisper-cli, SpeechRecognition o define GROQ_API_KEY/OPENAI_API_KEY).\n";
        return false;
    }

    salir_ = false;
    disponible_ = true;
    hilo_ = std::thread(&ReconocedorVoz::bucleTranscripcion, this);
    std::cout << "[Voz] Transcripción activa mediante " << backendNombre_ << "\n";
    return true;
}

void ReconocedorVoz::detener() {
    {
        std::lock_guard<std::mutex> lock(colaMutex_);
        salir_ = true;
    }
    colaCv_.notify_all();
    if (hilo_.joinable()) hilo_.join();
    disponible_ = false;
    grabando_ = false;
}

void ReconocedorVoz::procesarAudio(const float* muestras, size_t n) {
    if (!disponible_.load() || !muestras || n == 0) return;

    double suma = 0.0;
    for (size_t i = 0; i < n; ++i) {
        suma += static_cast<double>(muestras[i]) * muestras[i];
    }
    const float rms = static_cast<float>(std::sqrt(suma / static_cast<double>(n)));

    if (!grabando_.load()) {
        for (size_t i = 0; i < n; ++i) {
            preRoll_[preRollPos_] = muestras[i];
            preRollPos_ = (preRollPos_ + 1) % PRE_ROLL_MUESTRAS;
            if (preRollPos_ == 0) preRollLleno_ = true;
        }
        if (rms >= UMBRAL_INICIO) {
            bufferVoz_.clear();
            if (preRollLleno_) {
                bufferVoz_.insert(bufferVoz_.end(), preRoll_.begin() + preRollPos_, preRoll_.end());
                bufferVoz_.insert(bufferVoz_.end(), preRoll_.begin(), preRoll_.begin() + preRollPos_);
            } else {
                bufferVoz_.insert(bufferVoz_.end(), preRoll_.begin(), preRoll_.begin() + preRollPos_);
            }
            bufferVoz_.insert(bufferVoz_.end(), muestras, muestras + n);
            silencioMuestras_ = 0;
            grabando_ = true;
        }
        return;
    }

    bufferVoz_.insert(bufferVoz_.end(), muestras, muestras + n);
    if (rms < UMBRAL_SILENCIO) {
        silencioMuestras_ += n;
    } else {
        silencioMuestras_ = 0;
    }

    if (silencioMuestras_ >= SILENCIO_FIN_MUESTRAS || bufferVoz_.size() >= MAX_VOZ_MUESTRAS) {
        grabando_ = false;
        if (bufferVoz_.size() >= MIN_VOZ_MUESTRAS + PRE_ROLL_MUESTRAS) {
            std::vector<float> segmento = std::move(bufferVoz_);
            bufferVoz_.clear();
            {
                std::lock_guard<std::mutex> lock(colaMutex_);
                if (colaPcm_.size() < 4) {
                    colaPcm_.push_back(std::move(segmento));
                }
            }
            colaCv_.notify_one();
        } else {
            bufferVoz_.clear();
        }
        preRollPos_ = 0;
        preRollLleno_ = false;
    }
}

bool ReconocedorVoz::tomarTexto(std::string& out) {
    std::lock_guard<std::mutex> lock(salidaMutex_);
    if (textos_.empty()) return false;
    out = std::move(textos_.front());
    textos_.pop_front();
    return true;
}

void ReconocedorVoz::bucleTranscripcion() {
    if (backend_ == Backend::PythonVosk) {
        iniciarWorkerVosk();
    }
    while (true) {
        std::vector<float> pcm;
        {
            std::unique_lock<std::mutex> lock(colaMutex_);
            colaCv_.wait(lock, [this] { return salir_.load() || !colaPcm_.empty(); });
            if (salir_.load() && colaPcm_.empty()) break;
            pcm = std::move(colaPcm_.front());
            colaPcm_.pop_front();
        }

        const std::string texto = (backend_ == Backend::PythonVosk && voskInFd_ >= 0)
                                      ? transcribirVosk(pcm)
                                      : transcribir(pcm);
        if (!texto.empty()) {
            std::lock_guard<std::mutex> lock(salidaMutex_);
            textos_.push_back(texto);
        }
    }
    cerrarWorkerVosk();
}

bool ReconocedorVoz::iniciarWorkerVosk() {
    if (voskPid_ > 0) return true;
    int inPipe[2] = {-1, -1};
    int outPipe[2] = {-1, -1};
    if (::pipe(inPipe) != 0) return false;
    if (::pipe(outPipe) != 0) {
        ::close(inPipe[0]);
        ::close(inPipe[1]);
        return false;
    }

    const pid_t pid = ::fork();
    if (pid < 0) {
        ::close(inPipe[0]); ::close(inPipe[1]);
        ::close(outPipe[0]); ::close(outPipe[1]);
        return false;
    }
    if (pid == 0) {
        ::dup2(inPipe[0], STDIN_FILENO);
        ::dup2(outPipe[1], STDOUT_FILENO);
        ::close(inPipe[0]); ::close(inPipe[1]);
        ::close(outPipe[0]); ::close(outPipe[1]);
        static const char* kScript =
            "import sys, struct, json, vosk\n"
            "vosk.SetLogLevel(-1)\n"
            "model = vosk.Model(sys.argv[1])\n"
            "sys.stdout.write('READY\\n')\n"
            "sys.stdout.flush()\n"
            "while True:\n"
            "    hdr = sys.stdin.buffer.read(4)\n"
            "    if not hdr or len(hdr) < 4:\n"
            "        break\n"
            "    (n,) = struct.unpack('<I', hdr)\n"
            "    pcm = sys.stdin.buffer.read(n)\n"
            "    if len(pcm) < n:\n"
            "        break\n"
            "    rec = vosk.KaldiRecognizer(model, 16000)\n"
            "    for i in range(0, len(pcm), 4000):\n"
            "        rec.AcceptWaveform(pcm[i:i+4000])\n"
            "    txt = json.loads(rec.FinalResult()).get('text', '').strip()\n"
            "    sys.stdout.write(txt.replace('\\n', ' ') + '\\n')\n"
            "    sys.stdout.flush()\n";
        ::execlp("python3", "python3", "-u", "-c", kScript, rutaModelo_.c_str(), nullptr);
        ::_exit(127);
    }

    ::close(inPipe[0]);
    ::close(outPipe[1]);
    voskPid_ = static_cast<int>(pid);
    voskInFd_ = inPipe[1];
    voskOutFd_ = outPipe[0];

    std::string linea;
    char ch = 0;
    while (::read(voskOutFd_, &ch, 1) == 1) {
        if (ch == '\n') break;
        linea.push_back(ch);
    }
    if (linea != "READY") {
        cerrarWorkerVosk();
        return false;
    }
    return true;
}

void ReconocedorVoz::cerrarWorkerVosk() {
    if (voskInFd_ >= 0) { ::close(voskInFd_); voskInFd_ = -1; }
    if (voskOutFd_ >= 0) { ::close(voskOutFd_); voskOutFd_ = -1; }
    if (voskPid_ > 0) {
        ::waitpid(static_cast<pid_t>(voskPid_), nullptr, 0);
        voskPid_ = -1;
    }
}

std::string ReconocedorVoz::transcribirVosk(const std::vector<float>& pcm) {
    if (voskInFd_ < 0 || voskOutFd_ < 0 || pcm.empty()) return "";

    std::vector<int16_t> samples(pcm.size());
    for (size_t i = 0; i < pcm.size(); ++i) {
        const float c = std::clamp(pcm[i], -1.0f, 1.0f);
        samples[i] = static_cast<int16_t>(c * 32767.0f);
    }
    const uint32_t bytes = static_cast<uint32_t>(samples.size() * sizeof(int16_t));

    auto writeAll = [&](const void* data, size_t len) {
        const uint8_t* p = static_cast<const uint8_t*>(data);
        size_t sent = 0;
        while (sent < len) {
            const ssize_t w = ::write(voskInFd_, p + sent, len - sent);
            if (w <= 0) return false;
            sent += static_cast<size_t>(w);
        }
        return true;
    };

    if (!writeAll(&bytes, sizeof(bytes)) || !writeAll(samples.data(), bytes)) {
        cerrarWorkerVosk();
        return "";
    }

    std::string salida;
    char ch = 0;
    while (::read(voskOutFd_, &ch, 1) == 1) {
        if (ch == '\n') break;
        salida.push_back(ch);
    }
    return recortar(salida);
}

std::vector<uint8_t> ReconocedorVoz::codificarWav(const std::vector<float>& pcm) {
    const uint32_t dataSize = static_cast<uint32_t>(pcm.size() * sizeof(int16_t));
    const uint32_t fileSize = 36 + dataSize;
    std::vector<uint8_t> wav;
    wav.reserve(44 + dataSize);

    auto pushStr = [&](const char* s) {
        for (int i = 0; i < 4; ++i) wav.push_back(static_cast<uint8_t>(s[i]));
    };
    auto push32 = [&](uint32_t v) {
        wav.push_back(static_cast<uint8_t>(v & 0xFF));
        wav.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
        wav.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
        wav.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
    };
    auto push16 = [&](uint16_t v) {
        wav.push_back(static_cast<uint8_t>(v & 0xFF));
        wav.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    };

    pushStr("RIFF");
    push32(fileSize);
    pushStr("WAVE");
    pushStr("fmt ");
    push32(16);                     // PCM chunk size
    push16(1);                      // PCM format
    push16(1);                      // mono
    push32(SAMPLE_RATE);
    push32(SAMPLE_RATE * 2);        // byte rate
    push16(2);                      // block align
    push16(16);                     // bits per sample
    pushStr("data");
    push32(dataSize);

    for (float s : pcm) {
        const float clamped = std::clamp(s, -1.0f, 1.0f);
        const int16_t v = static_cast<int16_t>(clamped * 32767.0f);
        push16(static_cast<uint16_t>(v));
    }
    return wav;
}

std::string ReconocedorVoz::transcribir(const std::vector<float>& pcm) const {
    const std::vector<uint8_t> wav = codificarWav(pcm);
    switch (backend_) {
    case Backend::Groq:
        return transcribirCurl(wav, "https://api.groq.com/openai/v1/audio/transcriptions",
                               apiKey_, "whisper-large-v3-turbo");
    case Backend::OpenAI:
        return transcribirCurl(wav, "https://api.openai.com/v1/audio/transcriptions",
                               apiKey_, "whisper-1");
    case Backend::WhisperCli:
    case Backend::PythonVosk:
    case Backend::PythonWhisper:
    case Backend::PythonSR:
        return transcribirLocal(wav);
    default:
        return "";
    }
}

std::string ReconocedorVoz::transcribirCurl(const std::vector<uint8_t>& wav,
                                            const std::string& url,
                                            const std::string& apiKey,
                                            const std::string& modelo) const {
    CURL* curl = curl_easy_init();
    if (!curl) return "";

    std::string respuesta;
    curl_slist* cabeceras = nullptr;
    cabeceras = curl_slist_append(cabeceras, ("Authorization: Bearer " + apiKey).c_str());

    curl_mime* mime = curl_mime_init(curl);
    curl_mimepart* part = curl_mime_addpart(mime);
    curl_mime_name(part, "file");
    curl_mime_filename(part, "audio.wav");
    curl_mime_type(part, "audio/wav");
    curl_mime_data(part, reinterpret_cast<const char*>(wav.data()), wav.size());

    part = curl_mime_addpart(mime);
    curl_mime_name(part, "model");
    curl_mime_data(part, modelo.c_str(), CURL_ZERO_TERMINATED);

    part = curl_mime_addpart(mime);
    curl_mime_name(part, "language");
    curl_mime_data(part, "es", CURL_ZERO_TERMINATED);

    part = curl_mime_addpart(mime);
    curl_mime_name(part, "response_format");
    curl_mime_data(part, "json", CURL_ZERO_TERMINATED);

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, cabeceras);
    curl_easy_setopt(curl, CURLOPT_MIMEPOST, mime);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, alRecibirCurl);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &respuesta);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);

    const CURLcode r = curl_easy_perform(curl);
    long http = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http);

    curl_mime_free(mime);
    curl_slist_free_all(cabeceras);
    curl_easy_cleanup(curl);

    if (r != CURLE_OK || http != 200) {
        std::cerr << "[Voz] Error STT HTTP " << http << ": " << jsonllm::extraerError(respuesta) << "\n";
        return "";
    }
    return recortar(jsonllm::cadenaDe(respuesta, "text", 0));
}

std::string ReconocedorVoz::transcribirLocal(const std::vector<uint8_t>& wav) const {
    const std::string rutaWav = "/tmp/gemelo_voz_" + std::to_string(::getpid()) + ".wav";
    {
        std::ofstream f(rutaWav, std::ios::binary);
        if (!f) return "";
        f.write(reinterpret_cast<const char*>(wav.data()), static_cast<std::streamsize>(wav.size()));
    }

    std::string cmd;
    if (backend_ == Backend::WhisperCli) {
        cmd = binarioCli_ + " -m \"" + rutaModelo_ + "\" -l es -nt -np -f \"" + rutaWav + "\" 2>/dev/null";
    } else if (backend_ == Backend::PythonVosk) {
        cmd = "python3 -c \"import json,wave,vosk; vosk.SetLogLevel(-1); "
              "wf=wave.open('" + rutaWav + "','rb'); "
              "rec=vosk.KaldiRecognizer(vosk.Model('" + rutaModelo_ + "'), wf.getframerate()); "
              "rec.AcceptWaveform(wf.readframes(wf.getnframes())); "
              "print(json.loads(rec.FinalResult()).get('text',''))\" 2>/dev/null";
    } else if (backend_ == Backend::PythonWhisper) {
        cmd = "python3 -c \"from faster_whisper import WhisperModel; "
              "m=WhisperModel('base', compute_type='int8'); "
              "segs,_=m.transcribe('" + rutaWav + "', language='es'); "
              "print(' '.join(s.text.strip() for s in segs))\" 2>/dev/null";
    } else if (backend_ == Backend::PythonSR) {
        cmd = "python3 -c \"import speech_recognition as sr; r=sr.Recognizer(); "
              "with sr.AudioFile('" + rutaWav + "') as src: audio=r.record(src); "
              "print(r.recognize_google(audio, language='es-ES'))\" 2>/dev/null";
    }

    std::string texto;
    if (!cmd.empty()) texto = ejecutarYLeer(cmd);
    std::error_code ec;
    fs::remove(rutaWav, ec);
    return texto;
}
#endif