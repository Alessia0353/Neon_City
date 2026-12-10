# Builds out of the box on Windows + Visual Studio using the libraries bundled in
# dependencies/ (GLEW static, GLFW, GLM). On Linux / macOS it uses the system packages.
cmake_minimum_required(VERSION 3.15)  # 3.15+: MSVC_RUNTIME_LIBRARY
project(NeonRain CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(NeonRain main.cpp Camera.cpp Mesh.cpp Model3D.cpp Shader.cpp Window.cpp
               Geometry.cpp Rain.cpp stb_image.cpp tiny_obj_loader.cpp)

find_package(OpenGL REQUIRED)
# glm/gtx/transform.hpp is an "experimental" extension in GLM >= 0.9.9
target_compile_definitions(NeonRain PRIVATE GLM_ENABLE_EXPERIMENTAL)

if(MSVC)
  set(DEPS ${CMAKE_CURRENT_SOURCE_DIR}/dependencies)
  target_include_directories(NeonRain PRIVATE
    ${DEPS}/glew/include ${DEPS}/glfw/include ${DEPS}/glm)
  target_compile_definitions(NeonRain PRIVATE _CRT_SECURE_NO_WARNINGS)  # GLEW_STATIC is defined in the sources
  target_link_libraries(NeonRain PRIVATE
    OpenGL::GL ${DEPS}/glew/lib/glew32s.lib ${DEPS}/glfw/lib/glfw3.lib)
  # glfw3.lib uses the DLL runtime (/MD); glew32s.lib asks for LIBCMT, which is safe to drop
  set_property(TARGET NeonRain PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
  target_link_options(NeonRain PRIVATE /NODEFAULTLIB:LIBCMT)
  set_property(TARGET NeonRain PROPERTY VS_DEBUGGER_WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
  set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT NeonRain)
else()
  find_package(glfw3 REQUIRED)
  target_link_libraries(NeonRain PRIVATE OpenGL::GL glfw)
  if(NOT APPLE)
    find_package(GLEW REQUIRED)
    target_link_libraries(NeonRain PRIVATE GLEW::GLEW)
  endif()
endif()

# copy runtime assets next to the executable so it also runs outside the IDE
foreach(dir shaders textures models)
  add_custom_command(TARGET NeonRain POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/${dir} $<TARGET_FILE_DIR:NeonRain>/${dir})
endforeach()
