cmake_minimum_required(VERSION 3.16)
project(BlackHoleSimulation VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find required Qt6 components
find_package(Qt6 REQUIRED COMPONENTS Core Widgets OpenGL OpenGLWidgets)

# Find OpenGL
find_package(OpenGL REQUIRED)

# Try to find GLEW, but make it optional
find_package(GLEW QUIET)

# Try to find GLM, but make it optional
find_package(glm QUIET)

# Set Qt specific settings
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Source files
set(SOURCES
    main.cpp
    mainwindow.cpp
    blackholewidget.cpp
)

# Header files
set(HEADERS
    mainwindow.h
    blackholewidget.h
)

# UI files
set(UI_FILES
    mainwindow.ui
)

# Create executable
add_executable(${PROJECT_NAME}
    ${SOURCES}
    ${HEADERS}
    ${UI_FILES}
    README.md
)

# Link libraries
target_link_libraries(${PROJECT_NAME}
    Qt6::Core
    Qt6::Widgets
    Qt6::OpenGL
    Qt6::OpenGLWidgets
    OpenGL::GL
)

# Conditionally link GLEW if found
if(GLEW_FOUND)
    target_link_libraries(${PROJECT_NAME} GLEW::GLEW)
    target_compile_definitions(${PROJECT_NAME} PRIVATE HAVE_GLEW)
endif()

# Include directories
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# Add GLM include if found, otherwise we'll use Qt's math
if(glm_FOUND)
    target_link_libraries(${PROJECT_NAME} glm::glm)
    target_compile_definitions(${PROJECT_NAME} PRIVATE HAVE_GLM)
endif()

# Copy shader files to build directory
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/shaders
     DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

# Set target properties
set_target_properties(${PROJECT_NAME} PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
)
