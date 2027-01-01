# The engine-agnostic core as a static library, for the builds outside Unreal: the tests and the SDL frontend.
# Defines the PsypherCore target and, for the including project's own targets, PSYPHER_LANGUAGE_OPTIONS,
# PSYPHER_LANGUAGE_DEFINITIONS and PSYPHER_WARNINGS.

set(PSYPHER_CORE_DIR "${CMAKE_CURRENT_LIST_DIR}")

# The same constraints as Unreal's build: no exceptions, no RTTI, and warnings are errors. Floating point is never
# contracted into fused multiply-adds, which the simulation's arithmetic must not have (MSVC contracts nothing unless
# asked).
if(MSVC)
	# CMake adds /EHsc by default; drop it rather than overriding it per target.
	string(REGEX REPLACE "/EH[a-z]+" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
	set(PSYPHER_LANGUAGE_OPTIONS /EHs-c- /GR- /utf-8 /permissive-)
	set(PSYPHER_LANGUAGE_DEFINITIONS _HAS_EXCEPTIONS=0)
	set(PSYPHER_WARNINGS /W4 /WX)
	# Visual Studio's own generator compiles a target's files one after another unless it is asked to share them out.
	if(CMAKE_GENERATOR MATCHES "Visual Studio")
		add_compile_options(/MP)
	endif()
else()
	set(PSYPHER_LANGUAGE_OPTIONS -fno-exceptions -fno-rtti -ffp-contract=off)
	set(PSYPHER_LANGUAGE_DEFINITIONS "")
	# A field an aggregate's braces leave out has its default, which is what is meant.
	set(PSYPHER_WARNINGS -Wall -Wextra -Wpedantic -Wno-missing-field-initializers -Werror)
endif()

# Unreal's build exports the core's API from its module. So does this one when it is asked to and the compiler is Unreal's, which refuses
# some of what it takes in a class that is not exported.
option(PSYPHER_EXPORTS_API "Compile the core as Unreal does, its API exported" OFF)

file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS "${PSYPHER_CORE_DIR}/Private/*.cpp")
# Unreal compiles a module's sources into one folder and refuses two of the same name.
set(CORE_NAMES "")
foreach(CORE_SOURCE IN LISTS CORE_SOURCES)
	get_filename_component(CORE_NAME "${CORE_SOURCE}" NAME)
	if(CORE_NAME IN_LIST CORE_NAMES)
		message(FATAL_ERROR "Two sources of the core are named ${CORE_NAME}; Unreal's build refuses that.")
	endif()
	list(APPEND CORE_NAMES "${CORE_NAME}")
endforeach()
add_library(PsypherCore STATIC ${CORE_SOURCES})
# As in Unreal's build, the module's own sources also see its private headers.
target_include_directories(PsypherCore PUBLIC "${PSYPHER_CORE_DIR}/Public" PRIVATE "${PSYPHER_CORE_DIR}/Private")
target_compile_options(PsypherCore PUBLIC ${PSYPHER_LANGUAGE_OPTIONS} PRIVATE ${PSYPHER_WARNINGS})
target_compile_definitions(PsypherCore PUBLIC ${PSYPHER_LANGUAGE_DEFINITIONS} INTERFACE PSYPHERCORE_API=)
if(PSYPHER_EXPORTS_API AND MSVC)
	target_compile_definitions(PsypherCore PRIVATE "PSYPHERCORE_API=__declspec(dllexport)")
	target_compile_options(PsypherCore PRIVATE /wd4251 /wd4275)
else()
	target_compile_definitions(PsypherCore PRIVATE PSYPHERCORE_API=)
endif()

# RetroAchievements' own library, in C as its makers give it, which the game calls from one thread alone.
enable_language(C)
set(RCHEEVOS_DIR "${PSYPHER_CORE_DIR}/../ThirdParty/Rcheevos")
file(GLOB_RECURSE RCHEEVOS_SOURCES CONFIGURE_DEPENDS "${RCHEEVOS_DIR}/src/*.c")
add_library(Rcheevos STATIC ${RCHEEVOS_SOURCES})
target_include_directories(Rcheevos SYSTEM PUBLIC "${RCHEEVOS_DIR}/include")
target_include_directories(Rcheevos PRIVATE "${RCHEEVOS_DIR}/src")
target_compile_definitions(Rcheevos PUBLIC RC_STATIC PRIVATE RC_NO_THREADS)
target_link_libraries(PsypherCore PRIVATE Rcheevos)
