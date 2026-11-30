cmake_minimum_required(VERSION 3.16)
project(gemelo LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)

find_package(OpenGL REQUIRED)
find_package(GLEW REQUIRED)
find_package(glfw3 REQUIRED)
find_package(glm REQUIRED)
find_package(assimp REQUIRED)

add_executable(gemelo
    src/main.cpp
    src/core/Aplicacion.cpp
    src/render/Shader.cpp
    src/render/Malla.cpp
    src/render/CargadorModelo.cpp
    src/camaras/Camara.cpp
    src/camaras/CamaraLibre.cpp
    src/objetos/Suelo.cpp
    src/objetos/ObjetoMovible.cpp
    src/objetos/PlanoEdificio.cpp
    src/objetos/Edificio.cpp
)

target_include_directories(gemelo PRIVATE src)
target_link_libraries(gemelo PRIVATE GLEW::GLEW glfw OpenGL::GL glm::glm assimp::assimp)

# Copiar recursos a la carpeta de compilación (build/) tras compilar
add_custom_command(TARGET gemelo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/Shaders"
        "$<TARGET_FILE_DIR:gemelo>/Shaders"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/Texturas"
        "$<TARGET_FILE_DIR:gemelo>/Texturas"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/Objetos"
        "$<TARGET_FILE_DIR:gemelo>/Objetos"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/config"
        "$<TARGET_FILE_DIR:gemelo>/config"
    COMMENT "Copiando recursos al directorio del ejecutable..."
)