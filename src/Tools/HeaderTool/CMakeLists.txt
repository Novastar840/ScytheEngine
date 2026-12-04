cmake_minimum_required(VERSION 3.21)
project(ScytheHeaderTool LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ============================================================================
# Dependency bootstrap ladder (design doc §8.4 / §12)
#   0. Manual override (-DSCYTHE_LLVM_ROOT / LLVM_DIR+Clang_DIR) → skip vcpkg
#   1. vcpkg present?                   else error + clone/bootstrap hints
#   2. vcpkg bootstrapped?              else error + bootstrap command hint
#   3. llvm installed (triplet)?        else error + `vcpkg install` command
#   4. [clang] feature libs exist?      else error + reinstall with feature hint
#   5. Wire prefix path, find_package(LLVM/Clang), version-pin warn
# This block never installs anything — only detects and instructs.
# ============================================================================

set(SCYTHE_LLVM_ROOT "" CACHE PATH "Manual override: prefix of an LLVM dev install (skips all vcpkg checks)")
set(SCYTHE_VCPKG_ROOT "" CACHE PATH "Root of an existing vcpkg checkout (auto-detected if empty)")
set(SCYTHE_VCPKG_TRIPLET "" CACHE STRING "vcpkg triplet to look in (auto-detected if empty)")
set(SCYTHE_LLVM_EXPECTED_VERSION "" CACHE STRING "Optional exact LLVM version pin; warns on mismatch")

function(scythe_fatal)
    string(JOIN "" _scythe_msg ${ARGN})
    message(FATAL_ERROR "\n[ScytheHeaderTool] ${_scythe_msg}\n")
endfunction()

# --- Step 0: manual escape hatches ------------------------------------------
set(SCYTHE_SKIP_VCPKG OFF)
if(SCYTHE_LLVM_ROOT)
    list(APPEND CMAKE_PREFIX_PATH "${SCYTHE_LLVM_ROOT}")
    sht_info("[SHT] Manual LLVM root: ${SCYTHE_LLVM_ROOT} (vcpkg checks skipped)")
    set(SCYTHE_SKIP_VCPKG ON)
elseif(DEFINED LLVM_DIR AND DEFINED Clang_DIR)
    sht_info("[SHT] LLVM_DIR/Clang_DIR supplied manually (vcpkg checks skipped)")
    set(SCYTHE_SKIP_VCPKG ON)
endif()

if(NOT SCYTHE_SKIP_VCPKG)
    # --- Step 1: locate vcpkg --------------------------------------------------
    set(SCYTHE_VCPKG_ROOT_EXPLICIT OFF)
    if(SCYTHE_VCPKG_ROOT)
        set(SCYTHE_VCPKG_ROOT_EXPLICIT ON)          # user passed -DSCYTHE_VCPKG_ROOT
    endif()

    # Filter out VS's private vcpkg under VC\vcpkg.
    # VS's bundled copy lives under Program Files and gets reset/relocated by
    # VS updates, so anything installed into it (like our LLVM build)
    # can silently vanish. We only ever want a user-managed, standalone vcpkg.
    function(scythe_vs_bundled root outvar)
        if(root MATCHES "Microsoft Visual Studio")
            set(${outvar} ON PARENT_SCOPE)
        else()
            set(${outvar} OFF PARENT_SCOPE)
        endif()
    endfunction()


    set(_via "none")   # filled by first detection branch that succeeds

    # 1a. Active vcpkg toolchain (authoritative for this build)
    if(DEFINED VCPKG_TOOLCHAIN)
        if(NOT SCYTHE_VCPKG_ROOT AND CMAKE_TOOLCHAIN_FILE)
            get_filename_component(_p "${CMAKE_TOOLCHAIN_FILE}" DIRECTORY)
            get_filename_component(_p "${_p}/../.." ABSOLUTE)
            set(SCYTHE_VCPKG_ROOT "${_p}")
        endif()
        scythe_vs_bundled("${SCYTHE_VCPKG_ROOT}" _vs)
        if(_vs AND NOT SCYTHE_VCPKG_ROOT_EXPLICIT)
            scythe_fatal(
                "This configure runs with Visual Studio's BUNDLED vcpkg toolchain:\n"
                "    ${CMAKE_TOOLCHAIN_FILE}\n"
                "Installing LLVM there is fragile (Program Files; VS updates reset it).\n"
                "Reconfigure using your standalone vcpkg instead:\n"
                "    -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake\n"
                "or drop the toolchain entirely - this ladder finds C:/vcpkg on its own.\n"
                "Also check for a CMAKE_TOOLCHAIN_FILE environment variable or a\n"
                "CMakePresets.json injecting the VS toolchain behind your back.")
        endif()
        set(SCYTHE_VCPKG_DETECTED ON)
        set(_via "active toolchain")
    endif()

    # 1b. VCPKG_ROOT env - also rejects VS-bundled and missing toolchain
    if(NOT SCYTHE_VCPKG_DETECTED AND DEFINED ENV{VCPKG_ROOT})
        scythe_vs_bundled("$ENV{VCPKG_ROOT}" _vs)
        if(NOT _vs AND EXISTS "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake")
            set(SCYTHE_VCPKG_DETECTED ON)
            set(SCYTHE_VCPKG_ROOT "$ENV{VCPKG_ROOT}")
            set(_via "VCPKG_ROOT env")
        else()
            sht_info("[SHT] Ignoring VCPKG_ROOT env '$ENV{VCPKG_ROOT}' (VS-bundled or invalid)")
        endif()
    endif()

    # 1c. Well-known standalone locations (skipped only if already detected)
    if(NOT SCYTHE_VCPKG_DETECTED)
        set(_candidates
            "C:/vcpkg" "D:/vcpkg"
            "$ENV{USERPROFILE}/vcpkg" "$ENV{HOME}/vcpkg"
            "/opt/vcpkg" "/usr/local/vcpkg"
            "${CMAKE_CURRENT_SOURCE_DIR}/vcpkg")
        foreach(_c IN LISTS _candidates)
            if(_c AND (EXISTS "${_c}/scripts/buildsystems/vcpkg.cmake"
                    OR EXISTS "${_c}/vcpkg.exe"
                    OR EXISTS "${_c}/vcpkg"))
                set(SCYTHE_VCPKG_DETECTED ON)
                set(SCYTHE_VCPKG_ROOT "${_c}")
                set(_via "candidate path")
                break()
            endif()
        endforeach()
    endif()

    # 1d. PATH search - VS-bundled result rejected
    if(NOT SCYTHE_VCPKG_DETECTED)
        find_program(SCYTHE_VCPKG_EXE NAMES vcpkg vcpkg.exe NO_CACHE)
        if(SCYTHE_VCPKG_EXE)
            get_filename_component(_r "${SCYTHE_VCPKG_EXE}" DIRECTORY)
            scythe_vs_bundled("${_r}" _vs)
            if(NOT _vs AND EXISTS "${_r}/scripts/buildsystems/vcpkg.cmake")
                set(SCYTHE_VCPKG_DETECTED ON)
                set(SCYTHE_VCPKG_ROOT "${_r}")
                set(_via "PATH search")
            endif()
        endif()
    endif()

    sht_info("[SHT] vcpkg detected at: ${SCYTHE_VCPKG_ROOT} (via ${_via})")

    # --- Step 2: bootstrapped? --------------------------------------------------
    if(WIN32 AND NOT EXISTS "${SCYTHE_VCPKG_ROOT}/vcpkg.exe")
        scythe_fatal(
                "vcpkg checkout found at ${SCYTHE_VCPKG_ROOT} but it is not bootstrapped.\n"
                "Run:  \"${SCYTHE_VCPKG_ROOT}/bootstrap-vcpkg.bat\"   (Linux/macOS: ./bootstrap-vcpkg.sh)\n"
                "Then reconfigure.")
    elseif(NOT WIN32 AND NOT EXISTS "${SCYTHE_VCPKG_ROOT}/vcpkg")
        scythe_fatal(
                "vcpkg checkout found at ${SCYTHE_VCPKG_ROOT} but it is not bootstrapped.\n"
                "Run:  ${SCYTHE_VCPKG_ROOT}/bootstrap-vcpkg.sh\n"
                "Then reconfigure.")
    endif()

    # --- Triplet resolution ------------------------------------------------------
    if(NOT SCYTHE_VCPKG_TRIPLET)
        if(DEFINED VCPKG_TARGET_TRIPLET)
            set(SCYTHE_VCPKG_TRIPLET "${VCPKG_TARGET_TRIPLET}")
        elseif(WIN32)
            set(SCYTHE_VCPKG_TRIPLET "x64-windows")
        elseif(APPLE)
            if(CMAKE_HOST_SYSTEM_PROCESSOR STREQUAL "arm64")
                set(SCYTHE_VCPKG_TRIPLET "arm64-osx")
            else()
                set(SCYTHE_VCPKG_TRIPLET "x64-osx")
            endif()
        else()
            set(SCYTHE_VCPKG_TRIPLET "x64-linux")
        endif()
    endif()
    set(_vcpkg_prefix "${SCYTHE_VCPKG_ROOT}/installed/${SCYTHE_VCPKG_TRIPLET}")

    # --- Step 3: llvm package installed for this triplet? ------------------------
    if(NOT EXISTS "${_vcpkg_prefix}/share/llvm/copyright"
            AND NOT EXISTS "${_vcpkg_prefix}/lib/cmake/llvm/LLVMConfig.cmake"
            AND NOT EXISTS "${_vcpkg_prefix}/share/llvm/LLVMConfig.cmake")
        scythe_fatal(
                "vcpkg is installed, but llvm is NOT installed for triplet '${SCYTHE_VCPKG_TRIPLET}'.\n"
                "Missing marker: ${_vcpkg_prefix}/share/llvm/copyright\n"
                "\n"
                "Install it (one-time, heavy - builds LLVM from source):\n"
                "    \"${SCYTHE_VCPKG_ROOT}/vcpkg\" install \"llvm[clang]:${SCYTHE_VCPKG_TRIPLET}\"\n"
                "\n"
                "Budget ~1-3 h compile time and 30-60 GB of disk.\n"
                "After install, reclaim buildtrees (~20-40 GB):\n"
                "    \"${SCYTHE_VCPKG_ROOT}/vcpkg\" cleanup\n"
                "\n"
                "Then re-run this configure.")
    endif()

    # --- Step 4: clang LibTooling feature present? -------------------------------
    file(GLOB _tooling_lib "${_vcpkg_prefix}/lib/clangTooling*" )
    file(GLOB _tooling_lib2 "${_vcpkg_prefix}/lib/libclangTooling*")
    if(NOT _tooling_lib AND NOT _tooling_lib2)
        scythe_fatal(
                "llvm is installed for '${SCYTHE_VCPKG_TRIPLET}' but WITHOUT the clang feature\n"
                "(no clangTooling library under ${_vcpkg_prefix}/lib).\n"
                "Reinstall with the feature:\n"
                "    \"${SCYTHE_VCPKG_ROOT}/vcpkg\" install \"llvm[clang]:${SCYTHE_VCPKG_TRIPLET}\"")
    endif()

    # --- Step 5: make the installed tree discoverable ----------------------------
    list(APPEND CMAKE_PREFIX_PATH "${_vcpkg_prefix}")
    if(NOT DEFINED VCPKG_TOOLCHAIN)
        message(WARNING
                "[SHT] vcpkg packages found, but the vcpkg toolchain file is NOT active for this configure.\n"
                "Proceeding via CMAKE_PREFIX_PATH only. For full ABI/CRT consistency prefer:\n"
                "  -DCMAKE_TOOLCHAIN_FILE=${SCYTHE_VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake")
    endif()
endif() # NOT SCYTHE_SKIP_VCPKG

find_package(LLVM REQUIRED CONFIG)
find_package(Clang REQUIRED CONFIG)
sht_info("[SHT] LLVM ${LLVM_PACKAGE_VERSION} resolved via ${LLVM_DIR}")

if(SCYTHE_LLVM_EXPECTED_VERSION AND NOT LLVM_PACKAGE_VERSION VERSION_EQUAL SCYTHE_LLVM_EXPECTED_VERSION)
    message(WARNING
            "[SHT] LLVM ${LLVM_PACKAGE_VERSION} != pinned ${SCYTHE_LLVM_EXPECTED_VERSION}.\n"
            "AST API drift is possible; test before adopting a new LLVM release.")
endif()

file(GLOB_RECURSE HEADER_TOOL_SRC CONFIGURE_DEPENDS "src/*.cpp" "src/*.h" "tests/Fixtures/SampleComponent.h")
add_executable(ScytheHeaderTool ${HEADER_TOOL_SRC})

target_include_directories(ScytheHeaderTool PRIVATE ${LLVM_INCLUDE_DIRS} ${CLANG_INCLUDE_DIRS})
target_compile_definitions(ScytheHeaderTool PRIVATE ${LLVM_DEFINITIONS} __SCYTHE_HEADER_TOOL__)
target_compile_options(ScytheHeaderTool PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/bigobj>)
target_compile_options(ScytheHeaderTool PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W0>)

target_link_libraries(ScytheHeaderTool PRIVATE
        clangTooling
        clangASTMatchers
        clangFrontend
        clangSerialization
        clangBasic
)
set(_scytheHeaderToolPCH "src/ScytheHeaderToolPCH.h")
target_precompile_headers(ScytheHeaderTool PRIVATE ${_scytheHeaderToolPCH})

# Copies necessary dlls next to the .exe
if(WIN32 AND DEFINED _vcpkg_prefix)
    set(_sht_runtime_dlls zstd.dll z.dll)
    set(_sht_copied_dlls "")
    foreach(_dll IN LISTS _sht_runtime_dlls)
        if(EXISTS "${_vcpkg_prefix}/bin/${_dll}")
            # NOTE: OUTPUT may not contain generator expressions, hence the
            # plain path. It equals $<TARGET_FILE_DIR:ScytheHeaderTool> here
            # because no RUNTIME_OUTPUT_DIRECTORY is set for the target.
            set(_dest "${CMAKE_CURRENT_BINARY_DIR}/${_dll}")
            add_custom_command(
                    OUTPUT  "${_dest}"
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${_vcpkg_prefix}/bin/${_dll}" "${_dest}"
                    DEPENDS "${_vcpkg_prefix}/bin/${_dll}"
                    COMMENT "Copying runtime DLL ${_dll} next to ScytheHeaderTool.exe")
            list(APPEND _sht_copied_dlls "${_dest}")
        endif()
    endforeach()
    if(_sht_copied_dlls)
        add_custom_target(ScytheHeaderToolRuntimeDLLs DEPENDS ${_sht_copied_dlls})
        add_dependencies(ScytheHeaderTool ScytheHeaderToolRuntimeDLLs)
    endif()
endif()

# --- Setup PCH command ---

file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/headerTool")
set(_flags_file "${CMAKE_BINARY_DIR}/headerTool/flags.txt")
add_custom_command(
        OUTPUT  "${_flags_file}"
        COMMAND ScytheHeaderTool --extract-flags "${_flags_file}"
        DEPENDS "${CMAKE_BINARY_DIR}/compile_commands.json" ScytheHeaderTool
        COMMENT "[SHT] Extracting parse flags"
        VERBATIM)

set(_engine_pch "${CMAKE_BINARY_DIR}/headerTool/SHT.pch")
add_custom_command(
        OUTPUT  "${_engine_pch}"
        COMMAND ScytheHeaderTool --build-pch "${_engine_pch}"
        "${CMAKE_SOURCE_DIR}/src/Scythe/ScytheEnginePCH.h"
        DEPENDS
        "${CMAKE_SOURCE_DIR}/src/Scythe/ScytheEnginePCH.h"
        "${CMAKE_SOURCE_DIR}/src/Scythe/Reflection/ReflectionMacros.h"
        ${_flags_file}
        COMMENT "[SHT] Generated PCH at ${_engine_pch}"
        VERBATIM)
add_custom_target(PCHBuildCommand DEPENDS "${_engine_pch}")

# --- Header tool file discovery, custom command setup and trigger ---
set(HEADER_TOOL_SCAN_DIRS
        "${CMAKE_SOURCE_DIR}/src/Scythe"
        "${CMAKE_SOURCE_DIR}/src/Tools/HeaderTool/tests/Fixtures"
        CACHE STRING "Directories scanned for reflected headers")

set(_candidate_headers "")
foreach(_dir IN LISTS HEADER_TOOL_SCAN_DIRS)
    file(GLOB_RECURSE _dir_headers CONFIGURE_DEPENDS "${_dir}/*.h" "${_dir}/*.hpp")
    list(APPEND _candidate_headers ${_dir_headers})
endforeach()
list(REMOVE_DUPLICATES _candidate_headers)
list(FILTER _candidate_headers EXCLUDE REGEX "Core/Reflection\\.h$") # temporary, this is the old reflection system
list(FILTER _candidate_headers EXCLUDE REGEX "Reflection/ReflectionMacros\\.h$")
list(FILTER _candidate_headers EXCLUDE REGEX "ScytheEnginePCH\\.h$")
list(FILTER _candidate_headers EXCLUDE REGEX "HeaderTool/tests/Fixtures/.*")

set(_manifest   "${CMAKE_BINARY_DIR}/headerTool/marked_headers.cmake")
set(_candidates_file "${CMAKE_BINARY_DIR}/headerTool/candidates.cmake")

# Candidates list for the build-time scanner (rewritten each configure;
# changes here coincide with glob changes, which reconfigure anyway).
set(_list "set(SCYTHE_CANDIDATE_HEADERS\n")
foreach(_h IN LISTS _candidate_headers)
    string(APPEND _list "  \"${_h}\"\n")
endforeach()
string(APPEND _list ")\n")

set(_old_list "")
if(EXISTS "${_candidates_file}")
    file(READ "${_candidates_file}" _old_list)
endif()
if(NOT _old_list STREQUAL _list)
    file(WRITE "${_candidates_file}" "${_list}")
endif()

if(EXISTS "${_manifest}")
    include("${_manifest}") # defines SCYTHE_MARKED_HEADERS
else()
    set(SCYTHE_MARKED_HEADERS "")
endif()
set(_marked_headers "${SCYTHE_MARKED_HEADERS}")

add_custom_command(
        OUTPUT  "${_manifest}"
        COMMAND ${CMAKE_COMMAND}
        "-DCAND=${_candidates_file}" "-DOUT=${_manifest}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ScanMarkers.cmake"
        DEPENDS ${_candidate_headers}
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ScanMarkers.cmake"
        "${_candidates_file}"
        COMMENT "[SHT] scanning for reflection markers"
        VERBATIM)
add_custom_target(ScytheMarkerScan DEPENDS "${_manifest}")

# Reconfigure ONLY when the marked set actually changes (or first run).
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_manifest}")

