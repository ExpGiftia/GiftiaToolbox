cmake_minimum_required(VERSION 3.22)
project(GiftiaToolbox VERSION 0.1.0 LANGUAGES CXX RC)
set(CMAKE_CXX_STANDARD 20)
find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Svg Network)
add_executable(GiftiaIcon src/icon.cpp)
target_compile_options(GiftiaIcon PRIVATE /utf-8 /permissive-)
target_link_libraries(GiftiaIcon PRIVATE Qt6::Gui Qt6::Svg)
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/Giftia.ico"
    COMMAND ${CMAKE_COMMAND} -E env "PATH=$<TARGET_FILE_DIR:Qt6::Core>" "$<TARGET_FILE:GiftiaIcon>" "${PROJECT_SOURCE_DIR}/assets/logo.svg" "${CMAKE_CURRENT_BINARY_DIR}/Giftia.ico"
    DEPENDS GiftiaIcon assets/logo.svg VERBATIM)
add_custom_target(GiftiaBrand DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/Giftia.ico")
add_executable(GiftiaToolbox WIN32 src/main.cpp src/engine.cpp src/window.cpp src/app.rc)
add_dependencies(GiftiaToolbox GiftiaBrand)
target_include_directories(GiftiaToolbox PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_options(GiftiaToolbox PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/utf-8> $<$<COMPILE_LANGUAGE:CXX>:/MP> $<$<COMPILE_LANGUAGE:CXX>:/permissive->)
target_link_libraries(GiftiaToolbox PRIVATE Qt6::Widgets Qt6::Svg Qt6::Network)
target_sources(GiftiaToolbox PRIVATE src/language.h)
set_target_properties(GiftiaToolbox PROPERTIES AUTOMOC ON RUNTIME_OUTPUT_DIRECTORY_RELEASE "${PROJECT_SOURCE_DIR}")



option(GIFTIA_TESTS "Build native smoke tests" OFF)
if(GIFTIA_TESTS)
  add_executable(GiftiaSmoke tests/smoke.cpp)
  target_compile_options(GiftiaSmoke PRIVATE /utf-8 /permissive-)
  target_link_libraries(GiftiaSmoke PRIVATE Qt6::Widgets Qt6::Svg Qt6::Network)
  target_sources(GiftiaSmoke PRIVATE src/language.h)
  set_target_properties(GiftiaSmoke PROPERTIES AUTOMOC ON RUNTIME_OUTPUT_DIRECTORY_RELEASE "${PROJECT_SOURCE_DIR}")
endif()
