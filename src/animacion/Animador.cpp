#include "Animador.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

namespace {
glm::mat4 aiToGlm(const aiMatrix4x4& m) {
    glm::mat4 r;
    r[0][0] = m.a1; r[1][0] = m.a2; r[2][0] = m.a3; r[3][0] = m.a4;
    r[0][1] = m.b1; r[1][1] = m.b2; r[2][1] = m.b3; r[3][1] = m.b4;
    r[0][2] = m.c1; r[1][2] = m.c2; r[2][2] = m.c3; r[3][2] = m.c4;
    r[0][3] = m.d1; r[1][3] = m.d2; r[2][3] = m.d3; r[3][3] = m.d4;
    return r;
}
} // namespace

Animador::NodoAnim Animador::copiarNodo(const aiNode* nodo) {
    NodoAnim out;
    if (!nodo) return out;
    out.nombre = nodo->mName.C_Str();
    out.transformLocal = aiToGlm(nodo->mTransformation);
    out.hijos.reserve(nodo->mNumChildren);
    for (unsigned i = 0; i < nodo->mNumChildren; ++i) {
        out.hijos.push_back(copiarNodo(nodo->mChildren[i]));
    }
    return out;
}

bool Animador::cargarDesdeEscena(const aiScene* escena,
                                 std::unordered_map<std::string, InfoHueso>& mapaHuesos,
                                 int& contadorHuesos) {
    huesos_ = mapaHuesos;
    canales_.clear();
    matricesFinales_.assign(MAX_HUESOS_SHADER, glm::mat4(1.0f));
    raiz_ = NodoAnim{};
    tieneRaiz_ = false;
    transformInversaRaiz_ = glm::mat4(1.0f);

    if (!escena || !escena->mRootNode || escena->mNumAnimations == 0) {
        return false;
    }

    raiz_ = copiarNodo(escena->mRootNode);
    tieneRaiz_ = true;
    transformInversaRaiz_ = glm::mat4(1.0f);

    const aiAnimation* anim = escena->mAnimations[0];
    ticksPorSegundo_ = (anim->mTicksPerSecond > 1e-4) ? anim->mTicksPerSecond : 25.0;
    duracionTicks_   = anim->mDuration;
    duracionSegundos_ = duracionTicks_ / ticksPorSegundo_;
    tiempoActual_    = 0.0;

    for (unsigned i = 0; i < anim->mNumChannels; ++i) {
        const aiNodeAnim* ch = anim->mChannels[i];
        CanalHueso canal;
        canal.nombre = ch->mNodeName.C_Str();

        if (huesos_.find(canal.nombre) == huesos_.end() && contadorHuesos < MAX_HUESOS_SHADER) {
            huesos_[canal.nombre] = {contadorHuesos++, glm::mat4(1.0f)};
            mapaHuesos[canal.nombre] = huesos_[canal.nombre];
        }

        for (unsigned k = 0; k < ch->mNumPositionKeys; ++k) {
            const auto& pk = ch->mPositionKeys[k];
            canal.posiciones.push_back({pk.mTime, {pk.mValue.x, pk.mValue.y, pk.mValue.z}});
        }
        // Si la animación trae desplazamiento de raíz (root motion) en Hips, se deja en el sitio.
        if (canal.nombre.find("Hips") != std::string::npos && canal.posiciones.size() >= 2) {
            const double t0 = canal.posiciones.front().tiempo;
            const double span = canal.posiciones.back().tiempo - t0;
            const glm::vec3 p0 = canal.posiciones.front().valor;
            const glm::vec3 delta = canal.posiciones.back().valor - p0;
            if (span > 1e-6) {
                for (int axis = 0; axis < 3; ++axis) {
                    if (std::abs(delta[axis]) <= 0.5f) continue;
                    for (auto& clave : canal.posiciones) {
                        const float frac = static_cast<float>((clave.tiempo - t0) / span);
                        clave.valor[axis] -= delta[axis] * frac;
                    }
                }
            }
        }
        for (unsigned k = 0; k < ch->mNumRotationKeys; ++k) {
            const auto& rk = ch->mRotationKeys[k];
            canal.rotaciones.push_back({rk.mTime, glm::normalize(glm::quat(rk.mValue.w, rk.mValue.x, rk.mValue.y, rk.mValue.z))});
        }
        for (unsigned k = 0; k < ch->mNumScalingKeys; ++k) {
            const auto& sk = ch->mScalingKeys[k];
            canal.escalas.push_back({sk.mTime, {sk.mValue.x, sk.mValue.y, sk.mValue.z}});
        }

        canales_[canal.nombre] = std::move(canal);
    }

    recorrerNodo(raiz_, glm::mat4(1.0f));
    return true;
}

