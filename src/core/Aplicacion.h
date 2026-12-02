#pragma once
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <memory>
#include <string>
#include <vector>

#include "../ia/Npc.h"
#include "../ia/GestorDialogo.h"
#include "render/Shader.h"
#include "render/Malla.h"
#include "camaras/CamaraLibre.h"
#include "camaras/CamaraOrbital.h"
#include "../objetos/Edificio.h"
#include "camaras/Seguimiento.h"
#include "render/CargadorModelo.h"
#include "animacion/Animador.h"
#include "ui/TextoPantalla.h"
#include "ui/HudChat.h"
#include "audio/CapturaMicro.h"

enum class TipoEmergencia { Ninguna, Sismo, Incendio };

class Aplicacion {
public:
    Aplicacion(int ancho, int alto, const std::string& titulo);
    ~Aplicacion();
    void ejecutar();

private:
    void iniciarVentana();
    void crearEscena();
    void actualizarSimulacion(double dt);
    void dibujar(double alpha);
    void decirANpcs(const std::string& frase);
    void activarSismo();
    void activarIncendio();
    void calmar();
    std::string buscarChica() const;
    void dibujarEfectos(const glm::mat4& vista, const glm::mat4& proyeccion, const glm::vec3& posCamara,
                        const glm::vec3& dirLuz, const glm::vec3& colorLuz);

    struct NpcEnEscena {
        std::unique_ptr<Npc> npc;
        std::vector<SubMallaCargada> modelo;
        Animador animador;
        bool usaSkinning = false;
    };
    void crearNpc(const std::string& nombre, std::vector<std::string> ruta, float desfaseX,
                  const glm::vec3& colorProcedural);
    glm::vec3 posicionJugador() const;

    static void cbTecla(GLFWwindow* w, int key, int scancode, int action, int mods);
    static void cbCaracter(GLFWwindow* w, unsigned int codepoint);
    static void cbScroll(GLFWwindow* w, double xoff, double yoff);

    GLFWwindow* ventana_ = nullptr;
    int ancho_, alto_;
    std::string titulo_;

    std::unique_ptr<Shader> shader_;
    std::unique_ptr<CamaraLibre> camara_;
    std::unique_ptr<CamaraOrbital> orbital_;
    std::unique_ptr<Edificio> edificio_;
    std::unique_ptr<Shader> shaderSkinning_;
    Animador animadorChica_;

    std::vector<SubMallaCargada> modeloChica_;
    bool chicaDesdeGlb_ = false;
    Personaje chica_;
    int camaraActiva_ = 1;

    std::unique_ptr<GestorDialogo> dialogo_;
    std::unique_ptr<GrafoNavegacion> grafo_;
    std::vector<std::unique_ptr<NpcEnEscena>> npcs_;

    TextoPantalla texto_;
    HudChat hud_;
    CapturaMicro micro_;

    bool chatActivo_ = false;
    bool escapeCierraChat_ = false;
    std::string chatBuffer_;

    TipoEmergencia emergencia_ = TipoEmergencia::Ninguna;
    std::shared_ptr<Malla> llama_;
    std::shared_ptr<Malla> cubo_;
    glm::vec3 focoFuego_{2.5f, 0.0f, 4.5f};
    glm::vec3 balizaA_{0.0f, 3.05f, 2.0f};
    glm::vec3 balizaB_{0.0f, 3.05f, 20.0f};

    static constexpr double SIM_DT = 1.0 / 60.0;
};
