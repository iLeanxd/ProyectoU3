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
    auto rep = [&](const char* a, const char* b) {
        size_t p = 0;
        const size_t la = std::char_traits<char>::length(a);
        const size_t lb = std::char_traits<char>::length(b);
        while ((p = s.find(a, p)) != std::string::npos) {
            s.replace(p, la, b);
            p += lb;
        }
    };
    rep("Á", "a"); rep("á", "a");
    rep("É", "e"); rep("é", "e");
    rep("Í", "i"); rep("í", "i");
    rep("Ó", "o"); rep("ó", "o");
    rep("Ú", "u"); rep("ú", "u");
    rep("Ü", "u"); rep("ü", "u");
    rep("Ñ", "n"); rep("ñ", "n");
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
    voz_.detener();
    dialogo_.reset();
    npcs_.clear();
    grafo_.reset();
    edificio_.reset();
    shader_.reset();
    shaderSkinning_.reset();
    camara_.reset();
    orbital_.reset();
    orbitalNpc_.reset();
    llama_.reset();
    cubo_.reset();
    modeloChica_.clear();
    if (ventana_) glfwDestroyWindow(ventana_);
    glfwTerminate();
}

void Aplicacion::cbTecla(GLFWwindow* w, int key, int, int action, int) {
    auto* app = static_cast<Aplicacion*>(glfwGetWindowUserPointer(w));
    if (!app) return;
    if (action == GLFW_RELEASE) {
        if (key == GLFW_KEY_MINUS || key == GLFW_KEY_KP_SUBTRACT || key == GLFW_KEY_SLASH)
            app->techoTeclaBloqueada_ = false;
        return;
    }
    if (action != GLFW_PRESS && action != GLFW_REPEAT) return;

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
    if (!app) return;
    if (!app->chatActivo_) {
        if (app->camaraActiva_ == 3 && cp == '-' && !app->techoTeclaBloqueada_) {
            app->mostrarTecho_ = !app->mostrarTecho_;
            app->techoTeclaBloqueada_ = true;
        }
        return;
    }
    if (app->chatBuffer_.size() >= 160) return;
    if (cp < 32 || cp == 127 || cp > 255) return;
    app->chatBuffer_.push_back(static_cast<char>(cp));
}

void Aplicacion::cbScroll(GLFWwindow* w, double, double yoff) {
    auto* app = static_cast<Aplicacion*>(glfwGetWindowUserPointer(w));
    if (!app || app->chatActivo_) return;
    if (app->camaraActiva_ == 3 && app->orbital_)
        app->orbital_->acercar(static_cast<float>(yoff) * 1.6f);
    else if (app->camaraActiva_ == 4 && app->orbitalNpc_)
        app->orbitalNpc_->acercar(static_cast<float>(yoff) * 0.6f);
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

std::string Aplicacion::buscarModelo(const std::string& archivo) const {
    std::vector<std::string> rutas = {
        "src/Texturas/personajes/" + archivo,
        "Texturas/personajes/" + archivo,
        "../src/Texturas/personajes/" + archivo,
        "../Texturas/personajes/" + archivo,
        "../../src/Texturas/personajes/" + archivo,
        "../../Texturas/personajes/" + archivo,
        "Objetos/movibles/" + archivo,
        "Objetos/" + archivo,
        archivo,
        "../Objetos/movibles/" + archivo,
        "../../Objetos/movibles/" + archivo,
    };
#ifdef __linux__
    char buf[1024];
    const ssize_t n = ::readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
        std::string dir(buf);
        const auto barra = dir.find_last_of('/');
        if (barra != std::string::npos) dir.resize(barra);
        rutas.push_back(dir + "/src/Texturas/personajes/" + archivo);
        rutas.push_back(dir + "/Texturas/personajes/" + archivo);
        rutas.push_back(dir + "/../src/Texturas/personajes/" + archivo);
        rutas.push_back(dir + "/../Texturas/personajes/" + archivo);
        rutas.push_back(dir + "/Objetos/movibles/" + archivo);
        rutas.push_back(dir + "/../Objetos/movibles/" + archivo);
    }
#endif
    for (const std::string& r : rutas) {
        std::ifstream f(r, std::ios::binary);
        if (f) return r;
    }
    return "";
}