void Animador::reiniciar() {
    tiempoActual_ = 0.0;
    if (tieneRaiz_) recorrerNodo(raiz_, glm::mat4(1.0f));
}

void Animador::actualizar(double dt) {
    if (!tieneAnimacion() || !tieneRaiz_ || dt <= 0.0) return;

    tiempoActual_ += dt;
    if (tiempoActual_ >= duracionSegundos_) {
        tiempoActual_ = std::fmod(tiempoActual_, duracionSegundos_);
    }

    recorrerNodo(raiz_, glm::mat4(1.0f));
}

glm::vec3 Animador::interpolarPos(const CanalHueso& c, double tick) const {
    if (c.posiciones.empty()) return glm::vec3(0.0f);
    if (c.posiciones.size() == 1 || tick <= c.posiciones.front().tiempo) return c.posiciones.front().valor;
    if (tick >= c.posiciones.back().tiempo) return c.posiciones.back().valor;

    for (size_t i = 0; i + 1 < c.posiciones.size(); ++i) {
        if (tick <= c.posiciones[i + 1].tiempo) {
            double span = c.posiciones[i + 1].tiempo - c.posiciones[i].tiempo;
            float factor = (span > 1e-6) ? static_cast<float>((tick - c.posiciones[i].tiempo) / span) : 0.0f;
            return glm::mix(c.posiciones[i].valor, c.posiciones[i + 1].valor, factor);
        }
    }
    return c.posiciones.back().valor;
}

glm::quat Animador::interpolarRot(const CanalHueso& c, double tick) const {
    if (c.rotaciones.empty()) return glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    if (c.rotaciones.size() == 1 || tick <= c.rotaciones.front().tiempo) return c.rotaciones.front().valor;
    if (tick >= c.rotaciones.back().tiempo) return c.rotaciones.back().valor;

    for (size_t i = 0; i + 1 < c.rotaciones.size(); ++i) {
        if (tick <= c.rotaciones[i + 1].tiempo) {
            double span = c.rotaciones[i + 1].tiempo - c.rotaciones[i].tiempo;
            float factor = (span > 1e-6) ? static_cast<float>((tick - c.rotaciones[i].tiempo) / span) : 0.0f;
            return glm::normalize(glm::slerp(c.rotaciones[i].valor, c.rotaciones[i + 1].valor, factor));
        }
    }
    return c.rotaciones.back().valor;
}

glm::vec3 Animador::interpolarEsc(const CanalHueso& c, double tick) const {
    if (c.escalas.empty()) return glm::vec3(1.0f);
    if (c.escalas.size() == 1 || tick <= c.escalas.front().tiempo) return c.escalas.front().valor;
    if (tick >= c.escalas.back().tiempo) return c.escalas.back().valor;

    for (size_t i = 0; i + 1 < c.escalas.size(); ++i) {
        if (tick <= c.escalas[i + 1].tiempo) {
            double span = c.escalas[i + 1].tiempo - c.escalas[i].tiempo;
            float factor = (span > 1e-6) ? static_cast<float>((tick - c.escalas[i].tiempo) / span) : 0.0f;
            return glm::mix(c.escalas[i].valor, c.escalas[i + 1].valor, factor);
        }
    }
    return c.escalas.back().valor;
}

void Animador::recorrerNodo(const NodoAnim& nodo, const glm::mat4& transformPadre) {
    glm::mat4 transformLocal = nodo.transformLocal;

    auto itCanal = canales_.find(nodo.nombre);
    if (itCanal != canales_.end()) {
        const double tick = tiempoActual_ * ticksPorSegundo_;
        glm::mat4 T = glm::translate(glm::mat4(1.0f), interpolarPos(itCanal->second, tick));
        glm::mat4 R = glm::mat4_cast(interpolarRot(itCanal->second, tick));
        glm::mat4 S = glm::scale(glm::mat4(1.0f), interpolarEsc(itCanal->second, tick));
        transformLocal = T * R * S;
    }

    const glm::mat4 transformGlobal = transformPadre * transformLocal;

    auto itHueso = huesos_.find(nodo.nombre);
    if (itHueso != huesos_.end() && itHueso->second.id >= 0 &&
        itHueso->second.id < MAX_HUESOS_SHADER) {
        matricesFinales_[itHueso->second.id] =
            transformInversaRaiz_ * transformGlobal * itHueso->second.offset;
    }

    for (const auto& hijo : nodo.hijos) {
        recorrerNodo(hijo, transformGlobal);
    }
}