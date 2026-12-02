#include "Textura.h"

#include <iostream>
#include <unordered_map>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

GLuint Textura::cargar(const std::string& ruta) {
    static std::unordered_map<std::string, GLuint> cache;
    auto it = cache.find(ruta);
    if (it != cache.end()) return it->second;

    stbi_set_flip_vertically_on_load(1);  // OpenGL tiene el origen de la imagen abajo
    int ancho = 0, alto = 0, canales = 0;
    unsigned char* datos = stbi_load(ruta.c_str(), &ancho, &alto, &canales, 4);
    if (!datos) {
        std::cerr << "[Textura] No se pudo cargar '" << ruta << "', se usa el color base\n";
        cache[ruta] = 0;
        return 0;
    }

    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, ancho, alto, 0, GL_RGBA, GL_UNSIGNED_BYTE, datos);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    stbi_image_free(datos);

    cache[ruta] = id;
    return id;
}