void Aplicacion::crearEscena() {
    shader_   = std::make_unique<Shader>("Shaders/basicos/phong.vert", "Shaders/basicos/phong.frag");
    camara_   = std::make_unique<CamaraLibre>();
    orbital_  = std::make_unique<CamaraOrbital>();
    orbitalNpc_ = std::make_unique<CamaraOrbital>();
    orbitalNpc_->setLimitesDistancia(1.8f, 14.0f);
    orbitalNpc_->setDistancia(3.0f);
    orbitalNpc_->setAngulos(25.0f, 18.0f);
    orbitalNpc_->setAutoRotar(false);
    edificio_ = std::make_unique<Edificio>();
    shaderSkinning_ = std::make_unique<Shader>("Shaders/skinning/skinning.vert", "Shaders/skinning/skinning.frag");
    llama_ = crearLlama();
    cubo_ = crearCubo();

    camara_->establecerResolver([this](const glm::vec3& desde, const glm::vec3& hasta) {
        if (!edificio_) return hasta;
        return Colisiones::deslizar(cajasColisionTotales(), desde, hasta, 0.30f, 1.45f, 0.30f);
    });

    const PlanoEdificio& plano = edificio_->plano();
    const float largo = plano.largoPasillo();
    const float xi = plano.anchoPasillo * 0.5f + plano.grosorMuro;
    orbital_->setObjetivo(glm::vec3(0.0f, plano.altoPiso * 0.42f, largo * 0.5f));
    const float alcance = std::max(xi + plano.profundidadAula, largo * 0.5f);
    orbital_->setDistancia(alcance + 14.0f);
    focosFuego_.clear();
    focosFuego_.push_back({glm::vec3(xi + 1.15f, 0.0f, plano.centroPuertaAula(0)), 1.0f});
    focosFuego_.push_back({glm::vec3(xi + 2.35f, 0.0f, plano.centroPuertaAula(0) + 1.6f), 1.25f});
    focosFuego_.push_back({glm::vec3(0.65f, 0.0f, plano.centroPuertaAula(0) + 2.2f), 0.90f});
    if (plano.aulasPorLado >= 2) {
        focosFuego_.push_back({glm::vec3(-0.65f, 0.0f, plano.centroPuertaAula(1) - 1.0f), 0.95f});
        focosFuego_.push_back({glm::vec3(-(xi + 1.25f), 0.0f, plano.centroPuertaAula(1)), 1.15f});
    }
    if (plano.aulasPorLado >= 3) {
        focosFuego_.push_back({glm::vec3(xi + 1.30f, 0.0f, plano.centroPuertaAula(2)), 1.10f});
    }
    focosFuego_.push_back({glm::vec3(0.45f, 0.0f, std::max(3.0f, largo - 3.2f)), 1.05f});
    balizaA_ = glm::vec3(0.0f, plano.altoPiso - 0.28f, 1.6f);
    balizaB_ = glm::vec3(0.0f, plano.altoPiso - 0.28f, std::max(2.0f, largo - 1.6f));

    if (!texto_.cargarFuente("/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf", 26))
        std::cerr << "[HUD] No se encontró fuente TTF; el texto en pantalla no se verá\n";

    const bool sttOk = voz_.iniciar();
    micro_.alAudio([this](const float* muestras, size_t n) {
        voz_.procesarAudio(muestras, n);
    });
    if (micro_.iniciar()) {
        std::cout << "[HUD] Micrófono listo" << (sttOk ? (" (" + voz_.backend() + ")") : " (sin motor STT)") << "\n";
    } else {
        std::cout << "[HUD] Sin micrófono disponible.\n";
    }
    hud_.establecerEstado("ESTADO: Normal", glm::vec3(0.45f, 0.9f, 0.55f));

    const std::string rutaChica = buscarModelo("chica.glb");
    glm::vec3 bmin(0.0f), bmax(0.0f);
    if (!rutaChica.empty()) {
        modeloChica_ = CargadorModelo::cargarAnimado(rutaChica, animadorChica_, &bmin, &bmax);
    }
    chicaDesdeGlb_ = !modeloChica_.empty();
    if (!chicaDesdeGlb_) {
        std::cout << "[Aviso] No se encontró chica.glb (src/Texturas/personajes/chica.glb) → personaje procedural\n";
        modeloChica_ = MallaProcedural::crearPersonaje(glm::vec3(0.85f, 0.45f, 0.55f));
        chica_.escala = 1.0f;
    } else {
        const float alto = bmax.y - bmin.y;
        // Bind diminuto (el GLB actual ~0.016): se lleva a ~1.65 m.
        // Si ya mide como una persona, se usa el archivo tal cual, sin el ×100 fijo.
        chica_.escala = (alto > 1e-4f && alto < 0.5f) ? (1.65f / alto) : 1.0f;
        bool tieneTextura = false;
        for (SubMallaCargada& parte : modeloChica_) {
            if (parte.material.textura) {
                tieneTextura = true;
                continue;
            }
            const std::string n = enMinusculas(parte.nombre);
            if (n.find("hair") != std::string::npos && n.find("head") == std::string::npos &&
                n.find("eyes") == std::string::npos && n.find("ceja") == std::string::npos &&
                n.find("boca") == std::string::npos) {
                parte.material.color = glm::vec3(0.18f, 0.12f, 0.09f);
            } else if (n.find("ceja") != std::string::npos || n.find("eyes") != std::string::npos) {
                parte.material.color = glm::vec3(0.12f, 0.09f, 0.08f);
            } else if (n.find("boca") != std::string::npos) {
                parte.material.color = glm::vec3(0.75f, 0.35f, 0.35f);
            } else if (n.find("scarf") != std::string::npos) {
                parte.material.color = glm::vec3(0.75f, 0.22f, 0.28f);
            } else if (n.find("top") != std::string::npos) {
                parte.material.color = glm::vec3(0.22f, 0.55f, 0.68f);
            } else if (n.find("bot") != std::string::npos) {
                parte.material.color = glm::vec3(0.18f, 0.24f, 0.38f);
            } else {
                parte.material.color = glm::vec3(0.90f, 0.74f, 0.62f);
            }
        }
        if (!tieneTextura) {
            std::cout << "[Chica] chica.glb no contiene materiales ni texturas; usando colores por parte\n";
        }
        std::cout << "[Chica] GLB directo: " << rutaChica
                  << " alto=" << alto << " escala=" << chica_.escala << "\n";
    }
    chica_.posicion = glm::vec3(0.0f, 0.0f, 8.0f);
    chica_.giro     = 3.14159265f;

    if (auto cliente = ClienteDeepSeek::desdeEntorno()) {
        dialogo_ = std::make_unique<GestorDialogo>(std::move(cliente));
        std::cout << "[IA] DeepSeek conectado\n";
    } else {
        std::cout << "[IA] Sin clave DeepSeek → respuestas por reglas\n";
    }
    EntradaConsola::iniciar();

    grafo_ = std::make_unique<GrafoNavegacion>(GrafoNavegacion::desdePlano(edificio_->plano()));

    std::string rutaCristian = buscarModelo("Cristian.glb");
    if (rutaCristian.empty()) rutaCristian = buscarModelo("cristian.glb");
    std::string rutaLeandro = buscarModelo("Leandro.glb");
    if (rutaLeandro.empty()) rutaLeandro = buscarModelo("leandro.glb");

    crearNpc("Leandro", {"pasillo_1", "aula_E1_pizarra", "pasillo_2", "aula_O2_pizarra", "pasillo_3", "pasillo_fondo"},
             -0.7f, glm::vec3(0.25f, 0.7f, 0.35f), rutaCristian, "zona_segura");
    crearNpc("Burgos", {"pasillo_fondo", "aula_E3_pizarra", "pasillo_2", "aula_E2_pizarra", "pasillo_1", "aula_O1_pizarra", "pasillo_entrada"},
             0.7f, glm::vec3(0.85f, 0.35f, 0.25f), rutaLeandro, "zona_segura_posterior");
}

