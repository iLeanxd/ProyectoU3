#pragma once
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>

struct Personaje {
    glm::vec3 posicion{0.0f};
    float giro = 0.0f;   // radianes; 0 = mira a +Z

    glm::vec3 frente() const { return {std::sin(giro), 0.0f, std::cos(giro)}; }

    // llamar en el paso fijo, solo si la cámara 2 está activa
    void actualizar(GLFWwindow* v, float dt) {
        if (glfwGetKey(v, GLFW_KEY_A) == GLFW_PRESS) giro += 2.0f * dt;
        if (glfwGetKey(v, GLFW_KEY_D) == GLFW_PRESS) giro -= 2.0f * dt;
        if (glfwGetKey(v, GLFW_KEY_W) == GLFW_PRESS) posicion += frente() * 1.4f * dt;
        if (glfwGetKey(v, GLFW_KEY_S) == GLFW_PRESS) posicion -= frente() * 1.4f * dt;
    }

    glm::mat4 modelo() const {
        constexpr float ESCALA_MODELO = 100.0f; // escala ~0.0161 u a ~1.61 m
        glm::mat4 M = glm::translate(glm::mat4(1.0f), posicion);
        M = glm::rotate(M, giro, glm::vec3(0.0f, 1.0f, 0.0f));
        return glm::scale(M, glm::vec3(ESCALA_MODELO));
    }
};

inline glm::mat4 vistaSeguimiento(const Personaje& p) {
    const glm::vec3 arriba(0.0f, 1.0f, 0.0f);
    glm::vec3 ojo = p.posicion - p.frente() * 3.0f + arriba * 2.2f;
    glm::vec3 objetivo = p.posicion + arriba * 1.2f;
    return glm::lookAt(ojo, objetivo, arriba);
}