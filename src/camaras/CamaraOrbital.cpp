#include "CamaraOrbital.h"
#include <algorithm>
#include <cmath>

CamaraOrbital::CamaraOrbital() { recalcular(); }

void CamaraOrbital::acercar(float delta) {
    distancia_ = std::clamp(distancia_ - delta, minDistancia_, maxDistancia_);
    recalcular();
}

void CamaraOrbital::recalcular() {
    const float y = glm::radians(yaw_);
    const float p = glm::radians(pitch_);
    const glm::vec3 offset(distancia_ * std::cos(p) * std::sin(y),
                           distancia_ * std::sin(p),
                           distancia_ * std::cos(p) * std::cos(y));
    posicion_ = objetivo_ + offset;
    frente_ = glm::normalize(objetivo_ - posicion_);
    arriba_ = glm::vec3(0.0f, 1.0f, 0.0f);
}

void CamaraOrbital::actualizar(GLFWwindow* w, double dt) {
    const bool presionado = glfwGetMouseButton(w, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
    double x, y;
    glfwGetCursorPos(w, &x, &y);
    if (presionado && !arrastrando_) {
        ultimoX_ = x;
        ultimoY_ = y;
    }
    if (presionado) {
        yaw_ += float(x - ultimoX_) * sensibilidad_;
        pitch_ += float(y - ultimoY_) * sensibilidad_;
        ultimoX_ = x;
        ultimoY_ = y;
    }
    arrastrando_ = presionado;

    const bool manual = arrastrando_ ||
                        glfwGetKey(w, GLFW_KEY_A) == GLFW_PRESS ||
                        glfwGetKey(w, GLFW_KEY_D) == GLFW_PRESS ||
                        glfwGetKey(w, GLFW_KEY_W) == GLFW_PRESS ||
                        glfwGetKey(w, GLFW_KEY_S) == GLFW_PRESS ||
                        glfwGetKey(w, GLFW_KEY_LEFT) == GLFW_PRESS ||
                        glfwGetKey(w, GLFW_KEY_RIGHT) == GLFW_PRESS ||
                        glfwGetKey(w, GLFW_KEY_UP) == GLFW_PRESS ||
                        glfwGetKey(w, GLFW_KEY_DOWN) == GLFW_PRESS ||
                        glfwGetKey(w, GLFW_KEY_Q) == GLFW_PRESS ||
                        glfwGetKey(w, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS;
    if (autoRotar_ && !manual) yaw_ += 10.0f * static_cast<float>(dt);

    const float paso = 55.0f * static_cast<float>(dt);
    if (glfwGetKey(w, GLFW_KEY_A) == GLFW_PRESS || glfwGetKey(w, GLFW_KEY_LEFT) == GLFW_PRESS)
        yaw_ -= paso;
    if (glfwGetKey(w, GLFW_KEY_D) == GLFW_PRESS || glfwGetKey(w, GLFW_KEY_RIGHT) == GLFW_PRESS)
        yaw_ += paso;
    if (glfwGetKey(w, GLFW_KEY_W) == GLFW_PRESS || glfwGetKey(w, GLFW_KEY_UP) == GLFW_PRESS)
        pitch_ += paso;
    if (glfwGetKey(w, GLFW_KEY_S) == GLFW_PRESS || glfwGetKey(w, GLFW_KEY_DOWN) == GLFW_PRESS)
        pitch_ -= paso;
    if (glfwGetKey(w, GLFW_KEY_Q) == GLFW_PRESS) distancia_ += 8.0f * static_cast<float>(dt);
    if (glfwGetKey(w, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) distancia_ -= 8.0f * static_cast<float>(dt);

    pitch_ = std::clamp(pitch_, 8.0f, 80.0f);
    distancia_ = std::clamp(distancia_, minDistancia_, maxDistancia_);
    recalcular();
}
