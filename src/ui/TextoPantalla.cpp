#include "TextoPantalla.h"
#include <ft2build.h>
#include FT_FREETYPE_H
#include <iostream>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

static const char* VERT = R"(
#version 330 core
layout (location = 0) in vec4 vert; // x,y,u,v
out vec2 TexCoords;
uniform mat4 uProyeccion;
void main() {
    gl_Position = uProyeccion * vec4(vert.xy, 0.0, 1.0);
    TexCoords = vert.zw;
}
)";

static const char* FRAG = R"(
#version 330 core
in vec2 TexCoords;
out vec4 color;
uniform sampler2D uTexto;
uniform vec3 uTextoColor;
void main() {
    float a = texture(uTexto, TexCoords).r;
    color = vec4(uTextoColor, a);
}
)";

TextoPantalla::TextoPantalla() = default;

TextoPantalla::~TextoPantalla() {
    for (auto& g : glifos_) {
        if (g.textura) glDeleteTextures(1, &g.textura);
    }
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    if (programa_) glDeleteProgram(programa_);
}

void TextoPantalla::crearPrograma() {
    auto compilar = [](GLenum tipo, const char* src) {
        GLuint s = glCreateShader(tipo);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        GLint ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[512];
            glGetShaderInfoLog(s, 512, nullptr, log);
            std::cerr << "[TextoPantalla] Shader: " << log << std::endl;
        }
        return s;
    };
    GLuint vs = compilar(GL_VERTEX_SHADER, VERT);
    GLuint fs = compilar(GL_FRAGMENT_SHADER, FRAG);
    programa_ = glCreateProgram();
    glAttachShader(programa_, vs);
    glAttachShader(programa_, fs);
    glLinkProgram(programa_);
    glDeleteShader(vs);
    glDeleteShader(fs);
    uProyeccion_ = glGetUniformLocation(programa_, "uProyeccion");
    uTextoColor_ = glGetUniformLocation(programa_, "uTextoColor");
}

bool TextoPantalla::cargarFuente(const std::string& rutaTtf, int pixelHeight) {
    FT_Library ft;
    if (FT_Init_FreeType(&ft)) {
        std::cerr << "[TextoPantalla] No se pudo iniciar FreeType\n";
        return false;
    }
    FT_Face face;
    if (FT_New_Face(ft, rutaTtf.c_str(), 0, &face)) {
        std::cerr << "[TextoPantalla] No se pudo cargar fuente: " << rutaTtf << "\n";
        FT_Done_FreeType(ft);
        return false;
    }
    FT_Set_Pixel_Sizes(face, 0, pixelHeight);
    altoLinea_ = pixelHeight;

    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    for (unsigned char c = 0; c < 128; ++c) {
        if (FT_Load_Char(face, c, FT_LOAD_RENDER)) continue;
        Glifo& g = glifos_[c];
        glGenTextures(1, &g.textura);
        glBindTexture(GL_TEXTURE_2D, g.textura);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RED,
                     face->glyph->bitmap.width, face->glyph->bitmap.rows,
                     0, GL_RED, GL_UNSIGNED_BYTE, face->glyph->bitmap.buffer);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        g.ancho    = face->glyph->bitmap.width;
        g.alto     = face->glyph->bitmap.rows;
        g.bearingX = face->glyph->bitmap_left;
        g.bearingY = face->glyph->bitmap_top;
        g.advance  = static_cast<int>(face->glyph->advance.x >> 6);
    }
    FT_Done_Face(face);
    FT_Done_FreeType(ft);

    crearPrograma();
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 6 * 4, nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    listo_ = true;
    std::cout << "[TextoPantalla] Fuente cargada (" << pixelHeight << "px)\n";
    return true;
}

void TextoPantalla::dibujar(const std::string& texto, float x, float y, float escala,
                            const glm::vec3& color) const {
    if (!listo_ || !programa_) return;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_DEPTH_TEST);

    glUseProgram(programa_);
    // Proyección ortográfica (origen arriba-izquierda)
    int vp[4];
    glGetIntegerv(GL_VIEWPORT, vp);
    glm::mat4 proy = glm::ortho(0.f, float(vp[2]), float(vp[3]), 0.f);
    glUniformMatrix4fv(uProyeccion_, 1, GL_FALSE, glm::value_ptr(proy));
    glUniform3fv(uTextoColor_, 1, glm::value_ptr(color));

    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(vao_);

    float penX = x;
    for (unsigned char c : texto) {
        const Glifo& g = glifos_[c];
        if (!g.textura) {
            penX += 8.f * escala;
            continue;
        }
        float xpos = penX + g.bearingX * escala;
        float ypos = y - g.bearingY * escala;
        float w = g.ancho * escala;
        float h = g.alto * escala;

        float verts[6][4] = {
            {xpos,     ypos + h, 0.f, 1.f},
            {xpos,     ypos,     0.f, 0.f},
            {xpos + w, ypos,     1.f, 0.f},
            {xpos,     ypos + h, 0.f, 1.f},
            {xpos + w, ypos,     1.f, 0.f},
            {xpos + w, ypos + h, 1.f, 1.f}
        };
        glBindTexture(GL_TEXTURE_2D, g.textura);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        penX += g.advance * escala;
    }
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glEnable(GL_DEPTH_TEST);
}

void TextoPantalla::dibujarLineas(const std::vector<std::string>& lineas, float x, float yBase,
                                  float escala, const glm::vec3& color, float interlineado) const {
    float y = yBase;
    for (auto it = lineas.rbegin(); it != lineas.rend(); ++it) {
        dibujar(*it, x, y, escala, color);
        y -= altoLinea_ * escala * interlineado;
    }
}
