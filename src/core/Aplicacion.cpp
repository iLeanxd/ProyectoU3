#include "Aplicacion.h"
#include "../ia/ClienteDeepSeek.h"
#include "../ui/EntradaConsola.h"
#include "../navegacion/Colisiones.h"
#include "render/MallaProcedural.h"
#include <stdexcept>
#include <iostream>
#include <fstream>
#include <cmath>
#include <cctype>
#include <algorithm>
#ifdef __linux__
#include <unistd.h>
#endif
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>

static void alRedimensionar(GLFWwindow*, int w, int h) { glViewport(0, 0, w, h); }

namespace {

std::string enMinusculas(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool contiene(const std::string& t, const char* clave) {
    return t.find(clave) != std::string::npos;
}

std::shared_ptr<Malla> crearLlama() {
    std::vector<Vertice> v;
    std::vector<unsigned> idx;
    const int lados = 9;
    const float dosPi = 6.2831853f;
    auto push = [&](const glm::vec3& p, const glm::vec3& n) {
        Vertice vert{};
        vert.posicion = p;
        vert.normal = glm::normalize(n);
        v.push_back(vert);
        return static_cast<unsigned>(v.size() - 1);
    };
    const unsigned punta = push({0.f, 1.4f, 0.f}, {0.f, 1.f, 0.f});
    const unsigned base = static_cast<unsigned>(v.size());
    for (int i = 0; i < lados; ++i) {
        const float t = dosPi * static_cast<float>(i) / lados;
        const glm::vec3 p(std::cos(t) * 0.32f, 0.f, std::sin(t) * 0.32f);
        push(p, glm::vec3(p.x, 0.35f, p.z));
    }
    for (int i = 0; i < lados; ++i) {
        idx.insert(idx.end(), {punta, base + static_cast<unsigned>(i),
                               base + static_cast<unsigned>((i + 1) % lados)});
    }
    return std::make_shared<Malla>(v, idx);
}

std::shared_ptr<Malla> crearCubo() {
    const glm::vec3 p[8] = {
        {-0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, -0.5f}, {0.5f, 0.5f, -0.5f}, {-0.5f, 0.5f, -0.5f},
        {-0.5f, -0.5f,  0.5f}, {0.5f, -0.5f,  0.5f}, {0.5f, 0.5f,  0.5f}, {-0.5f, 0.5f,  0.5f},
    };
    const unsigned caras[6][4] = {
        {0, 1, 2, 3}, {5, 4, 7, 6}, {4, 0, 3, 7}, {1, 5, 6, 2}, {3, 2, 6, 7}, {4, 5, 1, 0},
    };
    const glm::vec3 normales[6] = {
        {0, 0, -1}, {0, 0, 1}, {-1, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, -1, 0},
    };
    std::vector<Vertice> v;
    std::vector<unsigned> idx;
    for (int f = 0; f < 6; ++f) {
        const unsigned base = static_cast<unsigned>(v.size());
        for (int i = 0; i < 4; ++i) {
            Vertice vert{};
            vert.posicion = p[caras[f][i]];
            vert.normal = normales[f];
            v.push_back(vert);
        }
        idx.insert(idx.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }
    return std::make_shared<Malla>(v, idx);
}

}  // namespace

Aplicacion::Aplicacion(int ancho, int alto, const std::string& titulo)
    : ancho_(ancho), alto_(alto), titulo_(titulo) {
    iniciarVentana();
    crearEscena();
}

Aplicacion::~Aplicacion() {
    micro_.detener();
    dialogo_.reset();
    npcs_.clear();
    grafo_.reset();
    edificio_.reset();
    shader_.reset();
    shaderSkinning_.reset();
    camara_.reset();
    orbital_.reset();
    llama_.reset();
    cubo_.reset();
    modeloChica_.clear();
    if (ventana_) glfwDestroyWindow(ventana_);
    glfwTerminate();
}

void Aplicacion::cbTecla(GLFWwindow* w, int key, int, int action, int) {
    auto* app = static_cast<Aplicacion*>(glfwGetWindowUserPointer(w));
    if (!app || (action != GLFW_PRESS && action != GLFW_REPEAT)) return;

    if (app->chatActivo_) {
        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
            app->chatActivo_ = false;
            app->chatBuffer_.clear();
            app->escapeCierraChat_ = true;
            return;
        }
        if ((key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER) && action == GLFW_PRESS) {
            if (!app->chatBuffer_.empty()) app->decirANpcs(app->chatBuffer_);
            app->chatBuffer_.clear();
            app->chatActivo_ = false;
            return;
        }
        if (key == GLFW_KEY_BACKSPACE && !app->chatBuffer_.empty())
            app->chatBuffer_.pop_back();
        return;
    }

    if ((key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER) && action == GLFW_PRESS) {
        app->chatActivo_ = true;
        app->chatBuffer_.clear();
    }
}

void Aplicacion::cbCaracter(GLFWwindow* w, unsigned int cp) {
    auto* app = static_cast<Aplicacion*>(glfwGetWindowUserPointer(w));
    if (!app || !app->chatActivo_ || app->chatBuffer_.size() >= 160) return;
    if (cp < 32 || cp == 127 || cp > 255) return;
    app->chatBuffer_.push_back(static_cast<char>(cp));
}

void Aplicacion::cbScroll(GLFWwindow* w, double, double yoff) {
    auto* app = static_cast<Aplicacion*>(glfwGetWindowUserPointer(w));
    if (!app || app->chatActivo_ || app->camaraActiva_ != 3 || !app->orbital_) return;
    app->orbital_->acercar(static_cast<float>(yoff) * 1.6f);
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
    glfwSetWindowUserPointer(ventana_, this);
    glfwSetKeyCallback(ventana_, &Aplicacion::cbTecla);
    glfwSetCharCallback(ventana_, &Aplicacion::cbCaracter);
    glfwSetScrollCallback(ventana_, &Aplicacion::cbScroll);

    glewExperimental = GL_TRUE;
    GLenum err = glewInit();
    if (err != GLEW_OK)
        throw std::runtime_error(std::string("No se pudo iniciar GLEW: ") +
                                 reinterpret_cast<const char*>(glewGetErrorString(err)));
    glGetError();
    glEnable(GL_DEPTH_TEST);
    std::cout << "OpenGL " << glGetString(GL_VERSION) << std::endl;
}

std::string Aplicacion::buscarChica() const {
    std::vector<std::string> rutas = {
        "Objetos/movibles/chica.glb",
        "Objetos/chica.glb",
        "chica.glb",
        "../Objetos/movibles/chica.glb",
        "../../Objetos/movibles/chica.glb",
    };
#ifdef __linux__
    char buf[1024];
    const ssize_t n = ::readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
        std::string dir(buf);
        const auto barra = dir.find_last_of('/');
        if (barra != std::string::npos) dir.resize(barra);
        rutas.push_back(dir + "/Objetos/movibles/chica.glb");
        rutas.push_back(dir + "/../Objetos/movibles/chica.glb");
    }
#endif
    for (const std::string& r : rutas) {
        std::ifstream f(r, std::ios::binary);
        if (f) return r;
    }
    return "Objetos/movibles/chica.glb";
}

