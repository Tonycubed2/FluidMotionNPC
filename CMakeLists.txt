cmake_minimum_required(VERSION 3.21)

# FluidMotionNPC - CMake build for Tony's PC (C:\dllmaker\FluidMotionNPC), same setup as his other DLLs.
# The xmake.lua next to this file is the original build and is left as it was.
project(FluidMotionNPC VERSION 42.0.0 LANGUAGES CXX)

if("${PROJECT_SOURCE_DIR}" STREQUAL "${PROJECT_BINARY_DIR}")
	message(FATAL_ERROR "in-source builds are not allowed")
endif()

if(DEFINED ENV{CommonLibSSEPath_NG} AND IS_DIRECTORY "$ENV{CommonLibSSEPath_NG}")
	set(COMMONLIB_DIR "$ENV{CommonLibSSEPath_NG}")
else()
	set(COMMONLIB_DIR "C:/dllmaker/CommonLibSSE-NG")
endif()
message(STATUS "Using CommonLibSSE-NG from: ${COMMONLIB_DIR}")

# FluidMotionNPC runs on SE 1.5.97, AE 1.6.x/1.7.x and VR
set(ENABLE_SKYRIM_SE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_AE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_VR ON CACHE BOOL "" FORCE)
set(SKSE_SUPPORT_XBYAK ON CACHE BOOL "" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(SKSE_SUPPORT_PATCH_SAFETY OFF CACHE BOOL "" FORCE)

add_subdirectory("${COMMONLIB_DIR}" CommonLibSSE EXCLUDE_FROM_ALL)

find_package(xbyak CONFIG REQUIRED)
find_path(SIMPLEINI_INCLUDE_DIRS "SimpleIni.h" REQUIRED)

file(GLOB FMNPC_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
file(GLOB FMNPC_HEADERS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h")

add_library(${PROJECT_NAME} SHARED ${FMNPC_SOURCES} ${FMNPC_HEADERS})

target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_23)

target_include_directories(${PROJECT_NAME}
	PRIVATE
		"${CMAKE_CURRENT_SOURCE_DIR}/src"
		"${CMAKE_CURRENT_SOURCE_DIR}/include"
		"${SIMPLEINI_INCLUDE_DIRS}"
)

target_compile_definitions(${PROJECT_NAME}
	PRIVATE
		FMNPC_CMAKE_BUILD
		UNICODE
		_UNICODE
		NOMINMAX
		WIN32_LEAN_AND_MEAN
)

target_compile_options(${PROJECT_NAME}
	PRIVATE
		/permissive-
		/Zc:preprocessor
		/EHsc
		/utf-8
		/MP
		$<$<CONFIG:Release>:/Zi>
)

target_link_options(${PROJECT_NAME}
	PRIVATE
		$<$<CONFIG:Release>:/DEBUG:FULL /OPT:REF /OPT:ICF /INCREMENTAL:NO>
)

target_precompile_headers(${PROJECT_NAME} PRIVATE src/PCH.h)

target_link_libraries(${PROJECT_NAME} PRIVATE CommonLibSSE::CommonLibSSE xbyak::xbyak)

# No automatic copy: the finished DLL and PDB stay in build\Release\
