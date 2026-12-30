cmake_minimum_required(VERSION 3.25)
project(cutefish-app-store VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(CutefishToolkit REQUIRED)
include(GNUInstallDirs)

add_library(tienda STATIC
  src/controller/biblioteca_controller.cpp
  src/controller/imagenes_controller.cpp
  src/controller/tienda_controller.cpp
  src/dao/archivo_dao.cpp
  src/dao/aviso_dao.cpp
  src/dao/catalogo_dao.cpp
  src/dao/catalogos_dao.cpp
  src/dao/debian_catalogo_dao.cpp
  src/dao/debian_gestor_dao.cpp
  src/dao/dock_dao.cpp
  src/dao/flatpak_dao.cpp
  src/dao/gestores_dao.cpp
  src/dao/http_dao.cpp
  src/dao/imagen_dao.cpp
  src/dao/packagekit.cpp
  src/dao/propias_dao.cpp
  src/dao/propias_gestor_dao.cpp
  src/dao/temas_dao.cpp
  src/dao/usuario_dao.cpp
  src/util/orden.cpp
  src/util/permisos.cpp
  src/util/recursos.cpp
  src/util/texto.cpp
  src/util/yaml.cpp
  src/view/acerca.cpp
  src/view/barra_superior.cpp
  src/view/componentes.cpp
  src/view/glifos.cpp
  src/view/pagina_ficha.cpp
  src/view/pagina_inicio.cpp
  src/view/paginas_listas.cpp
  src/view/ventana.cpp)
target_include_directories(tienda PUBLIC src)
target_link_libraries(tienda PUBLIC Cutefish::Toolkit util)
target_compile_definitions(tienda PRIVATE APP_VERSION="${PROJECT_VERSION}")
target_compile_options(tienda PRIVATE -Wall -Wextra)

add_executable(cutefish-app-store src/main.cpp)
target_link_libraries(cutefish-app-store PRIVATE tienda)

file(CREATE_LINK ${CMAKE_SOURCE_DIR}/recursos ${CMAKE_BINARY_DIR}/recursos SYMBOLIC)

enable_testing()
add_executable(pruebas tests/pruebas.cpp)
target_link_libraries(pruebas PRIVATE tienda)
add_test(NAME pruebas COMMAND pruebas)

install(TARGETS cutefish-app-store DESTINATION ${CMAKE_INSTALL_BINDIR})
# Con la ruta entera: el escritorio no siempre tiene ~/.local/bin en su PATH. Se
# decide al instalar: el paquete va a /usr aunque build/ se configurara con otro prefijo.
install(CODE "
  set(PROGRAMA \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}/cutefish-app-store\")
  if(PROGRAMA MATCHES \"/_CPack_Packages/\")
    set(PROGRAMA \"/usr/${CMAKE_INSTALL_BINDIR}/cutefish-app-store\")
  endif()
  configure_file(\"${CMAKE_SOURCE_DIR}/data/cutefish-app-store.desktop\" \"${CMAKE_BINARY_DIR}/cutefish-app-store.desktop\" @ONLY)")
install(FILES ${CMAKE_BINARY_DIR}/cutefish-app-store.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
# Solo lo que carga el programa; el icono va aparte, en hicolor.
install(FILES recursos/cutefish-app-store.svg recursos/logo-con-nombre-claro.svg recursos/logo-con-nombre-oscuro.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/cutefish-app-store/recursos)
# El de las notificaciones, con la ruta entera.
install(FILES recursos/png/cutefish-app-store-128.png DESTINATION ${CMAKE_INSTALL_DATADIR}/cutefish-app-store/recursos/png)
install(DIRECTORY recursos/apps DESTINATION ${CMAKE_INSTALL_DATADIR}/cutefish-app-store/recursos)
install(FILES recursos/cutefish-app-store.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
foreach(lado 16 22 24 32 48 64 128 256 512)
  install(FILES recursos/png/cutefish-app-store-${lado}.png RENAME cutefish-app-store.png
          DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${lado}x${lado}/apps)
endforeach()
install(FILES packaging/copyright DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/cutefish-app-store)

# El paquete: cpack --config <build>/CPackConfig.cmake
set(CPACK_GENERATOR DEB)
set(CPACK_PACKAGE_NAME cutefish-app-store)
set(CPACK_PACKAGE_FILE_NAME ${CPACK_PACKAGE_NAME}-${PROJECT_VERSION})
set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
set(CPACK_STRIP_FILES ON)
set(CPACK_INSTALL_DEFAULT_DIRECTORY_PERMISSIONS
    OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Ing. Ricardo Escobedo <RicardoSync@users.noreply.github.com>")
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE https://github.com/RicardoSync/cutefish-app-store)
set(CPACK_DEBIAN_PACKAGE_SECTION admin)
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS "ca-certificates, curl, hicolor-icon-theme, packagekit")
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "cutefish-desktop, flatpak")
set(CPACK_DEBIAN_PACKAGE_DESCRIPTION "Tienda de apps para el escritorio Cutefish
Busca, instala, actualiza y elimina apps de Flathub y de los repositorios de
Debian desde una sola ventana, y trae las apps hechas para Cutefish. Muestra
el avance en la barra superior y las actualizaciones pendientes en el dock.")
include(CPack)
