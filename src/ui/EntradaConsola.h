#pragma once
#include <string>

// Lee líneas de la terminal en un hilo aparte (std::getline bloquea) para poder escribirles
// a los NPC mientras la ventana 3D sigue corriendo.
class EntradaConsola {
public:
    static void iniciar();                 // una sola vez
    static bool tomar(std::string& linea); // saca una línea pendiente, si hay
};