void Aplicacion::crearEscena() {
    shader_   = std::make_unique<Shader>("Shaders/basicos/phong.vert", "Shaders/basicos/phong.frag");
    camara_   = std::make_unique<CamaraLibre>();
    orbital_  = std::make_unique<CamaraOrbital>();
    edificio_ = std::make_unique<Edificio>();
    shaderSkinning_ = std::make_unique<Shader>("Shaders/skinning/skinning.vert", "Shaders/skinning/skinning.frag");
    llama_ = crearLlama();
    cubo_ = crearCubo();

    camara_->establecerResolver([this](const glm::vec3& desde, const glm::vec3& hasta) {
        if (!edificio_) return hasta;
        return Colisiones::deslizar(edificio_->cajasColision(), desde, hasta, 0.30f, 1.45f, 0.30f);
    });

    const PlanoEdificio& plano = edificio_->plano();
    const float largo = plano.largoPasillo();
    const float xi = plano.anchoPasillo * 0.5f + plano.grosorMuro;
    orbital_->setObjetivo(glm::vec3(0.0f, plano.altoPiso * 0.42f, largo * 0.5f));
    const float alcance = std::max(xi + plano.profundidadAula, largo * 0.5f);
    orbital_->setDistancia(alcance + 14.0f);
    focoFuego_ = glm::vec3(xi + 1.15f, 0.0f, plano.centroPuertaAula(0));
    balizaA_ = glm::vec3(0.0f, plano.altoPiso - 0.28f, 1.6f);
    balizaB_ = glm::vec3(0.0f, plano.altoPiso - 0.28f, std::max(2.0f, largo - 1.6f));

    const char* fuentes[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/SlidesCarnival/google/ABeeZee/ABeeZee-Regular.ttf",
        "/usr/share/fonts/truetype/freefont/FreeSans.ttf"
    };
    bool fuenteOk = false;
    for (const char* f : fuentes) {
        if (texto_.cargarFuente(f, 26)) { fuenteOk = true; break; }
    }
    if (!fuenteOk) std::cerr << "[HUD] No se encontró fuente TTF; el texto en pantalla no se verá\n";

    if (micro_.iniciar()) {
        hud_.agregar("Sistema", "Micrófono listo. Enter abre el chat.", glm::vec3(0.4f, 0.9f, 0.5f));
    } else {
        hud_.agregar("Sistema", "Sin micrófono. Enter abre el chat para escribir.", glm::vec3(0.95f, 0.7f, 0.3f));
    }
    hud_.establecerAyuda("Enter chat | 1 libre (flechas y Z/C) | 2 seguir | 3 orbital | E sismo | F incendio | R calma");

    const std::string rutaChica = buscarChica();
    glm::vec3 bmin(0.0f), bmax(0.0f);
    modeloChica_ = CargadorModelo::cargarAnimado(rutaChica, animadorChica_, &bmin, &bmax);
    chicaDesdeGlb_ = !modeloChica_.empty();
    if (!chicaDesdeGlb_) {
        std::cout << "[Aviso] No se encontró chica.glb (Objetos/movibles/chica.glb) → personaje procedural\n";
        modeloChica_ = MallaProcedural::crearPersonaje(glm::vec3(0.85f, 0.45f, 0.55f));
        chica_.escala = 1.0f;
    } else {
        const float alto = bmax.y - bmin.y;
        // Bind diminuto (el GLB actual ~0.016): se lleva a ~1.65 m.
        // Si ya mide como una persona, se usa el archivo tal cual, sin el ×100 fijo.
        chica_.escala = (alto > 1e-4f && alto < 0.5f) ? (1.65f / alto) : 1.0f;
        std::cout << "[Chica] GLB directo: " << rutaChica
                  << " alto=" << alto << " escala=" << chica_.escala << "\n";
    }
    chica_.posicion = glm::vec3(0.0f, 0.0f, 8.0f);
    chica_.giro     = 3.14159265f;

    if (auto cliente = ClienteDeepSeek::desdeEntorno()) {
        dialogo_ = std::make_unique<GestorDialogo>(std::move(cliente));
        hud_.agregar("Sistema", "DeepSeek conectado (IA de diálogo)", glm::vec3(0.5f, 0.8f, 1.f));
    } else {
        hud_.agregar("Sistema", "Sin DEEPSEEK_API_KEY → respuestas por reglas", glm::vec3(0.9f, 0.8f, 0.4f));
    }
    EntradaConsola::iniciar();

    grafo_ = std::make_unique<GrafoNavegacion>(GrafoNavegacion::desdePlano(edificio_->plano()));

    crearNpc("Leandro", {"pasillo_1", "pasillo_2", "pasillo_3", "pasillo_fondo"}, -0.7f,
             glm::vec3(0.25f, 0.7f, 0.35f));
    crearNpc("Burgos", {"pasillo_fondo", "pasillo_3", "pasillo_2", "pasillo_1", "pasillo_entrada"}, 0.7f,
             glm::vec3(0.85f, 0.35f, 0.25f));

    hud_.agregar("Sistema", "Chocas con muros, pupitres, bancas y armarios.", glm::vec3(0.7f, 0.85f, 1.f));
}

