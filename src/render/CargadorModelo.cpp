#include "CargadorModelo.h"
#include <iostream>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <glm/gtc/matrix_inverse.hpp>

namespace {

glm::mat4 convertirMatriz(const aiMatrix4x4& m) {
    glm::mat4 res;
    res[0][0] = m.a1; res[1][0] = m.a2; res[2][0] = m.a3; res[3][0] = m.a4;
    res[0][1] = m.b1; res[1][1] = m.b2; res[2][1] = m.b3; res[3][1] = m.b4;
    res[0][2] = m.c1; res[1][2] = m.c2; res[2][2] = m.c3; res[3][2] = m.c4;
    res[0][3] = m.d1; res[1][3] = m.d2; res[2][3] = m.d3; res[3][3] = m.d4;
    return res;
}

std::shared_ptr<Malla> procesarMalla(aiMesh* mesh, const glm::mat4& transformacion) {
    std::vector<Vertice> vertices;
    std::vector<unsigned> indices;
    vertices.reserve(mesh->mNumVertices);

    glm::mat3 matrizNormal = glm::transpose(glm::inverse(glm::mat3(transformacion)));

    for (unsigned i = 0; i < mesh->mNumVertices; ++i) {
        Vertice v{};

        glm::vec4 posLocal(mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z, 1.0f);
        v.posicion = glm::vec3(transformacion * posLocal);

        if (mesh->HasNormals()) {
            glm::vec3 normLocal(mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z);
            v.normal = glm::normalize(matrizNormal * normLocal);
        } else {
            v.normal = glm::vec3(0.0f, 1.0f, 0.0f);
        }

        if (mesh->mTextureCoords[0]) {
            v.uv = glm::vec2(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y);
        } else {
            v.uv = glm::vec2(0.0f, 0.0f);
        }

        vertices.push_back(v);
    }

    for (unsigned i = 0; i < mesh->mNumFaces; ++i) {
        const aiFace& cara = mesh->mFaces[i];
        for (unsigned j = 0; j < cara.mNumIndices; ++j) {
            indices.push_back(cara.mIndices[j]);
        }
    }

    return std::make_shared<Malla>(vertices, indices);
}

void procesarNodo(aiNode* nodo, const aiScene* escena, const glm::mat4& transformPadre,
                  std::vector<SubMallaCargada>& salida) {
    glm::mat4 transformActual = transformPadre * convertirMatriz(nodo->mTransformation);

    for (unsigned i = 0; i < nodo->mNumMeshes; ++i) {
        aiMesh* mesh = escena->mMeshes[nodo->mMeshes[i]];
        std::string nombreMalla = mesh->mName.length > 0 ? mesh->mName.C_Str() : nodo->mName.C_Str();
        salida.push_back({nombreMalla, procesarMalla(mesh, transformActual)});
    }

    for (unsigned i = 0; i < nodo->mNumChildren; ++i) {
        procesarNodo(nodo->mChildren[i], escena, transformActual, salida);
    }
}

} // namespace

std::vector<SubMallaCargada> CargadorModelo::cargar(const std::string& rutaArchivo) {
    std::vector<SubMallaCargada> resultado;
    Assimp::Importer importer;

    unsigned flags = aiProcess_Triangulate |
                     aiProcess_GenSmoothNormals |
                     aiProcess_FlipUVs |
                     aiProcess_JoinIdenticalVertices;

    const aiScene* escena = importer.ReadFile(rutaArchivo, flags);
    if (!escena || (escena->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !escena->mRootNode) {
        std::cerr << "[Assimp] Error al cargar '" << rutaArchivo << "': "
                  << importer.GetErrorString() << '\n';
        return resultado;
    }

    procesarNodo(escena->mRootNode, escena, glm::mat4(1.0f), resultado);
    std::cout << "[Assimp] Modelo cargado: " << rutaArchivo
              << " (" << resultado.size() << " submallas)\n";
    return resultado;
}