void Aplicacion::crearNpc(const std::string& nombre, std::vector<std::string> ruta, float desfaseX,
                          const glm::vec3& colorProcedural, const std::string& rutaGlb,
                          const std::string& destinoEvacuacion) {
    auto e = std::make_unique<NpcEnEscena>();
    e->npc = std::make_unique<Npc>(nombre, *grafo_, std::move(ruta), desfaseX);
    e->npc->establecerDestinoEvacuacion(destinoEvacuacion);
    e->npc->conectarObjetivoSeguimiento([this]() {
        return camaraActiva_ == 1 ? camara_->posicion() : chica_.posicion;
    });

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

    if (!rutaGlb.empty()) {
        glm::vec3 bmin(0.0f), bmax(0.0f);
        e->modelo = CargadorModelo::cargarAnimado(rutaGlb, e->animador, &bmin, &bmax);
        if (!e->modelo.empty()) {
            const float alto = bmax.y - bmin.y;
            e->escala = (alto > 1e-4f && (alto < 0.5f || alto > 2.2f)) ? (1.72f / alto) : 1.0f;
            e->usaSkinning = true;
            std::cout << "[NPC " << nombre << "] GLB: " << rutaGlb
                      << " alto=" << alto << " escala=" << e->escala << "\n";
        } else {
            std::cout << "[Aviso] No se pudo cargar " << rutaGlb << " para " << nombre
                      << " → personaje procedural\n";
        }
    }
    if (e->modelo.empty()) {
        e->modelo = MallaProcedural::crearPersonaje(colorProcedural);
        e->escala = 1.0f;
        e->usaSkinning = false;
    }
    npcs_.push_back(std::move(e));
}

glm::vec3 Aplicacion::posicionJugador() const {
    if (camaraActiva_ == 1) return camara_->posicion();
    if (camaraActiva_ == 4 && !npcs_.empty()) return npcs_[npcCamaraIdx_]->npc->posicion();
    return chica_.posicion;
}

std::vector<CajaAABB> Aplicacion::cajasColisionTotales() const {
    std::vector<CajaAABB> todas = edificio_ ? edificio_->cajasColision() : std::vector<CajaAABB>{};
    todas.reserve(todas.size() + obstaculos_.size());
    for (const auto& o : obstaculos_) todas.push_back(o.caja);
    return todas;
}

