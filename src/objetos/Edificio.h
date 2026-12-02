#pragma once
#include <GL/glew.h>
#include <glm/glm.hpp>

#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "PlanoEdificio.h"
#include "../render/Shader.h"

struct CajaAABB {
    glm::vec3 min;
    glm::vec3 max;
};

// Edificio de un piso construido por código a partir de un PlanoEdificio.
// La geometría está SEPARADA EN PARTES (piso_interior, pared_alta, pizarra, banca_madera,
// vidrio, ...) y cada parte tiene su propia textura, definida en
// config/escenarios/edificio.txt con líneas:
//     textura <parte> <archivo> [metros_por_repeticion] [opaco|recorte|mezcla]
// Si una textura no existe, la parte se dibuja con su color base.
//
// Vértice: posición (3), normal (3), uv (2). Las uv de las cajas están en metros
// reales divididos entre metros_por_repeticion, así la textura no se estira.
class Edificio {
public:
    // Lee medidas y texturas de rutaConfig (ver edificio.txt) y crea su propio programa GLSL
    // (Shaders/basicos/edificio.vert y .frag). Requiere el contexto OpenGL ya creado.
    explicit Edificio(const std::string& rutaConfig = "config/escenarios/edificio.txt");
    ~Edificio();
    Edificio(const Edificio&) = delete;
    Edificio& operator=(const Edificio&) = delete;

    // dirLuz = hacia dónde apunta la luz (la luz viaja en esa dirección).
    void dibujar(const glm::mat4& vista, const glm::mat4& proyeccion, const glm::vec3& posCamara,
                 const glm::vec3& dirLuz, const glm::vec3& colorLuz,
                 const std::vector<LuzPuntual>& luces = {}, float intensidadAmbiente = 1.0f,
                 bool mostrarTecho = true) const;

    const PlanoEdificio& plano() const { return plano_; }
    // Cajas de muros y mobiliario, para colisiones y para la estructura espacial.
    const std::vector<CajaAABB>& cajasColision() const { return colisiones_; }
    std::vector<std::string> nombresPartes() const;

private:
    enum class Modo { Opaco = 0, Recorte = 1, Mezcla = 2 };

    struct Parte {
        std::string nombre;
        std::string archivo;
        glm::vec3 color{1.f};
        float escalaUV = 1.f;
        Modo modo = Modo::Opaco;
        GLuint textura = 0;
        std::vector<float> vertices;  // se conservan en CPU para ray casting / BVH
        std::vector<unsigned> indices;
        GLuint vao = 0, vbo = 0, ebo = 0;
    };

    // Líneas de edificio.txt que nombran partes que aún no existen (los carteles)
    struct Pendiente {
        std::string nombre;
        std::string archivo;
        std::string linea;
    };

    // Construcción
    Parte* nuevaParte(const std::string& nombre, const std::string& archivo,
                      const glm::vec3& color, float escala, Modo modo = Modo::Opaco);
    Parte* buscar(const std::string& nombre);
    void aplicarOpciones(Parte& p, std::istringstream& ss);
    void crearPartes();
    void crearPrograma();
    void leerConfig(const std::string& ruta);
    void construirGeometria();
    void construirMobiliario();
    void crearSenales();
    void subirMallas();
    void cargarTexturas();

    // Primitivas. Caras de caja: 0:+X 1:-X 2:+Y 3:-Y 4:+Z 5:-Z
    void quadUV(Parte& p, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c,
                const glm::vec3& d, const glm::vec3& n, const glm::vec2* uv);
    void quad(Parte& p, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c,
              const glm::vec3& d, const glm::vec3& n);
    void quadDecal(Parte& p, const glm::vec3& centro, const glm::vec3& normal, float ancho,
                   float alto);
    void caja(Parte& p, glm::vec3 mn, glm::vec3 mx, Parte* pExt = nullptr, int caraExt = -1);
    void cilindro(Parte& p, float cx, float cz, float r, float y0, float y1, int lados = 12);

    // Muros
    void muroCaja(glm::vec3 mn, glm::vec3 mx, int caraExt);
    // Muro que corre a lo largo de Z (x entre xMin y xMax) con huecos ordenados
    void muroZ(float xMin, float xMax, float z0, float z1, float alto,
               const std::vector<Abertura>& ab, int caraExt = -1);
    // Muro que corre a lo largo de X (z entre zMin y zMax) con huecos ordenados
    void muroX(float zMin, float zMax, float x0, float x1, float alto,
               const std::vector<Abertura>& ab, int caraExt = -1);
    void hojaVidrio(float x0, float x1, float z0, float z1, float alto, bool alargadaZ);
    void ventanaZ(float xc, float z0, float z1, float y0, float y1);

    // Mobiliario. Coordenadas locales de un aula: u = distancia desde el muro del pasillo,
    // v = distancia desde el muro frontal (pizarra), lado = -1 oeste / +1 este.
    void cajaLocal(Parte* p, int lado, float zF, float u0, float u1, float y0, float y1,
                   float v0, float v1, bool colision);
    void pupitre(int lado, float zF, float u, float v);
    void amueblarAula(int i, int lado);
    void banca(int lado, float zc);
    void tacho(float x, float z);
    void cajaSolida(Parte& p, glm::vec3 mn, glm::vec3 mx);

    PlanoEdificio plano_;
    GLuint programa_ = 0;
    std::vector<Pendiente> pendientes_;
    std::vector<std::unique_ptr<Parte>> partes_;
    std::vector<CajaAABB> colisiones_;

    Parte *pPisoPasillo_ = nullptr, *pPisoAula_ = nullptr, *pPisoExterior_ = nullptr, *pTecho_ = nullptr;
    Parte *pCesped_ = nullptr, *pVereda_ = nullptr, *pSardinel_ = nullptr;
    Parte *pPista_ = nullptr, *pLineaPista_ = nullptr, *pLineaAmarilla_ = nullptr;
    Parte *pAlta_ = nullptr, *pBaja_ = nullptr, *pFachada_ = nullptr;
    Parte *pPuerta_ = nullptr, *pMarco_ = nullptr, *pVidrio_ = nullptr;
    Parte *pPizarra_ = nullptr, *pArmario_ = nullptr, *pTacho_ = nullptr, *pBanca_ = nullptr;
    Parte *pPupMad_ = nullptr, *pPupMet_ = nullptr;
};
