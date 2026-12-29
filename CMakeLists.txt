cmake_minimum_required(VERSION 3.21)
project(FocusMode VERSION 0.7.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Statik CRT: tek basina calisan, ek DLL istemeyen bir exe
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Dear ImGui (istatistik penceresi icin)
include(FetchContent)
FetchContent_Declare(imgui
  URL https://github.com/ocornut/imgui/archive/refs/tags/v1.91.8.zip
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(imgui)

add_library(imgui STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends ${imgui_SOURCE_DIR}/misc/cpp)
target_compile_definitions(imgui PUBLIC UNICODE _UNICODE)

add_executable(FocusMode WIN32
  src/main.cpp
  src/uygulama.cpp
  src/acikoturum.cpp
  src/ayarlar.cpp
  src/gunluk.cpp
  src/masaustu.cpp
  src/bildirim.cpp
  src/istatistik.cpp
  src/ayarsayfasi.cpp
  src/gunduzenle.cpp
  src/kitaplar.cpp
  src/liste.cpp
  src/listesekmesi.cpp
  src/notlar.cpp
  src/hizlinot.cpp
  src/derssecici.cpp
  src/guncelleme.cpp
  src/util.cpp
  src/app.manifest)

# Guncellemeyi denemek icin eski surum gibi gorunen bir derleme: -DTEST_SURUMU=0.0.1
set(CALISMA_MODU_SURUM "${PROJECT_VERSION}")
if(TEST_SURUMU)
  set(CALISMA_MODU_SURUM "${TEST_SURUMU}")
endif()
target_compile_definitions(FocusMode PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
  CALISMA_MODU_SURUM="${CALISMA_MODU_SURUM}")
target_link_libraries(FocusMode PRIVATE imgui d3d11 dxgi d3dcompiler user32 shell32 ole32 uuid
  advapi32 gdi32 dwmapi shlwapi comdlg32 winhttp)

if(MSVC)
  target_compile_options(FocusMode PRIVATE /utf-8 /W3 /permissive-)
  target_compile_options(imgui PRIVATE /utf-8)
endif()

# Pencere gerektirmeyen kisimlarin testleri: cmake ... -DTESTLER=ON, sonra ctest
option(TESTLER "Testleri de derle" OFF)
if(TESTLER)
  enable_testing()
  add_executable(testler test/testler.cpp src/acikoturum.cpp src/ayarlar.cpp src/gunluk.cpp src/kitaplar.cpp src/liste.cpp src/util.cpp)
  target_include_directories(testler PRIVATE src)
  target_compile_definitions(testler PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(testler PRIVATE user32 shell32 ole32 uuid advapi32)
  if(MSVC)
    target_compile_options(testler PRIVATE /utf-8 /W3 /permissive-)
  endif()
  add_test(NAME testler COMMAND testler)
endif()