void Aplicacion::crearNpc(const std::string& nombre, std::vector<std::string> ruta, float desfaseX,
                          const glm::vec3& colorProcedural) {
    auto e = std::make_unique<NpcEnEscena>();
    e->npc = std::make_unique<Npc>(nombre, *grafo_, std::move(ruta), desfaseX);

    HudChat* hudPtr = &hud_;
    e->npc->alResponder([hudPtr](const std::string& quien, const std::string& texto) {
        glm::vec3 col = (quien == "Leandro") ? glm::vec3(0.5f, 1.f, 0.6f)
                      : (quien == "Burgos")  ? glm::vec3(1.f, 0.6f, 0.5f)
                                             : glm::vec3(1.f);
        hudPtr->agregar(quien, texto, col);
        std::cout << "[" << quien << "] " << texto << std::endl;
    });

    if (dialogo_) {
        GestorDialogo* gestor = dialogo_.get();
        e->npc->conectarIA([gestor](Npc& n, std::vector<MensajeLLM> mensajes) {
            gestor->preguntar(&n, std::move(mensajes));
        });
    }

    // El GLB de la jugadora no se reutiliza: los NPC quedan con color propio.
    e->modelo = MallaProcedural::crearPersonaje(colorProcedural);
    e->usaSkinning = false;
    npcs_.push_back(std::move(e));
}

