# Pardus Mobil kabuğu: ana ekran (C++17 + Qt 6 Widgets + layer-shell-qt; QML YOK).
# Pardus 25 deposundaki paketlerle internetsiz derlenir (scripts/uygulama-chroot-derle.sh):
#   cmake g++ qt6-base-dev qt6-wayland-dev liblayershellqtinterface-dev libwayland-dev
# Yalnızca Qt'siz çekirdek ve testleri: cmake -DKABUK_YALNIZ_CEKIRDEK=ON
cmake_minimum_required(VERSION 3.25)
project(pardusm-kabuk VERSION 0.6.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
add_compile_options(-Wall -Wextra -Wpedantic -Wshadow -fstack-protector-strong -fstack-clash-protection)
add_link_options(-Wl,-z,relro,-z,now -Wl,-z,noexecstack)

option(KABUK_YALNIZ_CEKIRDEK "Yalnızca Qt'siz çekirdek kütüphane ve birim testleri" OFF)
option(KABUK_SANITIZER "AddressSanitizer + UndefinedBehaviorSanitizer ile derle (GL6.05)" OFF)
option(KABUK_FUZZ "Clang libFuzzer hedeflerini derle (Q1.06)" OFF)

if(KABUK_SANITIZER)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

# Çekirdek: hareket ve yay mantığı, Türkçe metin, .desktop okuyucu, bildirim politikası. Yalnızca standart C++.
add_library(kabuk_cekirdek STATIC
    src/cekirdek/yay.cpp
    src/cekirdek/hareket.cpp
    src/cekirdek/metin.cpp
    src/cekirdek/duzen.cpp
    src/cekirdek/masaustu.cpp
    src/cekirdek/yol.cpp
    src/cekirdek/pencere_listesi.cpp
    src/cekirdek/bildirim.cpp
    src/cekirdek/son_uygulamalar.cpp
    src/cekirdek/kilit_durumu.cpp)
target_include_directories(kabuk_cekirdek PUBLIC src/cekirdek)

enable_testing()
add_executable(cekirdek-test tests/cekirdek_test.cpp)
target_link_libraries(cekirdek-test PRIVATE kabuk_cekirdek)
add_test(NAME cekirdek COMMAND cekirdek-test)

add_executable(fuzz-duman tests/fuzz/fuzz_duman.cpp)
target_link_libraries(fuzz-duman PRIVATE kabuk_cekirdek)
add_test(NAME fuzz-duman COMMAND fuzz-duman)

if(KABUK_FUZZ)
    foreach(hedef masaustu yol metin bildirim)
        add_executable(fuzz-${hedef} tests/fuzz/fuzz_${hedef}.cpp)
        target_link_libraries(fuzz-${hedef} PRIVATE kabuk_cekirdek)
        target_compile_options(fuzz-${hedef} PRIVATE -fsanitize=fuzzer,address,undefined -fno-omit-frame-pointer)
        target_link_options(fuzz-${hedef} PRIVATE -fsanitize=fuzzer,address,undefined)
    endforeach()
endif()

if(NOT KABUK_YALNIZ_CEKIRDEK)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets DBus)
    find_package(Threads REQUIRED)
    # Kilit ekranı parola doğrulaması (libpam0g-dev)
    find_path(PAM_BASLIK security/pam_appl.h REQUIRED)
    find_library(PAM_KUTUPHANE pam REQUIRED)
    find_package(LayerShellQt 6 REQUIRED)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(WAYLAND REQUIRED IMPORTED_TARGET wayland-client)
    set(CMAKE_AUTOMOC ON)

    # Wayland protokolleri: istemci kodu wayland-scanner ile üretilir (protokoller/)
    find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)
    set(PROTOKOL wlr-foreign-toplevel-management-unstable-v1)
    set(PROTOKOL_XML ${CMAKE_CURRENT_SOURCE_DIR}/protokoller/${PROTOKOL}.xml)
    add_custom_command(
        OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${PROTOKOL}-client-protocol.h ${CMAKE_CURRENT_BINARY_DIR}/${PROTOKOL}-protocol.c
        COMMAND ${WAYLAND_SCANNER} client-header ${PROTOKOL_XML} ${CMAKE_CURRENT_BINARY_DIR}/${PROTOKOL}-client-protocol.h
        COMMAND ${WAYLAND_SCANNER} private-code ${PROTOKOL_XML} ${CMAKE_CURRENT_BINARY_DIR}/${PROTOKOL}-protocol.c
        DEPENDS ${PROTOKOL_XML}
        COMMENT "wayland-scanner: ${PROTOKOL}")
    set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/${PROTOKOL}-protocol.c PROPERTIES COMPILE_OPTIONS "-w")

    add_library(kabuk_arayuz STATIC
        src/anaekran.cpp
        src/bildirim.cpp
        src/son_uygulamalar.cpp
        src/simge.cpp
        src/katman.cpp
        src/cizim.cpp
        src/pencereler.cpp
        src/gezinme.cpp
        src/panel.cpp
        src/kilit.cpp
        src/dogrulama.cpp
        src/guc.cpp
        ${CMAKE_CURRENT_BINARY_DIR}/${PROTOKOL}-client-protocol.h
        ${CMAKE_CURRENT_BINARY_DIR}/${PROTOKOL}-protocol.c)
    target_include_directories(kabuk_arayuz
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_BINARY_DIR}
        PRIVATE ${PAM_BASLIK})
    target_link_libraries(kabuk_arayuz
        PUBLIC kabuk_cekirdek Qt6::Widgets Qt6::DBus LayerShellQt::Interface PkgConfig::WAYLAND
        PRIVATE ${PAM_KUTUPHANE} Threads::Threads)
    target_compile_definitions(kabuk_arayuz PUBLIC
        KABUK_SURUM="${PROJECT_VERSION}" QT_NO_KEYWORDS)

    add_executable(pardusm-kabuk src/main.cpp)
    target_link_libraries(pardusm-kabuk PRIVATE kabuk_arayuz)
    install(TARGETS pardusm-kabuk RUNTIME DESTINATION bin)

    add_executable(arayuz-test tests/arayuz_test.cpp)
    target_link_libraries(arayuz-test PRIVATE kabuk_arayuz)
    add_test(NAME arayuz COMMAND arayuz-test)
    set_tests_properties(arayuz PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
