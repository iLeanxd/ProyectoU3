    #pragma once
    #include <GL/glew.h>      // siempre ANTES de GLFW
    #include <GLFW/glfw3.h>
    #include <memory>
    #include <string>
    #include <memory>
    #include "render/Shader.h"
    #include "camaras/Camara.h"
    #include "objetos/Suelo.h"
    #include "../objetos/Edificio.h"
    #include "camaras/Seguimiento.h"
    #include "render/CargadorModelo.h"
    #include "animacion/Animador.h"

// en private:


class Aplicacion {
public:
    Aplicacion(int ancho, int alto, const std::string& titulo);
    ~Aplicacion();
    void ejecutar();

private:
    void iniciarVentana();
    void crearEscena();
    void actualizarSimulacion(double dt);   // paso fijo
    void dibujar(double alpha);

    GLFWwindow* ventana_ = nullptr;
    int ancho_, alto_;
    std::string titulo_;

    std::unique_ptr<Shader> shader_;
    std::unique_ptr<Camara> camara_;
    std::unique_ptr<Suelo>  suelo_;
    std::unique_ptr<Edificio> edificio_;
    std::unique_ptr<Shader> shaderSkinning_;
    Animador animadorChica_;

    std::vector<SubMallaCargada> modeloChica_;
    Personaje chica_;
    int camaraActiva_ = 1;   // 1 = libre, 2 = chica

    static constexpr double SIM_DT = 1.0 / 60.0;
    
};