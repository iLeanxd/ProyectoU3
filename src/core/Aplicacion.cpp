#include "Aplicacion.h"
#include "camaras/CamaraLibre.h"
#include <stdexcept>
#include <iostream>
#include <glm/gtc/type_ptr.hpp>

static void alRedimensionar(GLFWwindow*, int w, int h) { glViewport(0, 0, w, h); }

Aplicacion::Aplicacion(int ancho, int alto, const std::string& titulo)
    : ancho_(ancho), alto_(alto), titulo_(titulo) {
    iniciarVentana();
    crearEscena();
}

Aplicacion::~Aplicacion() {
    // Los recursos GL se liberan ANTES de destruir el contexto
    edificio_.reset();
    suelo_.reset();
    shader_.reset();
    shaderSkinning_.reset();
    camara_.reset();
    modeloChica_.clear();
    if (ventana_) glfwDestroyWindow(ventana_);
    glfwTerminate();
}

void Aplicacion::iniciarVentana() {
#ifdef __linux__
    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
#endif

    if (!glfwInit()) throw std::runtime_error("No se pudo iniciar GLFW");

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    ventana_ = glfwCreateWindow(ancho_, alto_, titulo_.c_str(), nullptr, nullptr);
    if (!ventana_) throw std::runtime_error("No se pudo crear la ventana");

    glfwMakeContextCurrent(ventana_);
    glfwSetFramebufferSizeCallback(ventana_, alRedimensionar);

    glewExperimental = GL_TRUE;
    GLenum err = glewInit();
    if (err != GLEW_OK)
        throw std::runtime_error(std::string("No se pudo iniciar GLEW: ") +
                                 reinterpret_cast<const char*>(glewGetErrorString(err)));
    glGetError();

    glEnable(GL_DEPTH_TEST);
    std::cout << "OpenGL " << glGetString(GL_VERSION) << std::endl;
}

void Aplicacion::crearEscena() {
    shader_   = std::make_unique<Shader>("Shaders/basicos/phong.vert", "Shaders/basicos/phong.frag");
    camara_   = std::make_unique<CamaraLibre>();       // cámara inicial
    suelo_    = std::make_unique<Suelo>(60.0f, 60.0f); // 60 x 60 m: el edificio mide unos 52 m de largo
    edificio_ = std::make_unique<Edificio>();
    shaderSkinning_ = std::make_unique<Shader>("Shaders/skinning/skinning.vert", "Shaders/skinning/skinning.frag");
    modeloChica_    = CargadorModelo::cargarAnimado("Objetos/movibles/chica.glb", animadorChica_);

    chica_.posicion = glm::vec3(0.0f, 0.0f, 8.0f);
    chica_.giro     = 3.14159265f;   // mira a -Z
}

void Aplicacion::ejecutar() {
    double anterior = glfwGetTime();
    double acumulador = 0.0;

    while (!glfwWindowShouldClose(ventana_)) {
        double ahora = glfwGetTime();
        double dtFrame = ahora - anterior;
        anterior = ahora;
        if (dtFrame > 0.25) dtFrame = 0.25;
        acumulador += dtFrame;

        glfwPollEvents();
        if (glfwGetKey(ventana_, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(ventana_, GLFW_TRUE);

        if (glfwGetKey(ventana_, GLFW_KEY_1) == GLFW_PRESS) camaraActiva_ = 1;
        if (glfwGetKey(ventana_, GLFW_KEY_2) == GLFW_PRESS) camaraActiva_ = 2;

        if (camaraActiva_ == 1)
            camara_->actualizar(ventana_, dtFrame);  // la libre va a frecuencia de render

        while (acumulador >= SIM_DT) {
            actualizarSimulacion(SIM_DT);
            acumulador -= SIM_DT;
        }

        dibujar(acumulador / SIM_DT);
        glfwSwapBuffers(ventana_);
    }
}

void Aplicacion::actualizarSimulacion(double dt) {
    if (camaraActiva_ == 2) {
        chica_.actualizar(ventana_, static_cast<float>(dt));
        bool moviendose = (glfwGetKey(ventana_, GLFW_KEY_W) == GLFW_PRESS) ||
                          (glfwGetKey(ventana_, GLFW_KEY_S) == GLFW_PRESS);
        if (moviendose && animadorChica_.tieneAnimacion()) {
            animadorChica_.actualizar(dt);
        } else {
            animadorChica_.reiniciar();
        }
    } else {
        animadorChica_.reiniciar();
    }
    suelo_->actualizar(dt);
}

void Aplicacion::dibujar(double /*alpha*/) {
    int w, h; glfwGetFramebufferSize(ventana_, &w, &h);
    if (h == 0) return;

    glClearColor(0.53f, 0.70f, 0.88f, 1.0f);         // cielo
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glm::mat4 vista     = camara_->matrizVista();
    glm::vec3 posCamara = camara_->posicion();

    if (camaraActiva_ == 2) {
        vista = vistaSeguimiento(chica_);
        // posición de la cámara en el mundo, sacada de la inversa de V
        posCamara = glm::vec3(glm::inverse(vista)[3]);
    }

    const glm::mat4 proyeccion = camara_->matrizProyeccion(float(w) / float(h));
    const glm::vec3 dirLuz     = glm::normalize(glm::vec3(-0.4f, -1.0f, -0.3f));
    const glm::vec3 colorLuz(1.0f);

    if (shader_) {
        shader_->usar();
        shader_->setMat4("uVista", vista);
        shader_->setMat4("uProyeccion", proyeccion);
        shader_->setVec3("uPosCamara", posCamara);
        shader_->setVec3("uDirLuz", dirLuz);
        shader_->setVec3("uColorLuz", colorLuz);
        suelo_->dibujar(*shader_);
        shader_->setBool("uUsaTextura", false);
    }

    if (shaderSkinning_) {
        shaderSkinning_->usar();
        shaderSkinning_->setMat4("uVista", vista);
        shaderSkinning_->setMat4("uProyeccion", proyeccion);
        shaderSkinning_->setVec3("uPosCamara", posCamara);
        shaderSkinning_->setVec3("uDirLuz", dirLuz);
        shaderSkinning_->setVec3("uColorLuz", colorLuz);
        shaderSkinning_->setFloat("uAmbienteExtra", 0.0f);
        shaderSkinning_->setMat4("uModelo", chica_.modelo());
        shaderSkinning_->setBool("uCuadricula", false);
        shaderSkinning_->setInt("uTextura", 0);

        bool animada = animadorChica_.tieneAnimacion();
        shaderSkinning_->setBool("uAnimado", animada);
        if (animada) {
            shaderSkinning_->setMat4Array("uHuesos", animadorChica_.matricesHuesos());
        }

        glActiveTexture(GL_TEXTURE0);
        for (const SubMallaCargada& parte : modeloChica_) {
            const auto& textura = parte.material.textura;
            shaderSkinning_->setBool("uUsaTextura", textura != nullptr);
            shaderSkinning_->setVec3("uColor", parte.material.color);
            glBindTexture(GL_TEXTURE_2D, textura ? textura->id : 0);
            parte.malla->dibujar();
        }
        shaderSkinning_->setBool("uUsaTextura", false);
    }

    // El edificio activa su propio programa, por eso va después del suelo
    edificio_->dibujar(vista, proyeccion, posCamara, dirLuz, colorLuz);
}