void Aplicacion::agregarObstaculo(const glm::vec3& posSuelo) {
    const glm::vec3 tam(1.35f, 1.10f, 0.90f);
    const glm::vec3 half = tam * 0.5f;
    // Evitar colocar encima de un personaje
    for (const auto& e : npcs_) {
        const glm::vec3 d = e->npc->posicion() - posSuelo;
        if (d.x * d.x + d.z * d.z < 0.65f * 0.65f) return;
    }
    const glm::vec3 dc = chica_.posicion - posSuelo;
    if (dc.x * dc.x + dc.z * dc.z < 0.65f * 0.65f) return;

    ObstaculoDinamico o;
    o.tamano = tam;
    o.centro = glm::vec3(posSuelo.x, half.y, posSuelo.z);
    o.caja = {{posSuelo.x - half.x, 0.0f, posSuelo.z - half.z},
              {posSuelo.x + half.x, tam.y, posSuelo.z + half.z}};
    obstaculos_.push_back(o);

    if (grafo_) {
        std::vector<CajaAABB> cajas;
        cajas.reserve(obstaculos_.size());
        for (const auto& obs : obstaculos_) cajas.push_back(obs.caja);
        grafo_->establecerObstaculos(std::move(cajas));
    }
    for (auto& e : npcs_) e->npc->revaluarRuta();
    std::cout << "[Obstáculo] Colocado en (" << posSuelo.x << ", " << posSuelo.z
              << ") | total=" << obstaculos_.size() << "\n";
}

void Aplicacion::quitarObstaculo(bool todos) {
    if (obstaculos_.empty()) return;
    if (todos) obstaculos_.clear();
    else obstaculos_.pop_back();
    if (grafo_) {
        std::vector<CajaAABB> cajas;
        cajas.reserve(obstaculos_.size());
        for (const auto& obs : obstaculos_) cajas.push_back(obs.caja);
        grafo_->establecerObstaculos(std::move(cajas));
    }
    for (auto& e : npcs_) e->npc->revaluarRuta();
}

bool Aplicacion::raycastSuelo(double mx, double my, const glm::mat4& vista,
                              const glm::mat4& proyeccion, glm::vec3& outPos) const {
    int winW = 0, winH = 0;
    glfwGetWindowSize(ventana_, &winW, &winH);
    if (winW <= 0 || winH <= 0) return false;
    const float ndcX = (2.0f * static_cast<float>(mx)) / static_cast<float>(winW) - 1.0f;
    const float ndcY = 1.0f - (2.0f * static_cast<float>(my)) / static_cast<float>(winH);
    const glm::mat4 invVP = glm::inverse(proyeccion * vista);
    glm::vec4 pNear = invVP * glm::vec4(ndcX, ndcY, -1.0f, 1.0f);
    glm::vec4 pFar  = invVP * glm::vec4(ndcX, ndcY,  1.0f, 1.0f);
    if (std::fabs(pNear.w) < 1e-6f || std::fabs(pFar.w) < 1e-6f) return false;
    pNear /= pNear.w;
    pFar  /= pFar.w;
    const glm::vec3 orig(pNear);
    const glm::vec3 dir = glm::normalize(glm::vec3(pFar - pNear));
    if (std::fabs(dir.y) < 1e-5f) return false;
    const float t = -orig.y / dir.y;
    if (t <= 0.0f) return false;
    outPos = orig + dir * t;
    outPos.y = 0.0f;
    return std::fabs(outPos.x) <= 32.0f && outPos.z >= -22.0f && outPos.z <= 48.0f;
}

void Aplicacion::activarSismo() {
    emergencia_ = TipoEmergencia::Sismo;
    hud_.establecerEstado("ESTADO: SISMO  —  evacuar a zonas seguras", glm::vec3(1.f, 0.35f, 0.25f));
    for (auto& e : npcs_) e->npc->iniciarEvacuacion("", true);
}

void Aplicacion::activarIncendio() {
    emergencia_ = TipoEmergencia::Incendio;
    hud_.establecerEstado("ESTADO: INCENDIO  —  evacuar a zonas seguras", glm::vec3(1.f, 0.55f, 0.15f));
    for (auto& e : npcs_) e->npc->iniciarEvacuacion("", true);
}

void Aplicacion::activarApagon() {
    emergencia_ = TipoEmergencia::Apagon;
    hud_.establecerEstado("ESTADO: APAGON  —  luces de emergencia activas", glm::vec3(0.55f, 0.85f, 1.f));
    for (auto& e : npcs_) e->npc->iniciarEvacuacion("", false);
}

void Aplicacion::activarFugaGas() {
    emergencia_ = TipoEmergencia::FugaGas;
    hud_.establecerEstado("ESTADO: FUGA DE GAS  —  evacuar inmediatamente", glm::vec3(0.65f, 0.95f, 0.35f));
    for (auto& e : npcs_) e->npc->iniciarEvacuacion("", true);
}

void Aplicacion::activarSimulacro() {
    emergencia_ = TipoEmergencia::Simulacro;
    hud_.establecerEstado("ESTADO: SIMULACRO  —  evacuacion en orden", glm::vec3(1.f, 0.85f, 0.3f));
    for (auto& e : npcs_) e->npc->iniciarEvacuacion("", false);
}

