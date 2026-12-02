#include "ClienteDeepSeek.h"

#include <curl/curl.h>

#include <cstdlib>
#include <mutex>
#include <stdexcept>

#include "JsonLLM.h"

namespace {
const char* kUrl = "https://api.deepseek.com/chat/completions";

size_t alRecibir(char* datos, size_t tam, size_t n, void* usuario) {
    static_cast<std::string*>(usuario)->append(datos, tam * n);
    return tam * n;
}

// Devolver distinto de 0 aborta la transferencia (cierre del programa)
int alProgreso(void* usuario, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    return static_cast<std::atomic<bool>*>(usuario)->load() ? 1 : 0;
}

std::string recortar(std::string s) {
    const char* esp = " \t\r\n";
    const size_t a = s.find_first_not_of(esp);
    if (a == std::string::npos) return "";
    const size_t b = s.find_last_not_of(esp);
    return s.substr(a, b - a + 1);
}
}  // namespace

ClienteDeepSeek::ClienteDeepSeek(std::string apiKey, std::string modelo)
    : apiKey_(std::move(apiKey)), modelo_(std::move(modelo)) {
    static std::once_flag unaVez;
    std::call_once(unaVez, [] { curl_global_init(CURL_GLOBAL_DEFAULT); });
}

std::unique_ptr<ClienteDeepSeek> ClienteDeepSeek::desdeEntorno() {
    const char* env = std::getenv("DEEPSEEK_API_KEY");
    const std::string clave = (env && *env) ? env : "sk-648b5c87f6d34fdc8c88ffe0cf5ba337";
    const char* modelo = std::getenv("DEEPSEEK_MODEL");
    return std::make_unique<ClienteDeepSeek>(clave, (modelo && *modelo) ? modelo : "deepseek-chat");
}

std::string ClienteDeepSeek::completar(const std::vector<MensajeLLM>& mensajes) {
    CURL* curl = curl_easy_init();
    if (!curl) throw std::runtime_error("No se pudo iniciar libcurl");

    const std::string cuerpo = jsonllm::peticion(modelo_, mensajes, maxTokens, temperatura);
    std::string respuesta;

    curl_slist* cabeceras = nullptr;
    cabeceras = curl_slist_append(cabeceras, "Content-Type: application/json");
    cabeceras = curl_slist_append(cabeceras, ("Authorization: Bearer " + apiKey_).c_str());

    curl_easy_setopt(curl, CURLOPT_URL, kUrl);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, cabeceras);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, cuerpo.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(cuerpo.size()));
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, alRecibir);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &respuesta);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, tiempoLimiteSeg);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);  // obligatorio al usar curl desde hilos
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, alProgreso);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &cancelado_);

    const CURLcode r = curl_easy_perform(curl);
    long http = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http);
    curl_slist_free_all(cabeceras);
    curl_easy_cleanup(curl);

    if (r == CURLE_ABORTED_BY_CALLBACK) throw std::runtime_error("petición cancelada");
    if (r != CURLE_OK) throw std::runtime_error(std::string("red: ") + curl_easy_strerror(r));
    if (http != 200)
        throw std::runtime_error("DeepSeek respondió HTTP " + std::to_string(http) + ": " +
                                 jsonllm::extraerError(respuesta));

    const std::string texto = recortar(jsonllm::extraerContenido(respuesta));
    if (texto.empty()) throw std::runtime_error("DeepSeek devolvió una respuesta vacía");
    return texto;
}
