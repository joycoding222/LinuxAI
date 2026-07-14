
cmake_minimum_required(VERSION 3.16)
project(MultiProjectSystem VERSION 2.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# =========================
# 项目选择
# =========================
option(FIRE_DETECTION_PROJECT "Build Fire Detection Project" OFF)
option(BEARING_VIBRATION_PROJECT "Build Bearing Vibration Project" ON)

if(NOT FIRE_DETECTION_PROJECT AND NOT BEARING_VIBRATION_PROJECT)
    set(BEARING_VIBRATION_PROJECT ON)
endif()

if(FIRE_DETECTION_PROJECT)
    add_definitions(-DFIRE_DETECTION_PROJECT)
elseif(BEARING_VIBRATION_PROJECT)
    add_definitions(-DBEARING_VIBRATION_PROJECT)
endif()

# =========================
# Python 集成（可选）
# =========================
option(USE_PYTHON_INTEGRATION "Enable Python integration for AI models" OFF)
if(USE_PYTHON_INTEGRATION)
    add_definitions(-DUSE_PYTHON_INTEGRATION)
    find_package(Python3 COMPONENTS Development Interpreter REQUIRED)
endif()

# =========================
# onnxruntime
# =========================
if(NOT DEFINED onnxruntime_DIR OR onnxruntime_DIR STREQUAL "")
    set(onnxruntime_DIR "/usr/local/lib/cmake/onnxruntime"
        CACHE PATH "Path to onnxruntime CMake config directory" FORCE)
endif()

# =========================
# OpenCV
# =========================
find_package(OpenCV REQUIRED)
message(STATUS "OpenCV version: ${OpenCV_VERSION}")
message(STATUS "OpenCV include: ${OpenCV_INCLUDE_DIRS}")

# =========================
# 其他依赖
# =========================
find_package(onnxruntime REQUIRED CONFIG)
find_package(JPEG REQUIRED)
find_library(RT_LIB rt)

find_package(PkgConfig REQUIRED)
pkg_check_modules(FFTW REQUIRED fftw3)

# =========================
# wiringPi
# =========================
find_path(WIRINGPI_INCLUDE_DIR wiringPi.h
    PATHS /usr/include /usr/local/include
)

find_library(WIRINGPI_LIBRARY wiringPi
    PATHS
        /usr/lib
        /usr/local/lib
        /usr/lib/aarch64-linux-gnu
        /usr/lib/arm-linux-gnueabihf
)

if(NOT WIRINGPI_INCLUDE_DIR OR NOT WIRINGPI_LIBRARY)
    message(FATAL_ERROR
        "wiringPi not found.\n"
        "Try: sudo apt install wiringpi"
    )
endif()

message(STATUS "Found wiringPi include: ${WIRINGPI_INCLUDE_DIR}")
message(STATUS "Found wiringPi lib: ${WIRINGPI_LIBRARY}")

# =========================
# pigpio
# =========================
find_path(PIGPIO_INCLUDE_DIR pigpio.h
    PATHS /usr/include /usr/local/include
)

find_library(PIGPIO_LIBRARY pigpio
    PATHS
        /usr/lib
        /usr/local/lib
        /usr/lib/aarch64-linux-gnu
        /usr/lib/arm-linux-gnueabihf
)

if(NOT PIGPIO_INCLUDE_DIR OR NOT PIGPIO_LIBRARY)
    message(FATAL_ERROR
        "pigpio not found.\n"
        "Try: sudo apt install pigpio libpigpio-dev"
    )
endif()

message(STATUS "Found pigpio include: ${PIGPIO_INCLUDE_DIR}")
message(STATUS "Found pigpio lib: ${PIGPIO_LIBRARY}")

# =========================
# u8g2
# =========================
find_library(U8G2_LIB u8g2
    PATHS ${CMAKE_CURRENT_SOURCE_DIR}/src/common/oled/u8g2/build
    NO_DEFAULT_PATH
)

if(NOT U8G2_LIB)
    message(FATAL_ERROR "libu8g2 not found in src/common/oled/u8g2/build. Build u8g2 first.")
endif()

message(STATUS "Found u8g2 lib: ${U8G2_LIB}")

# =========================
# 包含目录
# =========================
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/include/common
    ${CMAKE_CURRENT_SOURCE_DIR}/include/common/oled
    ${CMAKE_CURRENT_SOURCE_DIR}/include/frameworks
    ${CMAKE_CURRENT_SOURCE_DIR}/include/projects

    ${OpenCV_INCLUDE_DIRS}
    ${JPEG_INCLUDE_DIRS}
    ${WIRINGPI_INCLUDE_DIR}
    ${PIGPIO_INCLUDE_DIR}
    ${FFTW_INCLUDE_DIRS}

    # ===== u8g2 相关 =====
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common/oled/u8g2/csrc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common/oled/u8g2/sys/linux-i2c/common
)

if(USE_PYTHON_INTEGRATION)
    include_directories(${Python3_INCLUDE_DIRS})
endif()

# =========================
# 源文件
# =========================
file(GLOB_RECURSE COMMON_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/common/*.cpp")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*/src/common/oled/u8g2/.*")
list(APPEND COMMON_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/common/oled/oled.cpp")

file(GLOB_RECURSE FRAMEWORK_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/frameworks/*.cpp")

if(FIRE_DETECTION_PROJECT)
    set(PROJECT_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/projects/FireDetectionProject.cpp)
elseif(BEARING_VIBRATION_PROJECT)
    set(PROJECT_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/projects/BearingVibrationProject.cpp)
endif()

set(SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp
    ${COMMON_SOURCES}
    ${FRAMEWORK_SOURCES}
    ${PROJECT_SOURCES}
)

add_executable(multi_project_system ${SOURCES})

# =========================
# 链接库
# =========================
target_link_libraries(multi_project_system
    ${OpenCV_LIBS}
    onnxruntime::onnxruntime
    ${WIRINGPI_LIBRARY}
    ${PIGPIO_LIBRARY}          # pigpio（4-20mA PWM 输出）
    ${U8G2_LIB}
    i2c
    pthread
    ${JPEG_LIBRARIES}
    ${RT_LIB}
    ${FFTW_LIBRARIES}
)

if(USE_PYTHON_INTEGRATION)
    target_link_libraries(multi_project_system ${Python3_LIBRARIES})
endif()

# =========================
# 编译选项
# =========================
target_compile_options(multi_project_system PRIVATE
    -Wall
    -Wextra
    -O2
    -march=native
)

# =========================
# 安装
# =========================
install(TARGETS multi_project_system DESTINATION bin)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/config DESTINATION etc/multi_project)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/models DESTINATION var/lib/multi_project)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/scripts DESTINATION usr/share/multi_project)

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/scripts/multi_project.service.in
    ${CMAKE_CURRENT_BINARY_DIR}/multi_project.service
    @ONLY
)

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/multi_project.service
        DESTINATION /lib/systemd/system)

# =========================
# tests（可选）
# =========================
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    enable_testing()
    add_subdirectory(tests)
else()
    message(STATUS "No tests directory found, skipping tests.")
endif()

set_target_properties(multi_project_system PROPERTIES
    BUILD_RPATH "/usr/local/gcc-11/lib64"
    INSTALL_RPATH "/usr/local/gcc-11/lib64"
)