void Aplicacion::calmar() {
    if (emergencia_ == TipoEmergencia::Ninguna) return;
    emergencia_ = TipoEmergencia::Ninguna;
    hud_.establecerEstado("ESTADO: Normal", glm::vec3(0.45f, 0.9f, 0.55f));
    for (auto& e : npcs_) e->npc->terminarEmergencia();
}

void Aplicacion::decirANpcs(const std::string& frase) {
    hud_.agregar("Tú", frase, glm::vec3(0.85f, 0.9f, 1.f));
    std::cout << "[Tú] " << frase << std::endl;
    const glm::vec3 pos = posicionJugador();
    for (auto& e : npcs_) e->npc->escuchar(frase, pos);

    const std::string f = enMinusculas(frase);
    const bool calma = (contiene(f, "fin de") || contiene(f, "falsa") || contiene(f, "calma") ||
                        contiene(f, "se acabo")) &&
                       (contiene(f, "emergencia") || contiene(f, "alarma") || contiene(f, "incendio") ||
                        contiene(f, "sismo") || contiene(f, "fuego") || contiene(f, "apagon") ||
                        contiene(f, "gas") || contiene(f, "fuga") || contiene(f, "simulacro"));
    if (calma)
        calmar();
    else if (contiene(f, "incendio") || contiene(f, "fuego") || contiene(f, "llamas"))
        activarIncendio();
    else if (contiene(f, "sismo") || contiene(f, "temblor") || contiene(f, "terremoto") ||
             contiene(f, "alarma"))
        activarSismo();
    else if (contiene(f, "apagon") || contiene(f, "corte de luz") || contiene(f, "sin luz"))
        activarApagon();
    else if (contiene(f, "fuga") || contiene(f, "gas") || contiene(f, "toxica"))
        activarFugaGas();
    else if (contiene(f, "simulacro"))
        activarSimulacro();
}