glm::vec3 Aplicacion::posicionJugador() const {
    return camaraActiva_ == 1 ? camara_->posicion() : chica_.posicion;
}

void Aplicacion::activarSismo() {
    const bool ya = emergencia_ == TipoEmergencia::Sismo;
    emergencia_ = TipoEmergencia::Sismo;
    hud_.establecerEstado("SISMO  —  evacuar a la zona segura, frente a la puerta", glm::vec3(1.f, 0.35f, 0.25f));
    if (!ya) hud_.agregar("Sistema", "¡Alarma sísmica! Evacuación.", glm::vec3(1.f, 0.35f, 0.25f));
    for (auto& e : npcs_) e->npc->iniciarEvacuacion();
}

void Aplicacion::activarIncendio() {
    const bool ya = emergencia_ == TipoEmergencia::Incendio;
    emergencia_ = TipoEmergencia::Incendio;
    hud_.establecerEstado("INCENDIO  —  hay fuego en el aula. Sal a la zona segura", glm::vec3(1.f, 0.55f, 0.15f));
    if (!ya) hud_.agregar("Sistema", "¡Incendio en el aula del este! Evacuación.", glm::vec3(1.f, 0.45f, 0.15f));
    for (auto& e : npcs_) e->npc->iniciarEvacuacion();
}

void Aplicacion::calmar() {
    if (emergencia_ == TipoEmergencia::Ninguna) return;
    emergencia_ = TipoEmergencia::Ninguna;
    hud_.establecerEstado("", glm::vec3(1.f));
    hud_.agregar("Sistema", "Fin de la emergencia. Pueden volver.", glm::vec3(0.4f, 0.9f, 0.5f));
    for (auto& e : npcs_) e->npc->terminarEmergencia();
}

void Aplicacion::decirANpcs(const std::string& frase) {
    hud_.agregar("Tú", frase, glm::vec3(0.85f, 0.9f, 1.f));
    std::cout << "[Tú] " << frase << std::endl;
    const glm::vec3 pos = posicionJugador();
    for (auto& e : npcs_) e->npc->escuchar(frase, pos);

    const std::string f = enMinusculas(frase);
    const bool calma = (contiene(f, "fin de") || contiene(f, "falsa") || contiene(f, "calma")) &&
                       (contiene(f, "emergencia") || contiene(f, "alarma") || contiene(f, "incendio") ||
                        contiene(f, "sismo") || contiene(f, "fuego"));
    if (calma)
        calmar();
    else if (contiene(f, "incendio") || contiene(f, "fuego") || contiene(f, "llamas"))
        activarIncendio();
    else if (contiene(f, "sismo") || contiene(f, "temblor") || contiene(f, "terremoto") ||
             contiene(f, "alarma"))
        activarSismo();
}

