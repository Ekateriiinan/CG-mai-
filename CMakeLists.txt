cmake_minimum_required(VERSION 3.20)
include(FetchContent)

project(vulkan-starter-app LANGUAGES C CXX)

set(PROJECT_SRC
	source/main.cpp
	source/graphics_internal.cpp
	source/application.cpp

	source/scene/mesh.cpp
	source/scene/scene.cpp
	source/scene/mesh_registry.cpp

	source/graphics/gpu_mesh.cpp
	source/graphics/context.cpp
	source/graphics/render_pass.cpp
	source/graphics/pipeline.cpp
	source/graphics/scene_renderer.cpp
	source/graphics/imgui_renderer.cpp
	source/graphics/texture.cpp
)

set(PROJECT_HEADER
	source/graphics_internal.hpp
	source/application.hpp

	source/common/vertex.hpp

	source/scene/mesh.hpp
	source/scene/scene.hpp
	source/scene/mesh_registry.hpp

	source/graphics/gpu_mesh.hpp
	source/graphics/context.hpp
	source/graphics/render_pass.hpp
	source/graphics/pipeline.hpp
	source/graphics/scene_renderer.hpp
	source/graphics/imgui_renderer.hpp
	source/graphics/texture.hpp
)

set(TEXTURE_SOURCES
	${CMAKE_SOURCE_DIR}/textures/crate.png
)

set(TEXTURE_OUTPUTS)

add_executable(${PROJECT_NAME} ${PROJECT_SRC} ${PROJECT_HEADER}
	shaders/scene.frag
	shaders/scene.vert
	shaders/shadow.vert)

if(LINUX)
	target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
elseif(APPLE)
	target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
elseif(WIN32)
	if(MSVC)
		target_compile_options(${PROJECT_NAME} PRIVATE /W4 /wd4201)
		target_link_options(${PROJECT_NAME} PRIVATE /subsystem:windows /entry:mainCRTStartup)
	else()
		target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
		target_link_options(${PROJECT_NAME} PRIVATE -mwindows)
	endif()
	target_compile_definitions(${PROJECT_NAME} PRIVATE -D_USE_MATH_DEFINES)
else()
	message(FATAL_ERROR "${CMAKE_SYSTEM_NAME} is not supported")
endif()

set_target_properties(${PROJECT_NAME} PROPERTIES CXX_STANDARD_REQUIRED TRUE CXX_STANDARD 20)
target_compile_definitions(${PROJECT_NAME} PRIVATE
	GLM_FORCE_RADIANS
	GLM_FORCE_DEPTH_ZERO_TO_ONE
)

find_package(glfw3 3.5 QUIET)
if(glfw3_FOUND)
	message(STATUS "Используем системный GLFW версии ${glfw3_VERSION}")
else()
	message(STATUS "Системный GLFW не найден (или версия < 3.5), качаем из репозитория...")

	FetchContent_Declare(
		glfw
		GIT_REPOSITORY https://github.com/glfw/glfw.git
		GIT_TAG        3.5.1
	)

    FetchContent_MakeAvailable(glfw)
endif()

find_package(VulkanMemoryAllocator 3.4 QUIET)
if(VulkanMemoryAllocator_FOUND)
	message(STATUS "Используем системный vulkan-memory-allocator версии ${VulkanMemoryAllocator_VERSION}")
else()
	message(STATUS "Системный vulkan-memory-allocator не найден (или версия < 3.4), качаем из репозитория...")

	FetchContent_Declare(
		VulkanMemoryAllocator
		GIT_REPOSITORY https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator.git
		GIT_TAG v3.4.0
	)

    FetchContent_MakeAvailable(VulkanMemoryAllocator)
endif()

find_package(imgui 1.92 QUIET)

FetchContent_Declare(
	ktx
	GIT_REPOSITORY https://github.com/KhronosGroup/KTX-Software.git
	GIT_TAG        v4.3.2
	GIT_SHALLOW    TRUE
)

# Минимизируем сборку — нам нужна только библиотека
set(KTX_FEATURE_ASTC_ENCODER OFF CACHE BOOL "" FORCE)
set(KTX_FEATURE_BASIS_ENCODER OFF CACHE BOOL "" FORCE)
set(KTX_FEATURE_DOC OFF CACHE BOOL "" FORCE)
set(KTX_FEATURE_TESTS OFF CACHE BOOL "" FORCE)
set(KTX_FEATURE_LOADTEST_APPS OFF CACHE BOOL "" FORCE)
set(KTX_FEATURE_PY OFF CACHE BOOL "" FORCE)