void Aplicacion::ejecutar() {
    double anterior = glfwGetTime();
    double acumulador = 0.0;

    bool prevE = false, prevF = false, prevG = false, prevT = false, prevY = false, prevR = false, prev4 = false;
    bool prevClickIzq = false, prevBack = false, prevDel = false;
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
            if (flanco(GLFW_KEY_4, prev4)) {
                if (camaraActiva_ == 4 && !npcs_.empty())
                    npcCamaraIdx_ = (npcCamaraIdx_ + 1) % npcs_.size();
                camaraActiva_ = 4;
            }
            if (antes == 1 && camaraActiva_ != 1) camara_->soltarCursor(ventana_);
            if (antes == 3 && camaraActiva_ != 3) mostrarTecho_ = true;

            if (camaraActiva_ == 3) {
                const bool clickIzq = glfwGetMouseButton(ventana_, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
                if (clickIzq && !prevClickIzq && orbital_) {
                    int w = 0, h = 0;
                    glfwGetFramebufferSize(ventana_, &w, &h);
                    if (h > 0) {
                        double mx = 0.0, my = 0.0;
                        glfwGetCursorPos(ventana_, &mx, &my);
                        glm::vec3 hit(0.0f);
                        const glm::mat4 proy = camara_->matrizProyeccion(float(w) / float(h));
                        if (raycastSuelo(mx, my, orbital_->matrizVista(), proy, hit)) {
                            agregarObstaculo(hit);
                        }
                    }
                }
                prevClickIzq = clickIzq;
                const bool shift = (glfwGetKey(ventana_, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) ||
                                   (glfwGetKey(ventana_, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS);
                if (flanco(GLFW_KEY_BACKSPACE, prevBack) || flanco(GLFW_KEY_DELETE, prevDel))
                    quitarObstaculo(shift);
            } else {
                prevClickIzq = glfwGetMouseButton(ventana_, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
                prevBack = glfwGetKey(ventana_, GLFW_KEY_BACKSPACE) == GLFW_PRESS;
                prevDel = glfwGetKey(ventana_, GLFW_KEY_DELETE) == GLFW_PRESS;
            }

            if (flanco(GLFW_KEY_E, prevE)) activarSismo();
            if (flanco(GLFW_KEY_F, prevF)) activarIncendio();
            if (flanco(GLFW_KEY_G, prevG)) activarApagon();
            if (flanco(GLFW_KEY_T, prevT)) activarFugaGas();
            if (flanco(GLFW_KEY_Y, prevY)) activarSimulacro();
            if (flanco(GLFW_KEY_R, prevR)) calmar();
        } else {
            prevE = glfwGetKey(ventana_, GLFW_KEY_E) == GLFW_PRESS;
            prevF = glfwGetKey(ventana_, GLFW_KEY_F) == GLFW_PRESS;
            prevG = glfwGetKey(ventana_, GLFW_KEY_G) == GLFW_PRESS;
            prevT = glfwGetKey(ventana_, GLFW_KEY_T) == GLFW_PRESS;
            prevY = glfwGetKey(ventana_, GLFW_KEY_Y) == GLFW_PRESS;
            prevR = glfwGetKey(ventana_, GLFW_KEY_R) == GLFW_PRESS;
            prev4 = glfwGetKey(ventana_, GLFW_KEY_4) == GLFW_PRESS;
            prevClickIzq = glfwGetMouseButton(ventana_, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
            prevBack = glfwGetKey(ventana_, GLFW_KEY_BACKSPACE) == GLFW_PRESS;
            prevDel = glfwGetKey(ventana_, GLFW_KEY_DELETE) == GLFW_PRESS;
        }

        std::string linea;
        while (EntradaConsola::tomar(linea)) decirANpcs(linea);

        std::string textoVoz;
        while (voz_.tomarTexto(textoVoz)) {
            if (chatActivo_) {
                if (!chatBuffer_.empty() && chatBuffer_.back() != ' ' && chatBuffer_.size() < 160)
                    chatBuffer_.push_back(' ');
                const size_t espacio = 160 - std::min<size_t>(chatBuffer_.size(), 160);
                chatBuffer_ += textoVoz.substr(0, espacio);
            } else {
                decirANpcs(textoVoz);
            }
        }

        if (dialogo_) dialogo_->procesar();

        if (!chatActivo_) {
            if (camaraActiva_ == 1)
                camara_->actualizar(ventana_, dtFrame);
            else if (camaraActiva_ == 3)
                orbital_->actualizar(ventana_, dtFrame);
            else if (camaraActiva_ == 4 && orbitalNpc_ && !npcs_.empty()) {
                orbitalNpc_->setObjetivo(npcs_[npcCamaraIdx_]->npc->posicion() + glm::vec3(0.0f, 1.15f, 0.0f));
                orbitalNpc_->actualizar(ventana_, dtFrame);
            }
        } else if (camaraActiva_ == 4 && orbitalNpc_ && !npcs_.empty()) {
            orbitalNpc_->setObjetivo(npcs_[npcCamaraIdx_]->npc->posicion() + glm::vec3(0.0f, 1.15f, 0.0f));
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
                              return Colisiones::deslizar(cajasColisionTotales(), desde, hasta,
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
    shader_->setFloat("uIntensidadAmbiente", 1.0f);
    shader_->setInt("uNumLuces", 0);
    shader_->setFloat("uAmbienteExtra", 1.1f);

    const float t = static_cast<float>(glfwGetTime());
    if (emergencia_ == TipoEmergencia::Incendio) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        for (size_t f = 0; f < focosFuego_.size(); ++f) {
            const FocoFuego& foco = focosFuego_[f];
            const float fase = static_cast<float>(f) * 1.37f;
            for (int i = 0; i < 3; ++i) {
                const float s = 0.82f + 0.22f * std::sin(t * (7.0f + i) + i * 1.7f + fase);
                const glm::vec3 color = (i == 0) ? glm::vec3(1.0f, 0.28f, 0.04f)
                                      : (i == 1) ? glm::vec3(1.0f, 0.55f, 0.08f)
                                                 : glm::vec3(1.0f, 0.9f, 0.35f);
                glm::mat4 m = glm::translate(glm::mat4(1.0f), foco.pos + glm::vec3(0.f, 0.05f * i, 0.f));
                m = glm::rotate(m, t * (1.4f + 0.4f * i) + fase, glm::vec3(0.f, 1.f, 0.f));
                m = glm::scale(m, foco.escala * glm::vec3(0.55f + 0.12f * i, s * (1.25f - 0.28f * i), 0.55f + 0.12f * i));
                shader_->setMat4("uModelo", m);
                shader_->setVec3("uColor", color);
                llama_->dibujar();
            }
        }
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    if (emergencia_ != TipoEmergencia::Ninguna && emergencia_ != TipoEmergencia::Simulacro) {
        const float pulso = 0.5f + 0.5f * std::sin(t * 14.0f);
        const glm::vec3 apagado(0.12f, 0.08f, 0.08f);
        const glm::vec3 encendido = emergencia_ == TipoEmergencia::Incendio ? glm::vec3(1.0f, 0.45f, 0.05f)
                                  : emergencia_ == TipoEmergencia::Apagon   ? glm::vec3(0.45f, 0.85f, 1.0f)
                                  : emergencia_ == TipoEmergencia::FugaGas  ? glm::vec3(0.45f, 0.95f, 0.25f)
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
    glm::vec3 clear(0.53f, 0.72f, 0.90f);
    glm::vec3 colorLuz(1.0f, 0.98f, 0.94f);
    glm::vec3 dirLuz = glm::normalize(glm::vec3(-0.4f, -1.0f, -0.3f));
    float intensidadAmbiente = 1.0f;
    std::vector<LuzPuntual> luces;

    if (emergencia_ == TipoEmergencia::Incendio) {
        const float p = 0.5f + 0.5f * std::sin(tiempo * 11.0f);
        clear = glm::mix(glm::vec3(0.18f, 0.07f, 0.05f), glm::vec3(0.45f, 0.12f, 0.04f), p);
        colorLuz = glm::mix(glm::vec3(1.0f, 0.55f, 0.2f), glm::vec3(1.0f, 0.25f, 0.05f), p);
        dirLuz = glm::normalize(glm::vec3(-0.2f, -0.6f, -0.5f));
        intensidadAmbiente = 0.70f;
        for (size_t i = 0; i < focosFuego_.size() && luces.size() < 6; ++i) {
            const float flick = 0.85f + 0.30f * std::sin(tiempo * 13.0f + static_cast<float>(i) * 1.9f);
            luces.push_back({focosFuego_[i].pos + glm::vec3(0.f, 0.85f, 0.f),
                             glm::vec3(1.45f, 0.55f, 0.14f) * flick, 9.5f});
        }
        const float pb = 0.5f + 0.5f * std::sin(tiempo * 14.0f);
        luces.push_back({balizaA_, glm::vec3(1.2f, 0.45f, 0.08f) * (0.3f + 0.9f * pb), 11.0f});
        luces.push_back({balizaB_, glm::vec3(1.2f, 0.45f, 0.08f) * (0.3f + 0.9f * pb), 11.0f});
    } else if (emergencia_ == TipoEmergencia::Sismo) {
        const float p = 0.5f + 0.5f * std::sin(tiempo * 8.0f);
        clear = glm::mix(clear, glm::vec3(0.55f, 0.15f, 0.12f), 0.35f * p);
        intensidadAmbiente = 0.85f;
        const float pb = 0.5f + 0.5f * std::sin(tiempo * 14.0f);
        luces.push_back({balizaA_, glm::vec3(1.4f, 0.12f, 0.10f) * (0.25f + pb), 12.0f});
        luces.push_back({balizaB_, glm::vec3(1.4f, 0.12f, 0.10f) * (0.25f + pb), 12.0f});
    } else if (emergencia_ == TipoEmergencia::Apagon) {
        clear = glm::vec3(0.05f, 0.07f, 0.12f);
        colorLuz = glm::vec3(0.24f, 0.28f, 0.42f);
        intensidadAmbiente = 0.25f;
        const float pb = 0.5f + 0.5f * std::sin(tiempo * 10.0f);
        luces.push_back({balizaA_, glm::vec3(0.65f, 0.95f, 1.25f) * (0.45f + 0.85f * pb), 14.0f});
        luces.push_back({balizaB_, glm::vec3(0.65f, 0.95f, 1.25f) * (0.45f + 0.85f * pb), 14.0f});
    } else if (emergencia_ == TipoEmergencia::FugaGas) {
        const float p = 0.5f + 0.5f * std::sin(tiempo * 6.0f);
        clear = glm::mix(glm::vec3(0.16f, 0.25f, 0.14f), glm::vec3(0.28f, 0.34f, 0.14f), p);
        colorLuz = glm::vec3(0.72f, 0.85f, 0.52f);
        intensidadAmbiente = 0.78f;
        const float pb = 0.5f + 0.5f * std::sin(tiempo * 14.0f);
        luces.push_back({balizaA_, glm::vec3(0.55f, 1.15f, 0.25f) * (0.3f + 0.85f * pb), 12.0f});
        luces.push_back({balizaB_, glm::vec3(0.55f, 1.15f, 0.25f) * (0.3f + 0.85f * pb), 12.0f});
    } else {
        const float yTecho = edificio_->plano().altoPiso - 0.25f;
        const float largo = edificio_->plano().largoPasillo();
        luces.push_back({glm::vec3(0.0f, yTecho, 4.5f), glm::vec3(0.55f, 0.50f, 0.42f), 9.5f});
        luces.push_back({glm::vec3(0.0f, yTecho, largo * 0.5f), glm::vec3(0.55f, 0.50f, 0.42f), 9.5f});
        luces.push_back({glm::vec3(0.0f, yTecho, std::max(5.0f, largo - 4.5f)),
                         glm::vec3(0.55f, 0.50f, 0.42f), 9.5f});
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
    } else if (camaraActiva_ == 4 && orbitalNpc_ && !npcs_.empty()) {
        vista = orbitalNpc_->matrizVista();
        posCamara = orbitalNpc_->posicion();
    }

    if (emergencia_ == TipoEmergencia::Sismo) {
        const glm::vec3 sacudida(std::sin(tiempo * 27.0f) * 0.05f,
                                 std::cos(tiempo * 41.0f) * 0.03f,
                                 std::sin(tiempo * 17.0f) * 0.02f);
        vista = glm::translate(glm::mat4(1.0f), sacudida) * vista;
        vista = glm::rotate(vista, std::sin(tiempo * 23.0f) * 0.012f, glm::vec3(0.f, 0.f, 1.f));
    }

    const glm::mat4 proyeccion = camara_->matrizProyeccion(float(w) / float(h));

    auto aplicarLuces = [&](Shader& sh) {
        sh.setFloat("uIntensidadAmbiente", intensidadAmbiente);
        const int nLuces = std::min<int>(static_cast<int>(luces.size()), 8);
        sh.setInt("uNumLuces", nLuces);
        if (nLuces > 0) {
            std::vector<glm::vec3> lPos(nLuces), lCol(nLuces);
            std::vector<float> lRad(nLuces);
            for (int i = 0; i < nLuces; ++i) {
                lPos[i] = luces[i].posicion;
                lCol[i] = luces[i].color;
                lRad[i] = luces[i].radio;
            }
            sh.setVec3Array("uLuzPos", lPos);
            sh.setVec3Array("uLuzColor", lCol);
            sh.setFloatArray("uLuzRadio", lRad);
        }
    };

    auto dibujarConSkinning = [&](const glm::mat4& modelo, Animador& animador,
                                  const std::vector<SubMallaCargada>& partes) {
        if (!shaderSkinning_) return;
        shaderSkinning_->usar();
        shaderSkinning_->setMat4("uVista", vista);
        shaderSkinning_->setMat4("uProyeccion", proyeccion);
        shaderSkinning_->setVec3("uPosCamara", posCamara);
        shaderSkinning_->setVec3("uDirLuz", dirLuz);
        shaderSkinning_->setVec3("uColorLuz", colorLuz);
        shaderSkinning_->setFloat("uAmbienteExtra", 0.08f);
        aplicarLuces(*shaderSkinning_);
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
        aplicarLuces(*shader_);
        shader_->setMat4("uModelo", modelo);
        shader_->setBool("uUsaTextura", false);
        shader_->setBool("uCuadricula", false);
        for (const SubMallaCargada& parte : partes) {
            shader_->setVec3("uColor", parte.material.color);
            parte.malla->dibujar();
        }
    };

    auto matrizNpc = [](const glm::vec3& pos, float yaw, float escala) {
        glm::mat4 m = glm::translate(glm::mat4(1.f), pos);
        m = glm::rotate(m, yaw, glm::vec3(0.f, 1.f, 0.f));
        return glm::scale(m, glm::vec3(escala));
    };

    if (!modeloChica_.empty()) {
        const glm::mat4 modelo = chica_.modelo();
        if (chicaDesdeGlb_ && animadorChica_.tieneAnimacion())
            dibujarConSkinning(modelo, animadorChica_, modeloChica_);
        else
            dibujarProcedural(modelo, modeloChica_);
    }

    for (auto& e : npcs_) {
        glm::mat4 modelo = matrizNpc(e->npc->posicion(), e->npc->yaw(), e->escala);
        if (e->usaSkinning)
            dibujarConSkinning(modelo, e->animador, e->modelo);
        else
            dibujarProcedural(modelo, e->modelo);
    }

    if (!obstaculos_.empty() && shader_ && cubo_) {
        shader_->usar();
        shader_->setMat4("uVista", vista);
        shader_->setMat4("uProyeccion", proyeccion);
        shader_->setVec3("uPosCamara", posCamara);
        shader_->setVec3("uDirLuz", dirLuz);
        shader_->setVec3("uColorLuz", colorLuz);
        shader_->setFloat("uAmbienteExtra", 0.0f);
        aplicarLuces(*shader_);
        shader_->setBool("uUsaTextura", false);
        shader_->setBool("uCuadricula", false);
        for (const ObstaculoDinamico& o : obstaculos_) {
            // Cuerpo principal naranja de barrera
            glm::mat4 mBase = glm::translate(glm::mat4(1.0f),
                                             glm::vec3(o.centro.x, o.tamano.y * 0.44f, o.centro.z));
            mBase = glm::scale(mBase, glm::vec3(o.tamano.x, o.tamano.y * 0.88f, o.tamano.z));
            shader_->setMat4("uModelo", mBase);
            shader_->setVec3("uColor", glm::vec3(0.92f, 0.42f, 0.10f));
            cubo_->dibujar();

            // Franja superior oscura de advertencia
            glm::mat4 mTope = glm::translate(glm::mat4(1.0f),
                                             glm::vec3(o.centro.x, o.tamano.y * 0.94f, o.centro.z));
            mTope = glm::scale(mTope, glm::vec3(o.tamano.x * 1.02f, o.tamano.y * 0.12f, o.tamano.z * 1.02f));
            shader_->setMat4("uModelo", mTope);
            shader_->setVec3("uColor", glm::vec3(0.14f, 0.14f, 0.16f));
            cubo_->dibujar();
        }
    }

    edificio_->dibujar(vista, proyeccion, posCamara, dirLuz, colorLuz, luces, intensidadAmbiente,
                       mostrarTecho_);
    dibujarEfectos(vista, proyeccion, posCamara, dirLuz, colorLuz);

    hud_.dibujar(texto_, w, h);
}
