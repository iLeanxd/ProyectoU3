#pragma once
// JSON mínimo para hablar con una API de chat estilo OpenAI/DeepSeek, sin dependencias:
// arma la petición y extrae choices[0].message.content (o el mensaje de error) de la respuesta.
#include <cstdint>
#include <cstdio>
#include <locale>
#include <sstream>
#include <string>
#include <vector>

#include "ClienteLLM.h"

namespace jsonllm {

inline std::string escapar(const std::string& s) {
    std::string r;
    r.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
        case '"': r += "\\\""; break;
        case '\\': r += "\\\\"; break;
        case '\n': r += "\\n"; break;
        case '\r': r += "\\r"; break;
        case '\t': r += "\\t"; break;
        default:
            if (c < 0x20) {
                char b[8];
                std::snprintf(b, sizeof b, "\\u%04x", static_cast<unsigned>(c));
                r += b;
            } else {
                r += static_cast<char>(c);
            }
        }
    }
    return r;
}

// Cuerpo de POST /chat/completions sin razonamiento (respuestas rápidas y baratas).
inline std::string peticion(const std::string& modelo, const std::vector<MensajeLLM>& mensajes,
                            int maxTokens, double temperatura) {
    std::ostringstream t;
    t.imbue(std::locale::classic());  // punto decimal, sin importar la configuración regional
    t << temperatura;

    std::string j = "{\"model\":\"" + escapar(modelo) + "\",\"messages\":[";
    for (size_t i = 0; i < mensajes.size(); ++i) {
        if (i) j += ",";
        j += "{\"role\":\"" + escapar(mensajes[i].rol) + "\",\"content\":\"" +
             escapar(mensajes[i].contenido) + "\"}";
    }
    j += "],\"thinking\":{\"type\":\"disabled\"},\"max_tokens\":" + std::to_string(maxTokens) +
         ",\"temperature\":" + t.str() + ",\"stream\":false}";
    return j;
}

inline void agregarUtf8(std::string& r, uint32_t cp) {
    if (cp < 0x80) {
        r += static_cast<char>(cp);
    } else if (cp < 0x800) {
        r += static_cast<char>(0xC0 | (cp >> 6));
        r += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        r += static_cast<char>(0xE0 | (cp >> 12));
        r += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        r += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        r += static_cast<char>(0xF0 | (cp >> 18));
        r += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        r += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        r += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

inline uint32_t hex4(const std::string& s, size_t p) {
    uint32_t v = 0;
    for (size_t i = 0; i < 4; ++i) {
        if (p + i >= s.size()) return 0;
        const char c = s[p + i];
        v <<= 4;
        if (c >= '0' && c <= '9') v |= static_cast<uint32_t>(c - '0');
        else if (c >= 'a' && c <= 'f') v |= static_cast<uint32_t>(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v |= static_cast<uint32_t>(c - 'A' + 10);
        else return 0;
    }
    return v;
}

// s[pos] debe ser la comilla de apertura; al volver, pos queda después de la de cierre.
inline std::string leerCadena(const std::string& s, size_t& pos) {
    std::string r;
    ++pos;
    while (pos < s.size() && s[pos] != '"') {
        const char c = s[pos++];
        if (c != '\\') {
            r += c;
            continue;
        }
        if (pos >= s.size()) break;
        const char e = s[pos++];
        switch (e) {
        case 'n': r += '\n'; break;
        case 't': r += '\t'; break;
        case 'r': r += '\r'; break;
        case 'b': r += '\b'; break;
        case 'f': r += '\f'; break;
        case 'u': {
            uint32_t cp = hex4(s, pos);
            pos += 4;
            if (cp >= 0xD800 && cp <= 0xDBFF && pos + 1 < s.size() && s[pos] == '\\' &&
                s[pos + 1] == 'u') {
                const uint32_t lo = hex4(s, pos + 2);
                if (lo >= 0xDC00 && lo <= 0xDFFF) {
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    pos += 6;
                }
            }
            agregarUtf8(r, cp);
            break;
        }
        default: r += e;  // \" \\ \/
        }
    }
    if (pos < s.size()) ++pos;
    return r;
}

// Valor de la cadena asociada a 'clave' buscando a partir de 'desde'; "" si no es una cadena.
inline std::string cadenaDe(const std::string& json, const std::string& clave, size_t desde) {
    const std::string patron = "\"" + clave + "\"";
    const size_t k = json.find(patron, desde);
    if (k == std::string::npos) return "";
    size_t p = k + patron.size();
    while (p < json.size() && (json[p] == ' ' || json[p] == '\n' || json[p] == '\t')) ++p;
    if (p >= json.size() || json[p] != ':') return "";
    ++p;
    while (p < json.size() && (json[p] == ' ' || json[p] == '\n' || json[p] == '\t')) ++p;
    if (p < json.size() && json[p] == '"') return leerCadena(json, p);
    return "";  // null u otro tipo
}

inline std::string extraerContenido(const std::string& json) {
    const size_t m = json.find("\"message\"");
    if (m == std::string::npos) return "";
    return cadenaDe(json, "content", m);
}

inline std::string extraerError(const std::string& json) {
    const size_t e = json.find("\"error\"");
    if (e != std::string::npos) {
        const std::string m = cadenaDe(json, "message", e);
        if (!m.empty()) return m;
    }
    return json.substr(0, 200);
}

}  // namespace jsonllm