void Aplicacion::ejecutar() {
    double anterior = glfwGetTime();
    double acumulador = 0.0;

    bool prevE = false, prevF = false, prevR = false;
    auto flanco = [this](int tecla, bool& previo) {
        const bool ahora = glfwGetKey(ventana_, tecla) == GLFW_PRESS;
        const bool resultado = ahora && !previo;
        previo = ahora;
        return resultado;
    };

    while (!glfwWindowShouldClose(ventana_)) {
        double ahora = glfwGetTime();
        double dtFrame = ahora - anterior;
        anterior = ahora;
        if (dtFrame > 0.25) dtFrame = 0.25;
        acumulador += dtFrame;

        glfwPollEvents();
        const bool esc = glfwGetKey(ventana_, GLFW_KEY_ESCAPE) == GLFW_PRESS;
        if (!esc) escapeCierraChat_ = false;
        else if (!chatActivo_ && !escapeCierraChat_)
            glfwSetWindowShouldClose(ventana_, GLFW_TRUE);

        if (!chatActivo_) {
            const int antes = camaraActiva_;
            if (glfwGetKey(ventana_, GLFW_KEY_1) == GLFW_PRESS) camaraActiva_ = 1;
            if (glfwGetKey(ventana_, GLFW_KEY_2) == GLFW_PRESS) camaraActiva_ = 2;
            if (glfwGetKey(ventana_, GLFW_KEY_3) == GLFW_PRESS) camaraActiva_ = 3;
            if (antes == 1 && camaraActiva_ != 1) camara_->soltarCursor(ventana_);

            if (flanco(GLFW_KEY_E, prevE)) activarSismo();
            if (flanco(GLFW_KEY_F, prevF)) activarIncendio();
            if (flanco(GLFW_KEY_R, prevR)) calmar();
        }

        std::string linea;
        while (EntradaConsola::tomar(linea)) decirANpcs(linea);

        if (dialogo_) dialogo_->procesar();

        if (!chatActivo_) {
            if (camaraActiva_ == 1)
                camara_->actualizar(ventana_, dtFrame);
            else if (camaraActiva_ == 3)
                orbital_->actualizar(ventana_, dtFrame);
        }

        while (acumulador >= SIM_DT) {
            actualizarSimulacion(SIM_DT);
            acumulador -= SIM_DT;
        }

        hud_.establecerEntrada(chatActivo_, chatBuffer_);
        hud_.actualizar(static_cast<float>(dtFrame));
        dibujar(acumulador / SIM_DT);
        glfwSwapBuffers(ventana_);
    }
}

void Aplicacion::actualizarSimulacion(double dt) {
    if (camaraActiva_ == 2 && !chatActivo_) {
        chica_.actualizar(ventana_, static_cast<float>(dt),
                          [this](const glm::vec3& desde, const glm::vec3& hasta) {
                              if (!edificio_) return hasta;
                              return Colisiones::deslizar(edificio_->cajasColision(), desde, hasta,
                                                          0.22f, 0.0f, 1.70f);
                          });
        const bool moviendose = (glfwGetKey(ventana_, GLFW_KEY_W) == GLFW_PRESS) ||
                                (glfwGetKey(ventana_, GLFW_KEY_S) == GLFW_PRESS);
        if (moviendose && animadorChica_.tieneAnimacion())
            animadorChica_.actualizar(dt);
        else
            animadorChica_.reiniciar();
    } else {
        animadorChica_.reiniciar();
    }

    for (auto& e : npcs_) {
        e->npc->actualizar(static_cast<float>(dt));
        if (e->usaSkinning) {
            const float v = e->npc->velocidad();
            if (v > 0.f && e->animador.tieneAnimacion())
                e->animador.actualizar(dt * (v / e->npc->velCaminar));
            else
                e->animador.reiniciar();
        }
    }
}

