# Pardus Mobil kabuğu: ana ekran (C++17 + Qt 6 Widgets + layer-shell-qt; QML YOK).
# Pardus 25 deposundaki paketlerle internetsiz derlenir (scripts/uygulama-chroot-derle.sh):
#   cmake g++ qt6-base-dev qt6-wayland-dev liblayershellqtinterface-dev libwayland-dev
# Yalnızca Qt'siz çekirdek ve testleri: cmake -DKABUK_YALNIZ_CEKIRDEK=ON
cmake_minimum_required(VERSION 3.25)
project(pardusm-kabuk VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
add_compile_options(-Wall -Wextra -Wpedantic -Wshadow)

option(KABUK_YALNIZ_CEKIRDEK "Yalnızca Qt'siz çekirdek kütüphane ve birim testleri" OFF)

# Çekirdek: hareket ve yay mantığı, Türkçe metin, .desktop okuyucu. Yalnızca standart C++.
add_library(kabuk_cekirdek STATIC
    src/cekirdek/yay.cpp
    src/cekirdek/hareket.cpp
    src/cekirdek/metin.cpp
    src/cekirdek/duzen.cpp
    src/cekirdek/masaustu.cpp
    src/cekirdek/yol.cpp)
target_include_directories(kabuk_cekirdek PUBLIC src/cekirdek)

enable_testing()
add_executable(cekirdek-test tests/cekirdek_test.cpp)
target_link_libraries(cekirdek-test PRIVATE kabuk_cekirdek)
add_test(NAME cekirdek COMMAND cekirdek-test)

if(NOT KABUK_YALNIZ_CEKIRDEK)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets)
    find_package(LayerShellQt 6 REQUIRED)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(WAYLAND REQUIRED IMPORTED_TARGET wayland-client)
    set(CMAKE_AUTOMOC ON)

    add_executable(pardusm-kabuk
        src/main.cpp
        src/anaekran.cpp
        src/simge.cpp
        src/katman.cpp
        src/cizim.cpp)
    target_link_libraries(pardusm-kabuk PRIVATE
        kabuk_cekirdek Qt6::Widgets LayerShellQt::Interface PkgConfig::WAYLAND)
    target_compile_definitions(pardusm-kabuk PRIVATE
        KABUK_SURUM="${PROJECT_VERSION}" QT_NO_KEYWORDS)
    install(TARGETS pardusm-kabuk RUNTIME DESTINATION bin)
endif()