# === ТВОИ НАСТРОЙКИ ===
set(KTX_FEATURE_TOOLS ON CACHE BOOL "" FORCE)
set(KTX_FEATURE_STATIC_LIBRARY ON CACHE BOOL "" FORCE)
set(KTX_FEATURE_GL_UPLOAD OFF CACHE BOOL "" FORCE)
set(KTX_FEATURE_VK_UPLOAD OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(ktx)

if(imgui_FOUND)
	message(STATUS "Используем системный ImGui версии ${imgui_VERSION}")
else()
	message(STATUS "Системный ImGui не найден, качаем из репозитория...")

	FetchContent_Declare(
		imgui
		GIT_REPOSITORY https://github.com/ocornut/imgui.git
		GIT_TAG        v1.92.9
	)

    FetchContent_MakeAvailable(imgui)
endif()

FetchContent_Declare(
	vk-bootstrap
	GIT_REPOSITORY https://github.com/charles-lunarg/vk-bootstrap.git
	GIT_TAG v1.4.321
)

FetchContent_MakeAvailable(vk-bootstrap)

find_package(Vulkan REQUIRED)

set(GLFW_LIBRARY_TYPE STATIC)
set(GLFW_BUILD_EXAMPLES OFF)
set(GLFW_BUILD_TESTS OFF)
set(GLFW_BUILD_DOCS OFF)

target_link_libraries(${PROJECT_NAME} PRIVATE
	glfw
	Vulkan::Vulkan
	vk-bootstrap::vk-bootstrap
	GPUOpen::VulkanMemoryAllocator
	ktx
)

target_include_directories(${PROJECT_NAME} PRIVATE ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_include_directories(${PROJECT_NAME} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_sources(${PROJECT_NAME} PRIVATE
	${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
	${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp
	${imgui_SOURCE_DIR}/imgui.cpp
	${imgui_SOURCE_DIR}/imgui_draw.cpp
	${imgui_SOURCE_DIR}/imgui_tables.cpp
	${imgui_SOURCE_DIR}/imgui_widgets.cpp
	${imgui_SOURCE_DIR}/imgui_demo.cpp
)

# Compile shaders
find_program(GLSLC_FOUND glslc)
if(GLSLC_FOUND)
	set(_SHADER_BINARIES)

	macro(compile_shader SHADER_FILE)
		set(SHADER_SOURCE ${CMAKE_SOURCE_DIR}/shaders/${SHADER_FILE})
		set(SHADER_BINARY ${SHADER_FILE}.spv)
		set(SHADER_BINARY_PATH ${CMAKE_SOURCE_DIR}/shaders/${SHADER_BINARY})

		add_custom_command(
			OUTPUT ${SHADER_BINARY_PATH}
			COMMAND glslc ${SHADER_SOURCE} -o ${SHADER_BINARY_PATH}
			DEPENDS ${SHADER_SOURCE}
			COMMENT "Compiling ${SHADER_FILE} shader"
		)

		list(APPEND _SHADER_BINARIES ${SHADER_BINARY_PATH})
	endmacro()

	compile_shader(scene.frag)
	compile_shader(scene.vert)
	compile_shader(shadow.vert)

	add_custom_target(shaders DEPENDS ${_SHADER_BINARIES})
	add_dependencies(${PROJECT_NAME} shaders)
endif()

foreach(PNG_FILE ${TEXTURE_SOURCES})
	get_filename_component(NAME ${PNG_FILE} NAME_WE)
	set(KTX2_FILE ${CMAKE_BINARY_DIR}/textures/${NAME}.ktx2)

	add_custom_command(
		OUTPUT ${KTX2_FILE}
		COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/textures
		# Используем $<TARGET_FILE:toktx> вместо поиска в системе
		COMMAND $<TARGET_FILE:toktx> --t2 --genmipmap ${KTX2_FILE} ${PNG_FILE}
		DEPENDS ${PNG_FILE} toktx  # ← Зависимость от таргета toktx
		COMMENT "Converting ${NAME}.png → ${NAME}.ktx2"
	)
    list(APPEND TEXTURE_OUTPUTS ${KTX2_FILE})
endforeach()

add_custom_target(textures ALL DEPENDS ${TEXTURE_OUTPUTS})
add_dependencies(${PROJECT_NAME} textures)

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E copy_directory
	    ${CMAKE_BINARY_DIR}/textures
		${CMAKE_CURRENT_BINARY_DIR}/textures
		COMMENT "Copying textures to build folder"
)

add_custom_command(TARGET vulkan-starter-app POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders
	${CMAKE_CURRENT_BINARY_DIR}/shaders
    COMMENT "Copying shaders directory to build folder"
)
