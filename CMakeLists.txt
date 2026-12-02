cmake_minimum_required(VERSION 3.16)
project(gemelo LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)

find_package(OpenGL REQUIRED)
find_package(GLEW REQUIRED)
find_package(glfw3 REQUIRED)
find_package(glm REQUIRED)
find_package(assimp REQUIRED)
find_package(CURL REQUIRED)
find_package(Threads REQUIRED)
find_package(Freetype REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(ALSA REQUIRED alsa)

add_executable(gemelo
    src/main.cpp
    src/core/Aplicacion.cpp
    src/render/Shader.cpp
    src/render/Malla.cpp
    src/render/CargadorModelo.cpp
    src/render/Textura.cpp
    src/render/MallaProcedural.cpp
    src/animacion/Animador.cpp
    src/camaras/Camara.cpp
    src/camaras/CamaraLibre.cpp
    src/camaras/CamaraOrbital.cpp
    src/objetos/Suelo.cpp
    src/objetos/ObjetoMovible.cpp
    src/objetos/PlanoEdificio.cpp
    src/objetos/Edificio.cpp
    src/navegacion/Navegacion.cpp
    src/ia/Npc.cpp
    src/ia/GestorDialogo.cpp
    src/ia/ClienteDeepSeek.cpp
    src/ui/EntradaConsola.cpp
    src/ui/TextoPantalla.cpp
    src/ui/HudChat.cpp
    src/audio/CapturaMicro.cpp
    src/voz/ReconocedorVoz.cpp
)

target_include_directories(gemelo PRIVATE src ${FREETYPE_INCLUDE_DIRS} ${ALSA_INCLUDE_DIRS})
target_link_libraries(gemelo PRIVATE
    GLEW::GLEW glfw OpenGL::GL glm::glm assimp::assimp
    CURL::libcurl Threads::Threads
    Freetype::Freetype
    ${ALSA_LIBRARIES}
)

# Copiar recursos a build/ en cada compilación.
# Si existe Objetos/ (con chica.glb) se copia entero; si no, solo se crea la carpeta.
if(EXISTS "${CMAKE_SOURCE_DIR}/Objetos")
    set(CMD_OBJETOS ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/Objetos" "${CMAKE_BINARY_DIR}/Objetos")
else()
    set(CMD_OBJETOS ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/Objetos/movibles")
endif()

if(EXISTS "${CMAKE_SOURCE_DIR}/src/Texturas")
    set(CMD_SRC_TEXTURAS ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/src/Texturas" "${CMAKE_BINARY_DIR}/src/Texturas")
else()
    set(CMD_SRC_TEXTURAS ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/src/Texturas/personajes")
endif()

add_custom_target(recursos ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/Shaders" "${CMAKE_BINARY_DIR}/Shaders"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/Texturas" "${CMAKE_BINARY_DIR}/Texturas"
    COMMAND ${CMD_SRC_TEXTURAS}
    COMMAND ${CMD_OBJETOS}
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/config" "${CMAKE_BINARY_DIR}/config"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/Audio" "${CMAKE_BINARY_DIR}/Audio"
    COMMENT "Copiando recursos a la carpeta de compilación..."
)
add_dependencies(gemelo recursos)