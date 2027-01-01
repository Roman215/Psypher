# Builds the engine-agnostic core as a static library and runs its tests with CTest.
cmake_minimum_required(VERSION 3.25)
project(PsypherTests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(CATCH2_DIR "${REPO_ROOT}/ThirdParty/Catch2")

# The core is compiled as Unreal compiles it: what that refuses is found here.
set(PSYPHER_EXPORTS_API ON)

option(PSYPHER_CHECK_ADDRESSES "Stop at the first access to memory that is not there" OFF)
if(PSYPHER_CHECK_ADDRESSES AND MSVC)
	add_compile_options(/fsanitize=address /Zi)
	# The library marks an empty optional's memory as no one's, and the mark stays on stack places the optimizer shares
	# with other values.
	add_compile_definitions(_DISABLE_OPTIONAL_ANNOTATION)
	add_link_options(/DEBUG /INCREMENTAL:NO)
elseif(PSYPHER_CHECK_ADDRESSES)
	add_compile_options(-fsanitize=address -fno-omit-frame-pointer)
	add_link_options(-fsanitize=address)
endif()

include("${REPO_ROOT}/Source/PsypherCore/PsypherCore.cmake")

add_library(Catch2 STATIC "${CATCH2_DIR}/catch_amalgamated.cpp")
target_include_directories(Catch2 SYSTEM PUBLIC "${CATCH2_DIR}")
target_compile_options(Catch2 PRIVATE ${PSYPHER_LANGUAGE_OPTIONS})
target_compile_definitions(Catch2 PRIVATE ${PSYPHER_LANGUAGE_DEFINITIONS})

file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/PsypherCore/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/Support/*.cpp")
add_executable(PsypherCoreTests ${TEST_SOURCES})
target_include_directories(PsypherCoreTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(PsypherCoreTests PRIVATE PsypherCore Catch2)
target_compile_options(PsypherCoreTests PRIVATE ${PSYPHER_WARNINGS})
target_compile_definitions(PsypherCoreTests PRIVATE PSYPHER_GAMES_DIR="${REPO_ROOT}/Games")
# Nearly every test includes this header, a third of what a test takes to compile: it is prepared once for all of them.
target_precompile_headers(PsypherCoreTests PRIVATE <catch_amalgamated.hpp>)
if(PSYPHER_CHECK_ADDRESSES AND MSVC)
	# The checker's library stands beside the compiler, where the tests would not find it.
	get_filename_component(COMPILER_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
	add_custom_command(TARGET PsypherCoreTests POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_if_different
		"${COMPILER_DIR}/clang_rt.asan_dynamic-x86_64.dll" "$<TARGET_FILE_DIR:PsypherCoreTests>")
endif()

enable_testing()
include("${CATCH2_DIR}/Catch.cmake")
catch_discover_tests(PsypherCoreTests DISCOVERY_MODE PRE_TEST)
