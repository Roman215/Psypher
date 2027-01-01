# The SDL frontend: the game through SDL3's windows, input, audio and GPU API, beside the Unreal one, on the same
# engine-agnostic core.
cmake_minimum_required(VERSION 3.25)
project(PsypherSdl LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# The compiler's runtime goes into the program on Windows: nothing has to be installed for it, and its own library needs Windows 10.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# Symbols for every build: they turn a player's crash report into source lines.
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT ProgramDatabase)

set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
include("${REPO_ROOT}/Source/PsypherCore/PsypherCore.cmake")

set(SDLKIT_COMPILE_OPTIONS ${PSYPHER_LANGUAGE_OPTIONS} ${PSYPHER_WARNINGS})
set(SDLKIT_COMPILE_DEFINITIONS ${PSYPHER_LANGUAGE_DEFINITIONS})
set(SDLKIT_SHADER_FOLDERS "${REPO_ROOT}/Shaders/Private")
include("${CMAKE_CURRENT_SOURCE_DIR}/Kit/Kit.cmake")

file(GLOB_RECURSE FRONTEND_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Private/*.cpp")
list(REMOVE_ITEM FRONTEND_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/Private/Main.cpp")
add_library(PsypherSdlFrontend STATIC ${FRONTEND_SOURCES})
target_include_directories(PsypherSdlFrontend PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/Private")
target_link_libraries(PsypherSdlFrontend PUBLIC PsypherCore SdlKit)
target_compile_options(PsypherSdlFrontend PRIVATE ${PSYPHER_WARNINGS})

# The port's version, which every frontend shares.
set(PROJECT_SETTINGS "${REPO_ROOT}/Config/DefaultGame.ini")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROJECT_SETTINGS}")
file(STRINGS "${PROJECT_SETTINGS}" PSYPHER_VERSION REGEX "^ProjectVersion=")
string(REPLACE "ProjectVersion=" "" PSYPHER_VERSION "${PSYPHER_VERSION}")
target_compile_definitions(PsypherSdlFrontend PUBLIC PSYPHER_VERSION="${PSYPHER_VERSION}")

if(LINUX)
	# The window's icon: Windows and macOS have it from the program's file.
	sdlkit_file(PsypherSdlFrontend "${CMAKE_CURRENT_SOURCE_DIR}/Linux/Psypher.png" WindowIcon)
endif()

set(SHADERS "${CMAKE_CURRENT_SOURCE_DIR}/Shaders")
foreach(POSES "" POSES_2 POSES_4)
	sdlkit_shader(PsypherSdlFrontend "${SHADERS}/Sprite.hlsl" MainVS vs ${POSES})
	sdlkit_shader(PsypherSdlFrontend "${SHADERS}/Sprite.hlsl" MainVS vs ${POSES} SHARP)
endforeach()
sdlkit_shader(PsypherSdlFrontend "${SHADERS}/Mesh.hlsl" MainVS vs)
sdlkit_shader(PsypherSdlFrontend "${SHADERS}/Mesh.hlsl" MainVS vs SHARP)
sdlkit_shader(PsypherSdlFrontend "${SHADERS}/Mesh.hlsl" MainVS vs POINT_SIZE)
foreach(SHADER Sprite Mesh)
	sdlkit_shader(PsypherSdlFrontend "${SHADERS}/${SHADER}.hlsl" MainPS ps)
	sdlkit_shader(PsypherSdlFrontend "${SHADERS}/${SHADER}.hlsl" MainPS ps SHARP)
endforeach()
sdlkit_shader(PsypherSdlFrontend "${SHADERS}/Rectangle.hlsl" RectangleVS vs)
foreach(FILLING Fill Copy ToneCopy Show)
	sdlkit_shader(PsypherSdlFrontend "${SHADERS}/Rectangle.hlsl" ${FILLING}PS ps)
endforeach()

sdlkit_shader(PsypherSdlFrontend "${SHADERS}/TouchControl.hlsl" MainPS ps)

set(APPLE_FILES "${CMAKE_CURRENT_SOURCE_DIR}/Apple")

# The licenses of what is linked into the program.
set(NOTICES "Psypher includes SDL (https://www.libsdl.org) and rcheevos (https://github.com/RetroAchievements/rcheevos), under these licenses.\n")
foreach(LICENSE LICENSE.txt src/hidapi/LICENSE-bsd.txt src/video/yuv2rgb/LICENSE)
	file(READ "${SDL3_SOURCE_DIR}/${LICENSE}" LICENSE_TEXT)
	string(APPEND NOTICES "\n---- SDL: ${LICENSE}\n\n${LICENSE_TEXT}")
endforeach()
file(READ "${RCHEEVOS_DIR}/LICENSE" LICENSE_TEXT)
string(APPEND NOTICES "\n---- rcheevos: LICENSE\n\n${LICENSE_TEXT}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/NOTICES.txt" CONTENT "${NOTICES}" @ONLY)

set(PROGRAM_FILES "${CMAKE_CURRENT_SOURCE_DIR}/Private/Main.cpp")
if(WIN32)
	# Its icon.
	enable_language(RC)
	list(APPEND PROGRAM_FILES "${CMAKE_CURRENT_SOURCE_DIR}/Windows/Psypher.rc")
endif()
if(ANDROID)
	# The library its activity loads: SDL's name for it.
	add_library(PsypherSdl SHARED ${PROGRAM_FILES})
	set_target_properties(PsypherSdl PROPERTIES OUTPUT_NAME main)
else()
	add_executable(PsypherSdl ${PROGRAM_FILES})
endif()
target_link_libraries(PsypherSdl PRIVATE PsypherSdlFrontend)
target_compile_options(PsypherSdl PRIVATE $<$<COMPILE_LANGUAGE:CXX>:${PSYPHER_WARNINGS}>)
if(MSVC)
	# With symbols the linker keeps what nothing uses unless told, and names the builder's folders in the program.
	target_link_options(PsypherSdl PRIVATE /DEBUG /OPT:REF /OPT:ICF /INCREMENTAL:NO /PDBALTPATH:%_PDB%)
	# Windows' newer dialogs, whose buttons are as wide as their words.
	target_link_options(PsypherSdl PRIVATE
		"/MANIFESTDEPENDENCY:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'")
endif()
# A windowed program on Windows; an application bundle on macOS.
set_target_properties(PsypherSdl PROPERTIES
	WIN32_EXECUTABLE TRUE
	MACOSX_BUNDLE TRUE
	MACOSX_BUNDLE_BUNDLE_NAME "Psypher"
	MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.roman215.psypher"
	MACOSX_BUNDLE_SHORT_VERSION_STRING "${PSYPHER_VERSION}"
	MACOSX_BUNDLE_BUNDLE_VERSION "${PSYPHER_VERSION}"
	MACOSX_BUNDLE_INFO_PLIST "${APPLE_FILES}/Info-macOS.plist")
# The notices beside the program, or in its bundle's resources with its icon.
set(BESIDE "$<TARGET_FILE_DIR:PsypherSdl>")
set(BESIDE_FILES "${CMAKE_CURRENT_BINARY_DIR}/NOTICES.txt")
if(APPLE)
	set(BESIDE "$<TARGET_BUNDLE_CONTENT_DIR:PsypherSdl>/Resources")
	list(APPEND BESIDE_FILES "${APPLE_FILES}/Psypher.icns")
endif()
add_custom_command(TARGET PsypherSdl POST_BUILD VERBATIM
	COMMAND "${CMAKE_COMMAND}" -E make_directory "${BESIDE}"
	COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${BESIDE_FILES} "${BESIDE}")

# Draws the game into PNG files without a window, for checking the frontend's drawing (Tools/Render.cpp).
add_executable(PsypherSdlRender "${CMAKE_CURRENT_SOURCE_DIR}/Tools/Render.cpp")
target_link_libraries(PsypherSdlRender PRIVATE PsypherSdlFrontend)
target_compile_options(PsypherSdlRender PRIVATE ${PSYPHER_WARNINGS})

# The frontend's own logic, apart from the GPU and the devices.
set(CATCH2_DIR "${REPO_ROOT}/ThirdParty/Catch2")
add_library(Catch2 STATIC "${CATCH2_DIR}/catch_amalgamated.cpp")
target_include_directories(Catch2 SYSTEM PUBLIC "${CATCH2_DIR}")
target_compile_options(Catch2 PRIVATE ${PSYPHER_LANGUAGE_OPTIONS})
target_compile_definitions(Catch2 PRIVATE ${PSYPHER_LANGUAGE_DEFINITIONS})
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Tests/*.cpp")
add_executable(PsypherSdlTests ${TEST_SOURCES})
target_link_libraries(PsypherSdlTests PRIVATE PsypherSdlFrontend Catch2)
target_compile_options(PsypherSdlTests PRIVATE ${PSYPHER_WARNINGS})
enable_testing()
include("${CATCH2_DIR}/Catch.cmake")
catch_discover_tests(PsypherSdlTests DISCOVERY_MODE PRE_TEST)
