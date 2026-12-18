cmake_minimum_required(VERSION 3.28)
project(CheeseEngine VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)


option(BUILD_ENGINE "Build engine" ON)
option(BUILD_DOCS "Build documentation" OFF)
option(BUILD_THREE_COINS "Build the single-file API example" ${PROJECT_IS_TOP_LEVEL})
option(BUILD_SLIDING_CUBE "Build the SlidingCube example" ${PROJECT_IS_TOP_LEVEL})
option(BUILD_TRIANGLE_JUMP "Build the TriangleJump platformer" ${PROJECT_IS_TOP_LEVEL})


if(BUILD_ENGINE)

include(FetchContent)

# Prefer a locally unpacked release for offline builds, unless explicitly overridden.
if(NOT FETCHCONTENT_SOURCE_DIR_ENTT AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.deps/entt-3.16.0/CMakeLists.txt")
    set(FETCHCONTENT_SOURCE_DIR_ENTT "${CMAKE_CURRENT_SOURCE_DIR}/.deps/entt-3.16.0")
endif()

FetchContent_Declare(
    entt
    GIT_REPOSITORY https://github.com/skypjack/entt.git
    GIT_TAG        v3.16.0
    FIND_PACKAGE_ARGS 3.16 CONFIG NAMES EnTT
)

FetchContent_Declare(
    glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    FIND_PACKAGE_ARGS CONFIG
)

FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    FIND_PACKAGE_ARGS 3.4 CONFIG NAMES glfw3
)

FetchContent_MakeAvailable(entt glm glfw)

find_package(Vulkan REQUIRED)

set(SOURCES
    src/game.cpp
    src/graphicCore.cc
    src/renderQueue.cc
    src/types.cpp
)

add_library(CheeseEngine SHARED ${SOURCES})

add_library(Cheese::CheeseEngine ALIAS CheeseEngine)
target_compile_features(CheeseEngine PUBLIC cxx_std_20)
set_target_properties(CheeseEngine PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN YES
)
target_include_directories(CheeseEngine
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE inc
)
target_link_libraries(CheeseEngine PRIVATE Vulkan::Vulkan EnTT::EnTT glm::glm glfw)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_options(CheeseEngine PRIVATE "LINKER:--exclude-libs,ALL")
endif()

# Bundle the two precompiled SPIR-V modules so games need no shader directory.
foreach(stage vert frag)
    set(shader "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${stage}.spv")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${shader}")
    file(READ "${shader}" bytes HEX)
    # SPIR-V consists of little-endian 32-bit words.
    string(REGEX REPLACE "(..)(..)(..)(..)" "0x\\4\\3\\2\\1," ${stage}_words "${bytes}")
endforeach()
configure_file(cmake/shaders.hpp.in generated/shaders.hpp @ONLY)
target_include_directories(CheeseEngine PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()
if(BUILD_TESTING)
    add_executable(CheeseApiTests tests/api.cpp)
    target_link_libraries(CheeseApiTests PRIVATE Cheese::CheeseEngine)
    foreach(case primitives lifetime validation forces contacts floor_first circle_first capacity bounce)
        add_test(NAME API.${case} COMMAND CheeseApiTests ${case})
    endforeach()
endif()
if(BUILD_THREE_COINS)
    add_executable(ThreeCoins examples/ThreeCoins/main.cpp)
    target_link_libraries(ThreeCoins PRIVATE Cheese::CheeseEngine)
    set_target_properties(ThreeCoins PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()
if(BUILD_SLIDING_CUBE)
    add_subdirectory(examples/SlidingCube)
endif()
if(BUILD_TRIANGLE_JUMP)
    add_subdirectory(examples/TriangleJump)
endif()

add_subdirectory(examples/CloudHopper)

install(
    TARGETS CheeseEngine
    EXPORT CheeseEngineTargets
    RUNTIME DESTINATION bin
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
)

install(
    DIRECTORY include/
    DESTINATION include
)

install(
    EXPORT CheeseEngineTargets
    FILE CheeseEngineConfig.cmake
    NAMESPACE Cheese::
    DESTINATION lib/cmake/CheeseEngine
)

set(CPACK_PACKAGE_NAME "CheeseEngine")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})

set(CPACK_PACKAGE_CONTACT "Cheese Engine Team <dalepa@edu.hse.ru>")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Cheese Engine Team <dalepa@edu.hse.ru>")

if(WIN32)
    set(CPACK_GENERATOR NSIS)
else()
    set(CPACK_GENERATOR DEB)
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "libvulkan1")
endif()

include(CPack)

endif()


if(BUILD_DOCS)

find_package(Doxygen REQUIRED)

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile
    ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile
    @ONLY
)

add_custom_target(docs
    COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    COMMENT "Generating documentation"
    VERBATIM
)

endif()
