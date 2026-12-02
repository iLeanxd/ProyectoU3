#include "CamaraLibre.h"
#include <algorithm>
#include <cmath>

CamaraLibre::CamaraLibre() { recalcularFrente(); }

void CamaraLibre::soltarCursor(GLFWwindow* w) {
    if (!w) return;
    mirando_ = false;
    rolando_ = false;
    glfwSetInputMode(w, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
}

void CamaraLibre::recalcularFrente() {
    const float y = glm::radians(yaw_);
    const float p = glm::radians(pitch_);
    const float r = glm::radians(roll_);
    frente_ = glm::normalize(glm::vec3(std::cos(y) * std::cos(p), std::sin(p), std::sin(y) * std::cos(p)));

    const glm::vec3 mundoArriba(0.0f, 1.0f, 0.0f);
    glm::vec3 derecha = glm::cross(frente_, mundoArriba);
    if (glm::dot(derecha, derecha) < 1e-8f) derecha = glm::vec3(1.0f, 0.0f, 0.0f);
    derecha = glm::normalize(derecha);
    const glm::vec3 arriba = glm::normalize(glm::cross(derecha, frente_));
    // Roll: gira el "arriba" de la cámara alrededor del eje de mirada (Z).
    arriba_ = glm::normalize(arriba * std::cos(r) + derecha * std::sin(r));
}

void CamaraLibre::actualizar(GLFWwindow* w, double dt) {
    double x, y;
    glfwGetCursorPos(w, &x, &y);

    // --- X (pitch) y Y (yaw) con botón derecho o flechas ---
    const bool presionado = glfwGetMouseButton(w, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
    if (presionado && !mirando_) {
        glfwSetInputMode(w, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        ultimoX_ = x;
        ultimoY_ = y;
    } else if (!presionado && mirando_) {
        glfwSetInputMode(w, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    }
    mirando_ = presionado;
    if (mirando_) {
        yaw_ += float(x - ultimoX_) * sensibilidad_;
        pitch_ -= float(y - ultimoY_) * sensibilidad_;
        ultimoX_ = x;
        ultimoY_ = y;
    }

    const float tecla = 70.0f * static_cast<float>(dt);
    if (glfwGetKey(w, GLFW_KEY_LEFT) == GLFW_PRESS) yaw_ -= tecla;
    if (glfwGetKey(w, GLFW_KEY_RIGHT) == GLFW_PRESS) yaw_ += tecla;
    if (glfwGetKey(w, GLFW_KEY_UP) == GLFW_PRESS) pitch_ += tecla;
    if (glfwGetKey(w, GLFW_KEY_DOWN) == GLFW_PRESS) pitch_ -= tecla;
    pitch_ = std::clamp(pitch_, -89.0f, 89.0f);

    // --- Z (roll) con botón central o Z / C ---
    const bool medio = glfwGetMouseButton(w, GLFW_MOUSE_BUTTON_MIDDLE) == GLFW_PRESS;
    if (medio && !rolando_) ultimoRollX_ = x;
    rolando_ = medio;
    if (rolando_) {
        roll_ += float(x - ultimoRollX_) * sensibilidad_;
        ultimoRollX_ = x;
    }
    if (glfwGetKey(w, GLFW_KEY_Z) == GLFW_PRESS) roll_ -= tecla;
    if (glfwGetKey(w, GLFW_KEY_C) == GLFW_PRESS) roll_ += tecla;

    recalcularFrente();

    // --- mover (Q/E siguen el eje vertical del mundo, no el roll) ---
    float v = velocidad_ * float(dt);
    if (glfwGetKey(w, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) v *= 3.0f;
    const glm::vec3 derecha = glm::normalize(glm::cross(frente_, arriba_));
    const glm::vec3 mundoArriba(0.0f, 1.0f, 0.0f);
    glm::vec3 delta(0.0f);
    if (glfwGetKey(w, GLFW_KEY_W) == GLFW_PRESS) delta += frente_ * v;
    if (glfwGetKey(w, GLFW_KEY_S) == GLFW_PRESS) delta -= frente_ * v;
    if (glfwGetKey(w, GLFW_KEY_D) == GLFW_PRESS) delta += derecha * v;
    if (glfwGetKey(w, GLFW_KEY_A) == GLFW_PRESS) delta -= derecha * v;
    if (glfwGetKey(w, GLFW_KEY_SPACE) == GLFW_PRESS) delta += mundoArriba * v;
    if (glfwGetKey(w, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) delta -= mundoArriba * v;

    const glm::vec3 destino = posicion_ + delta;
    posicion_ = resolver_ ? resolver_(posicion_, destino) : destino;
    if (posicion_.y < 0.35f) posicion_.y = 0.35f;
}