void Aplicacion::dibujarEfectos(const glm::mat4& vista, const glm::mat4& proyeccion,
                                const glm::vec3& posCamara, const glm::vec3& dirLuz,
                                const glm::vec3& colorLuz) {
    if (!shader_ || !llama_ || !cubo_) return;
    shader_->usar();
    shader_->setMat4("uVista", vista);
    shader_->setMat4("uProyeccion", proyeccion);
    shader_->setVec3("uPosCamara", posCamara);
    shader_->setVec3("uDirLuz", dirLuz);
    shader_->setVec3("uColorLuz", colorLuz);
    shader_->setBool("uUsaTextura", false);
    shader_->setBool("uCuadricula", false);
    shader_->setFloat("uAmbienteExtra", 1.1f);

    const float t = static_cast<float>(glfwGetTime());
    if (emergencia_ == TipoEmergencia::Incendio) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        for (int i = 0; i < 3; ++i) {
            const float s = 0.82f + 0.22f * std::sin(t * (7.0f + i) + i * 1.7f);
            const glm::vec3 color = (i == 0) ? glm::vec3(1.0f, 0.28f, 0.04f)
                                  : (i == 1) ? glm::vec3(1.0f, 0.55f, 0.08f)
                                             : glm::vec3(1.0f, 0.9f, 0.35f);
            glm::mat4 m = glm::translate(glm::mat4(1.0f), focoFuego_ + glm::vec3(0.f, 0.05f * i, 0.f));
            m = glm::rotate(m, t * (1.4f + 0.4f * i), glm::vec3(0.f, 1.f, 0.f));
            m = glm::scale(m, glm::vec3(0.55f + 0.12f * i, s * (1.25f - 0.28f * i), 0.55f + 0.12f * i));
            shader_->setMat4("uModelo", m);
            shader_->setVec3("uColor", color);
            llama_->dibujar();
        }
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    if (emergencia_ != TipoEmergencia::Ninguna) {
        const float pulso = 0.5f + 0.5f * std::sin(t * 14.0f);
        const glm::vec3 apagado(0.15f, 0.05f, 0.05f);
        const glm::vec3 encendido = emergencia_ == TipoEmergencia::Incendio
                                        ? glm::vec3(1.0f, 0.45f, 0.05f)
                                        : glm::vec3(1.0f, 0.08f, 0.08f);
        shader_->setVec3("uColor", glm::mix(apagado, encendido, pulso));
        shader_->setFloat("uAmbienteExtra", 0.6f + pulso);
        for (const glm::vec3& b : {balizaA_, balizaB_}) {
            glm::mat4 m = glm::translate(glm::mat4(1.0f), b);
            m = glm::scale(m, glm::vec3(0.18f, 0.12f, 0.18f));
            shader_->setMat4("uModelo", m);
            cubo_->dibujar();
        }
    }
    shader_->setFloat("uAmbienteExtra", 0.0f);
}

