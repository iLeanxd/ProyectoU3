#pragma once
#include <glm/glm.hpp>
#include <string>
#include <vector>

// Datos del plano del edificio de UN piso (sin geometría OpenGL).
// Todas las medidas están en metros y son PROVISIONALES hasta el trabajo de campo;
// se pueden sobrescribir desde config/escenarios/edificio.txt (líneas "medida clave valor").
//
// Ejes: X = ancho (izquierda-derecha), Y = altura, Z = a lo largo del pasillo.
// El pasillo va de z = 0 (puerta principal) a z = largoPasillo() (fondo).
// Aulas al oeste (x < 0, "O") y al este (x > 0, "E"); la numeración empieza en la entrada.

struct Abertura {
    float inicio;       // coordenada a lo largo del muro donde empieza el hueco
    float fin;          // coordenada donde termina
    float alto;         // borde superior del hueco (arriba va el dintel)
    float base = 0.f;   // borde inferior: 0 = puerta, > 0 = ventana con antepecho
};

struct Ambiente {
    std::string nombre;
    glm::vec2 min;  // esquina mínima (x, z) del interior libre
    glm::vec2 max;  // esquina máxima (x, z)
};

// Puerta o paso entre dos ambientes: base del grafo de navegación (A*).
struct Conexion {
    std::string nombre;
    std::string desde;
    std::string hasta;  // "exterior" si sale del edificio
    glm::vec3 centro;
    float ancho;
    bool esSalida;
};

// Cartel o afiche pegado a un muro (un quad con su propia textura).
struct Senal {
    std::string nombre;   // nombre de la parte en el Edificio (y en edificio.txt)
    std::string archivo;  // textura por defecto
    glm::vec3 color;      // color de reemplazo si falta la textura
    glm::vec3 centro;
    glm::vec3 normal;     // hacia donde mira (sale del muro)
    float ancho, alto;
    bool recorte = true;  // true: íconos con transparencia; false: foto opaca (murales)
};

class PlanoEdificio {
public:
    // Medidas provisionales (m)
    float anchoPasillo = 3.0f;
    int   aulasPorLado = 3;
    float largoAula = 9.0f;          // a lo largo de Z
    float profundidadAula = 8.0f;    // a lo largo de X, interior libre
    float altoPiso = 3.4f;
    float grosorMuro = 0.2f;
    float alturaZocalo = 1.2f;       // franja baja de la pared (color distinto)
    float anchoPuerta = 1.0f;        // puertas de aula
    float altoPuerta = 2.2f;
    float anchoPuertaPrincipal = 2.4f;  // única entrada grande
    float altoPuertaPrincipal = 2.6f;
    int   salidaEmergencia = 1;      // 1: puerta de emergencia al fondo del pasillo, 0: sin ella
    float anchoSalidaEmergencia = 1.2f;
    int   ventanasPorAula = 2;       // en el muro exterior
    float anchoVentana = 2.0f;
    float alturaAntepecho = 1.0f;
    float alturaVentana = 2.7f;      // borde superior de la ventana
    int   pupitresFilas = 6;
    int   pupitresColumnas = 6;
    float zonaSeguraDist = 10.f;     // la zona segura (punto de reunión en sismo) queda afuera,
                                     // a esta distancia frente a la puerta principal

    glm::vec3 zonaSegura() const { return glm::vec3(0.f, 0.f, -zonaSeguraDist); }

    // Lee las líneas "medida <clave> <valor>"; si el archivo no existe usa lo provisional.
    static PlanoEdificio desdeArchivo(const std::string& ruta);

    float largoPasillo() const { return aulasPorLado * largoAula; }
    float centroPuertaAula(int i) const { return largoAula * (static_cast<float>(i) + 0.5f); }
    // Cara del muro frontal del aula (donde va la pizarra) y del muro del fondo, en Z
    float zFrenteAula(int i) const { return i == 0 ? 0.f : largoAula * i + grosorMuro * 0.5f; }
    float zFondoAula(int i) const {
        return i == aulasPorLado - 1 ? largoPasillo() : largoAula * (i + 1) - grosorMuro * 0.5f;
    }

    std::vector<Ambiente> ambientes() const;
    std::vector<Conexion> conexiones() const;
    std::vector<Senal> senales() const;
};
