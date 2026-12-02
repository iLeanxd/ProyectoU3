#include "Malla.h"
#include <cstddef>

Malla::Malla(const std::vector<Vertice>& v, const std::vector<unsigned>& i)
    : vertices_(v), indices_(i) {
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glGenBuffers(1, &ebo_);

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Vertice), v.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, i.size() * sizeof(unsigned), i.data(), GL_STATIC_DRAW);

    // location 0: posición
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertice),
                          reinterpret_cast<void*>(offsetof(Vertice, posicion)));

    // location 1: normal
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertice),
                          reinterpret_cast<void*>(offsetof(Vertice, normal)));

    // location 2: uv
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertice),
                          reinterpret_cast<void*>(offsetof(Vertice, uv)));

    // location 3: IDs de huesos (enteros -> IPointer)
    glEnableVertexAttribArray(3);
    glVertexAttribIPointer(3, MAX_HUESOS_INFLUENCIA, GL_INT, sizeof(Vertice),
                           reinterpret_cast<void*>(offsetof(Vertice, huesosIds)));

    // location 4: pesos de influencia
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, MAX_HUESOS_INFLUENCIA, GL_FLOAT, GL_FALSE, sizeof(Vertice),
                          reinterpret_cast<void*>(offsetof(Vertice, pesos)));

    glBindVertexArray(0);
}

Malla::~Malla() {
    glDeleteBuffers(1, &vbo_);
    glDeleteBuffers(1, &ebo_);
    glDeleteVertexArrays(1, &vao_);
}

void Malla::dibujar() const {
    glBindVertexArray(vao_);
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indices_.size()), GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}