#include "CargadorModelo.h"
#include "animacion/Animador.h"
#include <algorithm>
#include <iostream>
#include <map>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <glm/gtc/matrix_inverse.hpp>
#define STB_IMAGE_STATIC            // evita choques si ya usas stb en otro archivo
#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>

namespace {

using CacheTexturas = std::map<std::string, std::shared_ptr<Textura>>;

glm::mat4 convertirMatriz(const aiMatrix4x4& m) {
    glm::mat4 res;
    res[0][0] = m.a1; res[1][0] = m.a2; res[2][0] = m.a3; res[3][0] = m.a4;
    res[0][1] = m.b1; res[1][1] = m.b2; res[2][1] = m.b3; res[3][1] = m.b4;
    res[0][2] = m.c1; res[1][2] = m.c2; res[2][2] = m.c3; res[3][2] = m.c4;
    res[0][3] = m.d1; res[1][3] = m.d2; res[2][3] = m.d3; res[3][3] = m.d4;
    return res;
}

// Carga una textura incrustada en el .glb o un archivo junto al modelo
std::shared_ptr<Textura> cargarTextura(const aiScene* escena, const std::string& nombre,
                                       const std::string& carpeta) {
    int w = 0, h = 0, canales = 0;
    unsigned char* px = nullptr;

    if (const aiTexture* t = escena->GetEmbeddedTexture(nombre.c_str())) {
        if (t->mHeight == 0)   // PNG o JPG comprimido
            px = stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(t->pcData),
                                       static_cast<int>(t->mWidth), &w, &h, &canales, 4);
    } else {
        px = stbi_load((carpeta + nombre).c_str(), &w, &h, &canales, 4);
    }

    if (!px) {
        std::cerr << "[Textura] No se pudo cargar: " << nombre << '\n';
        return nullptr;
    }

