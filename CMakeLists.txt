cmake_minimum_required(VERSION 3.21)
project(GalleryMaze LANGUAGES CXX)
find_package(OpenGL REQUIRED)
find_package(GLUT REQUIRED)
find_path(FREEGLUT_HEADERS GL/freeglut.h HINTS ${GLUT_INCLUDE_DIRS} REQUIRED)
if(NOT TARGET OpenGL::GLU)
    message(FATAL_ERROR "GLU development files are required.")
endif()
add_executable(GalleryMaze src/main.cpp src/Game.cpp src/Gallery.cpp src/Modeler.cpp)
target_include_directories(GalleryMaze PRIVATE "${FREEGLUT_HEADERS}")
target_compile_features(GalleryMaze PRIVATE cxx_std_17)
target_link_libraries(GalleryMaze PRIVATE OpenGL::GL OpenGL::GLU GLUT::GLUT)
if(MSVC)
    target_compile_options(GalleryMaze PRIVATE /W4 /utf-8)
    target_compile_definitions(GalleryMaze PRIVATE NOMINMAX)
else()
    target_compile_options(GalleryMaze PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_custom_target(GalleryAssets ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:GalleryMaze>/models"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/maze.txt"
        "$<TARGET_FILE_DIR:GalleryMaze>/maze.txt"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/models"
        "$<TARGET_FILE_DIR:GalleryMaze>/models"
    DEPENDS GalleryMaze VERBATIM)
