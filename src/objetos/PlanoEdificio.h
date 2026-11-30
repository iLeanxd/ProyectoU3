#pragma once
#include <map>
#include <string>
#include <vector>

// Lee config/escenarios/edificio.txt y genera triangulos. No depende de OpenGL,
// asi que la misma geometria sirve despues para colisiones y navegacion.

struct VerticeEdificio {
    float x, y, z;      // posicion en metros
    float nx, ny, nz;   // normal
    float u, v;         // coordenadas de textura
};

struct Puerta { float desde, hasta; };

struct Pared {
    int piso = 1;
    std::string id;
    float x1 = 0, y1 = 0, x2 = 0, y2 = 0;   // pixeles del plano
    float grosor = 0.15f;                   // metros
    std::vector<Puerta> puertas;
    bool horizontal() const { return y1 == y2; }
};

struct Losa { int piso; float x1, y1, x2, y2; };

class PlanoEdificio {
public:
    // Lanza std::runtime_error si el archivo no existe o tiene una linea mala.
    void cargar(const std::string& ruta);

    // Un grupo por textura. Claves: "M38_N", "M38_S", "M32_O", "M32_E",
    // "piso" (suelo de las losas) y "canto" (bordes, dinteles y techos).
    std::map<std::string, std::vector<VerticeEdificio>> generar() const;

    const std::vector<Pared>& paredes() const { return paredes_; }

private:
    float ajusteExtremo(const Pared& p, bool inicio) const;   // metros
    float alturaBase(int piso) const { return (piso - 1) * (altura_ + losa_) + 0.02f; }

    std::vector<Pared> paredes_;
    std::vector<Losa> losas_;
    std::map<std::string, std::string> modoCara_;
    std::string modo_ = "repetir";
    float escala_ = 0.04f, cx_ = 0, cy_ = 0;
    float altura_ = 3.0f, losa_ = 0.2f, puertaAlto_ = 2.1f;
};