    auto textura = std::make_shared<Textura>();
    glGenTextures(1, &textura->id);
    glBindTexture(GL_TEXTURE_2D, textura->id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    stbi_image_free(px);
    return textura;
}

MaterialCargado procesarMaterial(const aiScene* escena, unsigned indice,
                                 const std::string& carpeta, CacheTexturas& cache) {
    MaterialCargado mat;
    const aiMaterial* am = escena->mMaterials[indice];

    aiColor4D c;
    if (aiGetMaterialColor(am, AI_MATKEY_COLOR_DIFFUSE, &c) == AI_SUCCESS)
        mat.color = glm::pow(glm::vec3(c.r, c.g, c.b), glm::vec3(1.0f / 2.2f));

    aiString nombre;
    if (am->GetTexture(aiTextureType_BASE_COLOR, 0, &nombre) == AI_SUCCESS ||
        am->GetTexture(aiTextureType_DIFFUSE, 0, &nombre) == AI_SUCCESS) {
        const std::string clave = nombre.C_Str();
        auto it = cache.find(clave);
        if (it == cache.end())
            it = cache.emplace(clave, cargarTextura(escena, clave, carpeta)).first;
        mat.textura = it->second;
    }
    return mat;
}

std::shared_ptr<Malla> procesarMalla(aiMesh* mesh, const glm::mat4& transformacion,
                                     const std::string& nombreNodo, bool esAnimado,
                                     std::unordered_map<std::string, InfoHueso>& mapaHuesos,
                                     int& contadorHuesos,
                                     glm::vec3& minBounds, glm::vec3& maxBounds) {
    std::vector<Vertice> vertices;
    std::vector<unsigned> indices;
    vertices.reserve(mesh->mNumVertices);

    const bool tieneHuesos = mesh->HasBones();
    const bool vincularANodo = !tieneHuesos && esAnimado && !nombreNodo.empty();
    const bool usarTransformLocal = tieneHuesos || vincularANodo;
    glm::mat3 matrizNormal(1.0f);
    if (!usarTransformLocal) {
        matrizNormal = glm::transpose(glm::inverse(glm::mat3(transformacion)));
    }

    for (unsigned i = 0; i < mesh->mNumVertices; ++i) {
        Vertice v{};

        glm::vec4 posLocal(mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z, 1.0f);
        glm::vec3 posBounds = tieneHuesos ? glm::vec3(posLocal) : glm::vec3(transformacion * posLocal);
        v.posicion = usarTransformLocal ? glm::vec3(posLocal) : posBounds;

        minBounds = glm::min(minBounds, posBounds);
        maxBounds = glm::max(maxBounds, posBounds);

        if (mesh->HasNormals()) {
            glm::vec3 normLocal(mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z);
            v.normal = usarTransformLocal ? glm::normalize(normLocal)
                                          : glm::normalize(matrizNormal * normLocal);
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

    if (vincularANodo) {
        int idHueso = -1;
        auto it = mapaHuesos.find(nombreNodo);
        if (it == mapaHuesos.end()) {
            if (contadorHuesos < MAX_HUESOS_SHADER) {
                idHueso = contadorHuesos++;
                mapaHuesos[nombreNodo] = {idHueso, glm::mat4(1.0f)};
            }
        } else {
            idHueso = it->second.id;
        }
        if (idHueso >= 0) {
            for (Vertice& vert : vertices) {
                vert.huesosIds[0] = idHueso;
                vert.pesos[0] = 1.0f;
            }
        }
    }

    // Extraer huesos y pesos de influencia por vértice
    for (unsigned b = 0; b < mesh->mNumBones; ++b) {
        const aiBone* hueso = mesh->mBones[b];
        std::string nombreHueso = hueso->mName.C_Str();

        int idHueso = -1;
        auto it = mapaHuesos.find(nombreHueso);
        if (it == mapaHuesos.end()) {
            if (contadorHuesos < MAX_HUESOS_SHADER) {
                idHueso = contadorHuesos++;
                mapaHuesos[nombreHueso] = {idHueso, convertirMatriz(hueso->mOffsetMatrix)};
            }
        } else {
            idHueso = it->second.id;
        }

        if (idHueso < 0) continue;

        for (unsigned w = 0; w < hueso->mNumWeights; ++w) {
            unsigned idVertice = hueso->mWeights[w].mVertexId;
            float peso = hueso->mWeights[w].mWeight;
            if (idVertice >= vertices.size() || peso <= 0.0f) continue;

            Vertice& vert = vertices[idVertice];
            for (int slot = 0; slot < MAX_HUESOS_INFLUENCIA; ++slot) {
                if (vert.huesosIds[slot] < 0) {
                    vert.huesosIds[slot] = idHueso;
                    vert.pesos[slot] = peso;
                    break;
                }
            }
        }
    }

    // Normalizar pesos para evitar encogimientos o estiramientos por imprecisión numérica
    for (Vertice& vert : vertices) {
        float suma = 0.0f;
        for (int slot = 0; slot < MAX_HUESOS_INFLUENCIA; ++slot) {
            if (vert.huesosIds[slot] >= 0) {
                suma += vert.pesos[slot];
            }
        }
        if (suma > 1e-6f) {
            for (int slot = 0; slot < MAX_HUESOS_INFLUENCIA; ++slot) {
                if (vert.huesosIds[slot] >= 0) {
                    vert.pesos[slot] /= suma;
                }
            }
        }
    }

    for (unsigned i = 0; i < mesh->mNumFaces; ++i) {
        const aiFace& cara = mesh->mFaces[i];
        if (cara.mNumIndices != 3) continue;   // ignora líneas y puntos
        for (unsigned j = 0; j < 3; ++j) {
            indices.push_back(cara.mIndices[j]);
        }
    }

    return std::make_shared<Malla>(vertices, indices);
}

void procesarNodo(aiNode* nodo, const aiScene* escena, const glm::mat4& transformPadre,
                  const std::string& carpeta, CacheTexturas& cache,
                  std::vector<SubMallaCargada>& salida) {
    glm::mat4 transformActual = transformPadre * convertirMatriz(nodo->mTransformation);
    std::unordered_map<std::string, InfoHueso> huesosVacios;
    int contadorVacio = 0;
    glm::vec3 minIgnorado(1e9f), maxIgnorado(-1e9f);

    for (unsigned i = 0; i < nodo->mNumMeshes; ++i) {
        aiMesh* mesh = escena->mMeshes[nodo->mMeshes[i]];
        std::string nombreMalla = mesh->mName.length > 0 ? mesh->mName.C_Str() : nodo->mName.C_Str();
        salida.push_back({nombreMalla,
                          procesarMalla(mesh, transformActual, nodo->mName.C_Str(), false,
                                        huesosVacios, contadorVacio, minIgnorado, maxIgnorado),
                          procesarMaterial(escena, mesh->mMaterialIndex, carpeta, cache)});
    }

    for (unsigned i = 0; i < nodo->mNumChildren; ++i) {
        procesarNodo(nodo->mChildren[i], escena, transformActual, carpeta, cache, salida);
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

    // carpeta del modelo (con la barra final), para texturas externas
    const auto barra = rutaArchivo.find_last_of('/');
    const std::string carpeta =
        barra == std::string::npos ? "" : rutaArchivo.substr(0, barra + 1);
    CacheTexturas cache;

    procesarNodo(escena->mRootNode, escena, glm::mat4(1.0f), carpeta, cache, resultado);
    std::cout << "[Assimp] Modelo cargado: " << rutaArchivo
              << " (" << resultado.size() << " submallas)\n";
    return resultado;
}

std::vector<SubMallaCargada> CargadorModelo::cargarAnimado(const std::string& rutaArchivo,
                                                             Animador& animadorOut,
                                                             glm::vec3* aabbMin,
                                                             glm::vec3* aabbMax) {
    std::vector<SubMallaCargada> resultado;
    Assimp::Importer importer;

    unsigned flags = aiProcess_Triangulate |
                     aiProcess_GenSmoothNormals |
                     aiProcess_FlipUVs |
                     aiProcess_JoinIdenticalVertices |
                     aiProcess_LimitBoneWeights;

    const aiScene* escena = importer.ReadFile(rutaArchivo, flags);
    if (!escena || (escena->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !escena->mRootNode) {
        std::cerr << "[Assimp] Error al cargar modelo animado '" << rutaArchivo << "': "
                  << importer.GetErrorString() << '\n';
        return resultado;
    }

    const auto barra = rutaArchivo.find_last_of('/');
    const std::string carpeta =
        barra == std::string::npos ? "" : rutaArchivo.substr(0, barra + 1);
    CacheTexturas cache;
    std::unordered_map<std::string, InfoHueso> mapaHuesos;
    int contadorHuesos = 0;
    glm::vec3 minBounds(1e9f), maxBounds(-1e9f);

    const bool esAnimado = escena->mNumAnimations > 0;
    auto recorrer = [&](auto& self, aiNode* nodo, const glm::mat4& transformPadre) -> void {
        glm::mat4 transformActual = transformPadre * convertirMatriz(nodo->mTransformation);
        for (unsigned i = 0; i < nodo->mNumMeshes; ++i) {
            aiMesh* mesh = escena->mMeshes[nodo->mMeshes[i]];
            std::string nombreMalla = mesh->mName.length > 0 ? mesh->mName.C_Str() : nodo->mName.C_Str();
            resultado.push_back({nombreMalla,
                                 procesarMalla(mesh, transformActual, nodo->mName.C_Str(), esAnimado,
                                               mapaHuesos, contadorHuesos, minBounds, maxBounds),
                                 procesarMaterial(escena, mesh->mMaterialIndex, carpeta, cache)});
        }
        for (unsigned i = 0; i < nodo->mNumChildren; ++i) {
            self(self, nodo->mChildren[i], transformActual);
        }
    };

    recorrer(recorrer, escena->mRootNode, glm::mat4(1.0f));
    animadorOut.cargarDesdeEscena(escena, mapaHuesos, contadorHuesos);
    if (aabbMin) *aabbMin = minBounds;
    if (aabbMax) *aabbMax = maxBounds;
    std::cout << "[Assimp] Modelo animado cargado: " << rutaArchivo
              << " (" << resultado.size() << " submallas, " << contadorHuesos << " huesos)"
              << " | min=(" << minBounds.x << ", " << minBounds.y << ", " << minBounds.z << ")"
              << " max=(" << maxBounds.x << ", " << maxBounds.y << ", " << maxBounds.z << ")\n";
    return resultado;
}