void Aplicacion::dibujar(double /*alpha*/) {
    int w, h;
    glfwGetFramebufferSize(ventana_, &w, &h);
    if (h == 0) return;

    const float tiempo = static_cast<float>(glfwGetTime());
    glm::vec3 clear(0.53f, 0.70f, 0.88f);
    glm::vec3 colorLuz(1.0f);
    glm::vec3 dirLuz = glm::normalize(glm::vec3(-0.4f, -1.0f, -0.3f));
    if (emergencia_ == TipoEmergencia::Incendio) {
        const float p = 0.5f + 0.5f * std::sin(tiempo * 11.0f);
        clear = glm::mix(glm::vec3(0.18f, 0.07f, 0.05f), glm::vec3(0.45f, 0.12f, 0.04f), p);
        colorLuz = glm::mix(glm::vec3(1.0f, 0.55f, 0.2f), glm::vec3(1.0f, 0.25f, 0.05f), p);
        dirLuz = glm::normalize(glm::vec3(-0.2f, -0.6f, -0.5f));
    } else if (emergencia_ == TipoEmergencia::Sismo) {
        const float p = 0.5f + 0.5f * std::sin(tiempo * 8.0f);
        clear = glm::mix(clear, glm::vec3(0.55f, 0.15f, 0.12f), 0.35f * p);
    }

    glClearColor(clear.r, clear.g, clear.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glm::mat4 vista     = camara_->matrizVista();
    glm::vec3 posCamara = camara_->posicion();
    if (camaraActiva_ == 2) {
        vista = vistaSeguimiento(chica_);
        posCamara = glm::vec3(glm::inverse(vista)[3]);
    } else if (camaraActiva_ == 3) {
        vista = orbital_->matrizVista();
        posCamara = orbital_->posicion();
    }

    if (emergencia_ == TipoEmergencia::Sismo) {
        const glm::vec3 sacudida(std::sin(tiempo * 27.0f) * 0.05f,
                                 std::cos(tiempo * 41.0f) * 0.03f,
                                 std::sin(tiempo * 17.0f) * 0.02f);
        vista = glm::translate(glm::mat4(1.0f), sacudida) * vista;
        vista = glm::rotate(vista, std::sin(tiempo * 23.0f) * 0.012f, glm::vec3(0.f, 0.f, 1.f));
    }

    const glm::mat4 proyeccion = camara_->matrizProyeccion(float(w) / float(h));

    auto dibujarConSkinning = [&](const glm::mat4& modelo, Animador& animador,
                                  const std::vector<SubMallaCargada>& partes) {
        if (!shaderSkinning_) return;
        shaderSkinning_->usar();
        shaderSkinning_->setMat4("uVista", vista);
        shaderSkinning_->setMat4("uProyeccion", proyeccion);
        shaderSkinning_->setVec3("uPosCamara", posCamara);
        shaderSkinning_->setVec3("uDirLuz", dirLuz);
        shaderSkinning_->setVec3("uColorLuz", colorLuz);
        shaderSkinning_->setFloat("uAmbienteExtra", 0.15f);
        shaderSkinning_->setBool("uCuadricula", false);
        shaderSkinning_->setInt("uTextura", 0);
        shaderSkinning_->setMat4("uModelo", modelo);
        const bool animada = animador.tieneAnimacion();
        shaderSkinning_->setBool("uAnimado", animada);
        if (animada) shaderSkinning_->setMat4Array("uHuesos", animador.matricesHuesos());
        glActiveTexture(GL_TEXTURE0);
        for (const SubMallaCargada& parte : partes) {
            const auto& textura = parte.material.textura;
            shaderSkinning_->setBool("uUsaTextura", textura != nullptr);
            shaderSkinning_->setVec3("uColor", parte.material.color);
            glBindTexture(GL_TEXTURE_2D, textura ? textura->id : 0);
            parte.malla->dibujar();
        }
    };

    auto dibujarProcedural = [&](const glm::mat4& modelo,
                                 const std::vector<SubMallaCargada>& partes) {
        if (!shader_) return;
        shader_->usar();
        shader_->setMat4("uVista", vista);
        shader_->setMat4("uProyeccion", proyeccion);
        shader_->setVec3("uPosCamara", posCamara);
        shader_->setVec3("uDirLuz", dirLuz);
        shader_->setVec3("uColorLuz", colorLuz);
        shader_->setFloat("uAmbienteExtra", 0.0f);
        shader_->setMat4("uModelo", modelo);
        shader_->setBool("uUsaTextura", false);
        shader_->setBool("uCuadricula", false);
        for (const SubMallaCargada& parte : partes) {
            shader_->setVec3("uColor", parte.material.color);
            parte.malla->dibujar();
        }
    };

    auto matrizNpc = [](const glm::vec3& pos, float yaw) {
        glm::mat4 m = glm::translate(glm::mat4(1.f), pos);
        m = glm::rotate(m, yaw, glm::vec3(0.f, 1.f, 0.f));
        return m;
    };

    if (!modeloChica_.empty()) {
        const glm::mat4 modelo = chica_.modelo();
        if (chicaDesdeGlb_ && animadorChica_.tieneAnimacion())
            dibujarConSkinning(modelo, animadorChica_, modeloChica_);
        else
            dibujarProcedural(modelo, modeloChica_);
    }

    for (auto& e : npcs_) {
        glm::mat4 modelo = matrizNpc(e->npc->posicion(), e->npc->yaw());
        if (e->usaSkinning)
            dibujarConSkinning(modelo, e->animador, e->modelo);
        else
            dibujarProcedural(modelo, e->modelo);
    }

    edificio_->dibujar(vista, proyeccion, posCamara, dirLuz, colorLuz);
    dibujarEfectos(vista, proyeccion, posCamara, dirLuz, colorLuz);

    if (micro_.disponible()) {
        const float e = micro_.energia();
        const std::string estadoMic = e > 0.08f ? "MIC: hablando..." : "MIC: escuchando";
        const glm::vec3 colMic = e > 0.08f ? glm::vec3(0.3f, 1.f, 0.4f) : glm::vec3(0.7f, 0.75f, 0.8f);
        texto_.dibujar(estadoMic, std::max(18.f, float(w) - 230.f), 28.f, 0.7f, colMic);
    }
    const char* nombreCam = camaraActiva_ == 1 ? "CAM 1  libre" :
                            camaraActiva_ == 2 ? "CAM 2  personaje" : "CAM 3  orbital";
    texto_.dibujar(nombreCam, float(w) - 230.f, 52.f, 0.62f, glm::vec3(0.85f, 0.9f, 1.f));
    hud_.dibujar(texto_, w, h);
}