# Prime dependencies. If any of these change, full redo of all generated files
set(_prime_deps 
        "${CMAKE_SOURCE_DIR}/src/Scythe/Reflection/ReflectionMacros.h"
        ${_flags_file}
        ScytheHeaderTool
        PCHBuildCommand
)

set(_gen_dir "${CMAKE_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${_gen_dir}")

set(_gen_outputs "")
set(_gen_cpps "")
set(_gen_headers "")
foreach(_header IN LISTS _marked_headers)
    get_filename_component(_stem "${_header}" NAME_WE)
    set(_gen_h   "${_gen_dir}/${_stem}.generated.h")
    set(_gen_cpp "${_gen_dir}/${_stem}.gen.cpp")
    add_custom_command(
            OUTPUT  "${_gen_h}" "${_gen_cpp}"
            COMMAND ScytheHeaderTool "${_header}" --emit "${_gen_dir}"
            DEPENDS "${_header}" ${_prime_deps}
            COMMENT "[SHT] Generated reflection for ${_header}"
            VERBATIM)
    list(APPEND _gen_outputs "${_gen_h}" "${_gen_cpp}")
    list(APPEND _gen_cpps    "${_gen_cpp}")
    list(APPEND _gen_headers "${_gen_h}")
endforeach()
add_custom_target(HeaderToolTrigger DEPENDS ${_gen_outputs} ScytheMarkerScan ScytheHeaderTool PCHBuildCommand)

set(SCYTHE_GENERATED_CPP     ${_gen_cpps}    PARENT_SCOPE)
set(SCYTHE_GENERATED_HEADERS ${_gen_headers} PARENT_SCOPE)

set(_marked_stems "")
foreach(_h IN LISTS _marked_headers)
    get_filename_component(_s "${_h}" NAME_WE)
    list(APPEND _marked_stems "${_s}")
endforeach()
file(GLOB _stale "${_gen_dir}/*.generated.h" "${_gen_dir}/*.gen.cpp")
foreach(_f IN LISTS _stale)
    get_filename_component(_s "${_f}" NAME_WE)
    if(NOT _s IN_LIST _marked_stems)
        #message(VERBOSE "[SHT] removing orphaned generated file: ${_f}")
        sht_info("[SHT] removing orphaned generated file: ${_f}" TRUE)
        file(REMOVE "${_f}")
    endif()
endforeach()

target_compile_definitions(ScytheHeaderTool PRIVATE
        "SCYTHE_COMPILE_COMMANDS=\"${CMAKE_BINARY_DIR}/compile_commands.json\""
        "SCYTHE_HEADER_TOOL_PCH=\"${_engine_pch}\""
        "SCYTHE_FLAGS_FILE=\"${_flags_file}\"")