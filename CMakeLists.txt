cmake_minimum_required(VERSION 3.25)

project(
	TotallySkyrimChaos
	VERSION 0.6.10
	LANGUAGES CXX
)

if(PROJECT_SOURCE_DIR STREQUAL PROJECT_BINARY_DIR)
	message(FATAL_ERROR "In-source builds are not allowed.")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

# Optional: MO2 mod folder the finished plugin is copied into after every build,
# e.g. -DTSC_DEPLOY_DIR="C:/Modding/MO2/mods/Totally Skyrim Chaos"
set(TSC_DEPLOY_DIR "" CACHE PATH "Mod folder (e.g. inside MO2/mods) the plugin is deployed to after each build")

# ---------------------------------------------------------------------------
# CommonLibSSE-NG (git submodule). Only the Anniversary-Edition layout is built:
# it covers 1.6.x and 1.7.x (incl. 1.7.104 with Address Library format 5).
# ---------------------------------------------------------------------------
set(ENABLE_SKYRIM_SE OFF CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_AE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_VR OFF CACHE BOOL "" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(lib/commonlibsse-ng EXCLUDE_FROM_ALL SYSTEM)
include(lib/commonlibsse-ng/cmake/CommonLibSSE.cmake)

find_package(imgui CONFIG REQUIRED)
find_package(minhook CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

file(GLOB_RECURSE PLUGIN_SOURCES CONFIGURE_DEPENDS
	"${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
	"${CMAKE_CURRENT_SOURCE_DIR}/src/*.h"
)

add_commonlibsse_plugin(
	${PROJECT_NAME}
	NAME "TotallySkyrimChaos"
	AUTHOR "TotallySkyrimChaos"
	USE_ADDRESS_LIBRARY
	SOURCES ${PLUGIN_SOURCES}
)

target_include_directories(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_precompile_headers(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/PCH.h")

target_compile_definitions(
	${PROJECT_NAME}
	PRIVATE
	NOMINMAX
	WIN32_LEAN_AND_MEAN
	TSC_VERSION="${PROJECT_VERSION}"
)

target_compile_options(
	${PROJECT_NAME}
	PRIVATE
	/utf-8
	/W4
	/permissive-
	/Zc:__cplusplus
	/MP
	/Zi
	/wd4100 # unreferenced formal parameter
	/wd4201 # nameless struct/union (DirectX headers)
)

target_link_options(
	${PROJECT_NAME}
	PRIVATE
	/DEBUG:FULL
	/OPT:REF
	/OPT:ICF
)

set_property(TARGET ${PROJECT_NAME} PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

target_link_libraries(
	${PROJECT_NAME}
	PRIVATE
	imgui::imgui
	minhook::minhook
	nlohmann_json::nlohmann_json
	d3d11.lib
	dxgi.lib
	winhttp.lib # Twitch chat (TLS WebSocket) and login
	crypt32.lib # DPAPI: Twitch login is stored encrypted for the Windows user
	dbghelp.lib # crash report: function names from TotallySkyrimChaos.pdb
)

# ---------------------------------------------------------------------------
# After each build: assemble an MO2-ready mod folder in build/mod, a zip in dist/
# and (optionally) copy everything into TSC_DEPLOY_DIR.
# Runs every time (not only when the DLL relinks), so a rebuilt config tool is packed too.
# The config tool (tools/ConfigTool, C#) is built by build.ps1 into build/tool before this.
# ---------------------------------------------------------------------------
add_custom_target(
	${PROJECT_NAME}_package ALL
	COMMAND
		${CMAKE_COMMAND}
		"-DDLL=$<TARGET_FILE:${PROJECT_NAME}>"
		"-DPDB=$<TARGET_PDB_FILE:${PROJECT_NAME}>"
		"-DTOOL=${CMAKE_BINARY_DIR}/tool/TotallySkyrimChaos-Konfig.exe"
		"-DDATA_DIR=${CMAKE_CURRENT_SOURCE_DIR}/data"
		"-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
		"-DMOD_DIR=${CMAKE_BINARY_DIR}/mod"
		"-DDIST_DIR=${CMAKE_CURRENT_SOURCE_DIR}/dist"
		"-DDEPLOY_DIR=${TSC_DEPLOY_DIR}"
		"-DVERSION=${PROJECT_VERSION}"
		-P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Deploy.cmake"
	VERBATIM
)
add_dependencies(${PROJECT_NAME}_package ${PROJECT_NAME})

# Standalone tests for chat voting and the OBS file. No running game or Twitch connection required.
add_executable(TSCVotingTests EXCLUDE_FROM_ALL tests/VotingTests.cpp src/Twitch/VoteBox.cpp src/StreamOverlay.cpp)
target_include_directories(TSCVotingTests PRIVATE src)
target_compile_options(TSCVotingTests PRIVATE /utf-8 /W4 /permissive-)
target_link_libraries(TSCVotingTests PRIVATE nlohmann_json::nlohmann_json)

# Exercise the Windows exception filter in a standalone process with a synthetic record.
find_package(spdlog CONFIG REQUIRED)
add_executable(TSCCrashLogTests EXCLUDE_FROM_ALL tests/CrashLogTests.cpp src/CrashLog.cpp)
target_include_directories(TSCCrashLogTests PRIVATE src)
target_compile_definitions(TSCCrashLogTests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(TSCCrashLogTests PRIVATE /utf-8 /W4 /permissive-)
target_link_libraries(TSCCrashLogTests PRIVATE spdlog::spdlog dbghelp.lib)
