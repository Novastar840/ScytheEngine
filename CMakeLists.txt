cmake_minimum_required(VERSION 3.20)
project(ScytheEngine LANGUAGES CXX C)

set(CMAKE_POLICY_DEFAULT_CMP0175 OLD)

# First configure in a build dir = verbose; every later reconfigure = quiet.
if(EXISTS "${CMAKE_BINARY_DIR}/.scythe_configured_once")
    set(SCYTHE_VERBOSE_CONFIGURE OFF)
else()
    set(SCYTHE_VERBOSE_CONFIGURE ON)
endif()

# Info-tier [SHT] chatter (vcpkg ladder, LLVM resolution): first configure only.
# Discovery-tier messages (reflected count, orphan removals) stay plain
# message(STATUS) so they always print, in the normal neutral colour.
function(sht_info msg)
    set(_always FALSE)
    if(ARGC GREATER 1 AND ARGV1)
        set(_always TRUE)
    endif()
    if(SCYTHE_VERBOSE_CONFIGURE OR _always)
        message(STATUS "${msg}")
    endif()
endfunction()

# Replace MSVC's default /W3 with /W4 to avoid D9025 warnings
if(MSVC)
    string(REPLACE "/W3" "/W4" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    string(REPLACE "/W3" "/W4" CMAKE_C_FLAGS "${CMAKE_C_FLAGS}")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_SUPPRESS_DEVELOPER_WARNINGS ON CACHE BOOL "" FORCE)
set(CMAKE_WARN_DEPRECATED OFF CACHE BOOL "" FORCE)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
include_directories(${CMAKE_BINARY_DIR}/generated)

add_subdirectory(src/Tools/HeaderTool)

file(GLOB_RECURSE ENGINE_SOURCES
        CONFIGURE_DEPENDS
        "src/Scythe/*.cpp"
        "src/Scythe/*.h"
)

add_executable(EngineApp ${ENGINE_SOURCES})

set(ENGINE_PCH "src/Scythe/ScytheEnginePCH.h")

# Pick up any existing generated files (first-configure may have none;
# after build + reconfigure they appear on disk).
file(GLOB SCYTHE_GEN_CPP_FILES CONFIGURE_DEPENDS "${CMAKE_BINARY_DIR}/generated/*.gen.cpp")
file(GLOB SCYTHE_GEN_H_FILES   CONFIGURE_DEPENDS "${CMAKE_BINARY_DIR}/generated/*.generated.h")

target_sources(EngineApp PRIVATE ${ENGINE_PCH} ${SCYTHE_GENERATED_CPP} ${SCYTHE_GENERATED_HEADERS} ${SCYTHE_GEN_CPP_FILES} ${SCYTHE_GEN_H_FILES})
target_precompile_headers(EngineApp PRIVATE ${ENGINE_PCH})
set_source_files_properties(${SCYTHE_GENERATED_CPP} ${SCYTHE_GENERATED_HEADERS} ${SCYTHE_GEN_CPP_FILES} ${SCYTHE_GEN_H_FILES} PROPERTIES GENERATED TRUE)

target_compile_definitions(EngineApp PRIVATE _SILENCE_STDEXT_ARR_ITERS_DEPRECATION_WARNING)

# Disable RTTI consistently across all compilers
if(MSVC)
    target_compile_options(EngineApp PRIVATE /GR-)
else()
    target_compile_options(EngineApp PRIVATE -fno-rtti)
endif()

if(NOT SCYTHE_VERBOSE_CONFIGURE)
    set(CMAKE_MESSAGE_LOG_LEVEL NOTICE)
endif()

include(FetchContent)

FetchContent_Declare(
        glfw 
        GIT_REPOSITORY https://github.com/glfw/glfw.git 
        GIT_TAG 3.3.8)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
        glm
        GIT_REPOSITORY	https://github.com/g-truc/glm.git
        GIT_TAG 	0af55ccecd98d4e5a8d1fad7de25ba429d60e863 #refs/tags/1.0.1
)

FetchContent_Declare(
        assimp
        GIT_REPOSITORY https://github.com/assimp/assimp.git
        GIT_TAG        v5.4.3 # Pin to a specific stable version!
)
set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE) # Static linking is usually better for custom engines

FetchContent_MakeAvailable(glfw glm assimp)

FetchContent_Declare(spdlog GIT_REPOSITORY https://github.com/gabime/spdlog.git GIT_TAG v1.17.0)
FetchContent_MakeAvailable(spdlog)

add_library(glad STATIC vendor/glad/src/gl.c)
target_include_directories(glad PUBLIC vendor/glad/include)

target_include_directories(EngineApp PUBLIC 
        vendor/stb/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Scythe
        ${glm_SOURCE_DIR}
)

target_link_libraries(EngineApp PRIVATE glfw glad spdlog::spdlog glm::glm assimp)

# Copy assets folder to the executable directory on every build
add_custom_target(CopyAssets ALL
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:EngineApp>/assets"
        COMMENT "Copying assets to build directory"
)
add_dependencies(EngineApp CopyAssets HeaderToolTrigger)

# ==========================================
# CATCH2 UNIT TESTING SETUP
# ==========================================
enable_testing()

# Fetch Catch2 v3
FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        v3.5.2 
)
FetchContent_MakeAvailable(Catch2)

file(GLOB_RECURSE ENGINE_TEST_SOURCES CONFIGURE_DEPENDS "src/Scythe/*.cpp")
list(FILTER ENGINE_TEST_SOURCES EXCLUDE REGEX ".*Main\\.cpp$")
file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS "tests/*.cpp")

add_executable(ScytheTests ${TEST_SOURCES} ${ENGINE_TEST_SOURCES})
target_precompile_headers(ScytheTests PRIVATE src/Scythe/ScytheEnginePCH.h)

target_include_directories(ScytheTests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Scythe
        vendor/stb/include
)

target_link_libraries(ScytheTests PRIVATE
        Catch2::Catch2WithMain
        glm::glm
        spdlog::spdlog
        glad
        glfw
        assimp
)

target_compile_definitions(ScytheTests PRIVATE _SILENCE_STDEXT_ARR_ITERS_DEPRECATION_WARNING)
if(MSVC)
    target_compile_options(ScytheTests PRIVATE /GR-)
else()
    target_compile_options(ScytheTests PRIVATE -fno-rtti)
endif()

list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(CTest)
include(Catch)
catch_discover_tests(ScytheTests)

file(TOUCH "${CMAKE_BINARY_DIR}/.scythe_configured_once")