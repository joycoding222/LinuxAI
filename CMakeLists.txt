cmake_minimum_required(VERSION 3.16)
project(MultiProjectSystem VERSION 2.1.0 LANGUAGES C CXX)

include(GNUInstallDirs)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# =========================
# 项目选择
# =========================
option(FIRE_DETECTION_PROJECT "Build Fire Detection Project" OFF)
option(BEARING_VIBRATION_PROJECT "Build Bearing Vibration Project" ON)

if(FIRE_DETECTION_PROJECT AND BEARING_VIBRATION_PROJECT)
    message(FATAL_ERROR "Only one project can be enabled at a time.")
endif()

if(NOT FIRE_DETECTION_PROJECT AND NOT BEARING_VIBRATION_PROJECT)
    set(BEARING_VIBRATION_PROJECT ON)
endif()

if(FIRE_DETECTION_PROJECT)
    add_compile_definitions(FIRE_DETECTION_PROJECT)
elseif(BEARING_VIBRATION_PROJECT)
    add_compile_definitions(BEARING_VIBRATION_PROJECT)
endif()

# =========================
# 平台与硬件能力
# =========================
# 第一阶段的 RK3588 配置使用通用 Linux + ONNX Runtime CPU 推理。
# RKNN/RGA/NPU 核绑定等平台专属能力将在后续阶段接入。
set(TARGET_PLATFORM "RK3588" CACHE STRING "Target platform: RPI, RK3588 or GENERIC_LINUX")
set_property(CACHE TARGET_PLATFORM PROPERTY STRINGS RPI RK3588 GENERIC_LINUX)
string(TOUPPER "${TARGET_PLATFORM}" TARGET_PLATFORM)

if(NOT TARGET_PLATFORM MATCHES "^(RPI|RK3588|GENERIC_LINUX)$")
    message(FATAL_ERROR "Unsupported TARGET_PLATFORM=${TARGET_PLATFORM}")
endif()

if(TARGET_PLATFORM STREQUAL "RPI")
    set(_RPI_FEATURE_DEFAULT ON)
else()
    set(_RPI_FEATURE_DEFAULT OFF)
endif()

option(ENABLE_RPI_IO "Enable wiringPi/pigpio based IO" ${_RPI_FEATURE_DEFAULT})
option(ENABLE_OLED "Enable the Raspberry Pi u8g2 OLED implementation" ${_RPI_FEATURE_DEFAULT})
option(ENABLE_AD4134 "Enable the current Raspberry Pi AD4134 acquisition backend" ${_RPI_FEATURE_DEFAULT})
option(ENABLE_NATIVE_OPTIMIZATION "Compile with -march=native (native builds only)" OFF)

set(INFERENCE_BACKEND "ONNX" CACHE STRING "Inference backend (foundation stage: ONNX only)")
set_property(CACHE INFERENCE_BACKEND PROPERTY STRINGS ONNX RKNN)
string(TOUPPER "${INFERENCE_BACKEND}" INFERENCE_BACKEND)

if(NOT INFERENCE_BACKEND STREQUAL "ONNX")
    message(FATAL_ERROR
        "INFERENCE_BACKEND=${INFERENCE_BACKEND} is reserved for the next RK3588 stage. "
        "Use ONNX for the portable foundation build.")
endif()

if(ENABLE_OLED AND NOT ENABLE_RPI_IO)
    message(FATAL_ERROR "The current OLED implementation requires ENABLE_RPI_IO=ON.")
endif()

if(ENABLE_AD4134 AND NOT ENABLE_RPI_IO)
    message(FATAL_ERROR
        "The current AD4134 backend uses Raspberry Pi GPIO numbering. "
        "Disable ENABLE_AD4134 or enable the RPI IO backend.")
endif()

if(TARGET_PLATFORM STREQUAL "RPI")
    add_compile_definitions(MULTIPROJECT_PLATFORM_RPI=1)
elseif(TARGET_PLATFORM STREQUAL "RK3588")
    add_compile_definitions(MULTIPROJECT_PLATFORM_RK3588=1)
else()
    add_compile_definitions(MULTIPROJECT_PLATFORM_GENERIC_LINUX=1)
endif()

if(ENABLE_RPI_IO)
    add_compile_definitions(MULTIPROJECT_ENABLE_RPI_IO=1)
endif()
if(ENABLE_OLED)
    add_compile_definitions(MULTIPROJECT_ENABLE_OLED=1)
endif()
if(ENABLE_AD4134)
    add_compile_definitions(MULTIPROJECT_ENABLE_AD4134=1)
endif()

# =========================
# Python 集成（可选）
# =========================
option(USE_PYTHON_INTEGRATION "Enable Python integration for AI models" OFF)
if(USE_PYTHON_INTEGRATION)
    add_compile_definitions(USE_PYTHON_INTEGRATION)
    find_package(Python3 COMPONENTS Development Interpreter REQUIRED)
endif()

# =========================
# 通用依赖
# =========================
find_package(OpenCV REQUIRED)
find_package(JPEG REQUIRED)
find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(FFTW REQUIRED IMPORTED_TARGET fftw3)
find_library(RT_LIB rt)

message(STATUS "OpenCV version: ${OpenCV_VERSION}")
message(STATUS "OpenCV include: ${OpenCV_INCLUDE_DIRS}")

# ONNX Runtime 的预编译包不一定提供 CMake config，因此提供头文件/库回退查找。
# 可使用 -DONNXRUNTIME_ROOT=/path/to/onnxruntime 或同名环境变量指定安装目录。
set(ONNXRUNTIME_ROOT "$ENV{ONNXRUNTIME_ROOT}" CACHE PATH
    "Root directory of the ONNX Runtime installation")

# The prebuilt ARM64 1.27.1 package may ship a CMake config which references
# lib64 even though its libraries are installed in lib. When an explicit root
# is supplied, use the real include/lib layout directly and bypass that config.
if(NOT ONNXRUNTIME_ROOT)
    find_package(onnxruntime CONFIG QUIET)
endif()

if(NOT TARGET onnxruntime::onnxruntime)
    find_path(ONNXRUNTIME_INCLUDE_DIR onnxruntime_cxx_api.h
        HINTS
            "${ONNXRUNTIME_ROOT}/include"
            "$ENV{ONNXRUNTIME_ROOT}/include"
            /usr/local/include/onnxruntime
            /usr/include/onnxruntime
    )
    find_library(ONNXRUNTIME_LIBRARY onnxruntime
        HINTS
            "${ONNXRUNTIME_ROOT}/lib"
            "$ENV{ONNXRUNTIME_ROOT}/lib"
            /usr/local/lib
            /usr/lib
            /usr/lib/aarch64-linux-gnu
    )

    if(NOT ONNXRUNTIME_INCLUDE_DIR OR NOT ONNXRUNTIME_LIBRARY)
        message(FATAL_ERROR
            "ONNX Runtime C++ development files were not found. "
            "Set onnxruntime_DIR or -DONNXRUNTIME_ROOT=<ARM64 installation>.")
    endif()

    add_library(onnxruntime::onnxruntime SHARED IMPORTED)
    set_target_properties(onnxruntime::onnxruntime PROPERTIES
        IMPORTED_LOCATION "${ONNXRUNTIME_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${ONNXRUNTIME_INCLUDE_DIR}"
    )
endif()

# =========================
# 树莓派硬件依赖（可选）
# =========================
set(PLATFORM_INCLUDE_DIRS "")
set(PLATFORM_LIBRARIES "")

if(ENABLE_RPI_IO)
    find_path(WIRINGPI_INCLUDE_DIR wiringPi.h PATHS /usr/include /usr/local/include)
    find_library(WIRINGPI_LIBRARY wiringPi
        PATHS /usr/lib /usr/local/lib /usr/lib/aarch64-linux-gnu /usr/lib/arm-linux-gnueabihf)
    find_path(PIGPIO_INCLUDE_DIR pigpio.h PATHS /usr/include /usr/local/include)
    find_library(PIGPIO_LIBRARY pigpio
        PATHS /usr/lib /usr/local/lib /usr/lib/aarch64-linux-gnu /usr/lib/arm-linux-gnueabihf)

    if(NOT WIRINGPI_INCLUDE_DIR OR NOT WIRINGPI_LIBRARY)
        message(FATAL_ERROR "ENABLE_RPI_IO=ON but wiringPi was not found.")
    endif()
    if(NOT PIGPIO_INCLUDE_DIR OR NOT PIGPIO_LIBRARY)
        message(FATAL_ERROR "ENABLE_RPI_IO=ON but pigpio was not found.")
    endif()

    list(APPEND PLATFORM_INCLUDE_DIRS ${WIRINGPI_INCLUDE_DIR} ${PIGPIO_INCLUDE_DIR})
    list(APPEND PLATFORM_LIBRARIES ${WIRINGPI_LIBRARY} ${PIGPIO_LIBRARY})
endif()

if(ENABLE_OLED)
    find_library(U8G2_LIB u8g2
        PATHS ${CMAKE_CURRENT_SOURCE_DIR}/src/common/oled/u8g2/build
        NO_DEFAULT_PATH)
    find_library(I2C_LIB i2c)
    if(NOT U8G2_LIB)
        message(FATAL_ERROR "ENABLE_OLED=ON but libu8g2 was not found.")
    endif()
    if(NOT I2C_LIB)
        message(FATAL_ERROR "ENABLE_OLED=ON but libi2c was not found.")
    endif()

    list(APPEND PLATFORM_INCLUDE_DIRS
        ${CMAKE_CURRENT_SOURCE_DIR}/src/common/oled/u8g2/csrc
        ${CMAKE_CURRENT_SOURCE_DIR}/src/common/oled/u8g2/sys/linux-i2c/common)
    list(APPEND PLATFORM_LIBRARIES ${U8G2_LIB} ${I2C_LIB})
endif()

# =========================
# 源文件
# =========================
file(GLOB_RECURSE COMMON_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/common/*.cpp")
# OLED 的真实实现和空实现必须二选一，u8g2 自身源码不进入主目标。
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*/src/common/oled/.*")
if(ENABLE_OLED)
    list(APPEND COMMON_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/common/oled/oled.cpp")
else()
    list(APPEND COMMON_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/common/oled/oled_stub.cpp")
endif()

file(GLOB_RECURSE FRAMEWORK_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/frameworks/*.cpp")

if(FIRE_DETECTION_PROJECT)
    set(PROJECT_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/projects/FireDetectionProject.cpp)
elseif(BEARING_VIBRATION_PROJECT)
    set(PROJECT_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/projects/BearingVibrationProject.cpp)
endif()

add_executable(multi_project_system
    ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp
    ${COMMON_SOURCES}
    ${FRAMEWORK_SOURCES}
    ${PROJECT_SOURCES}
)

target_include_directories(multi_project_system PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/include/common
    ${CMAKE_CURRENT_SOURCE_DIR}/include/common/oled
    ${CMAKE_CURRENT_SOURCE_DIR}/include/frameworks
    ${CMAKE_CURRENT_SOURCE_DIR}/include/projects
    ${OpenCV_INCLUDE_DIRS}
    ${JPEG_INCLUDE_DIRS}
    ${PLATFORM_INCLUDE_DIRS}
)

if(USE_PYTHON_INTEGRATION)
    target_include_directories(multi_project_system PRIVATE ${Python3_INCLUDE_DIRS})
endif()

target_link_libraries(multi_project_system PRIVATE
    ${OpenCV_LIBS}
    onnxruntime::onnxruntime
    PkgConfig::FFTW
    Threads::Threads
    ${JPEG_LIBRARIES}
    ${PLATFORM_LIBRARIES}
)

if(RT_LIB)
    target_link_libraries(multi_project_system PRIVATE ${RT_LIB})
endif()
if(USE_PYTHON_INTEGRATION)
    target_link_libraries(multi_project_system PRIVATE ${Python3_LIBRARIES})
endif()

target_compile_options(multi_project_system PRIVATE -Wall -Wextra)
if(ENABLE_NATIVE_OPTIMIZATION)
    target_compile_options(multi_project_system PRIVATE -march=native)
endif()

# 让从源码根目录或构建目录启动都能找到默认模型。
add_custom_command(TARGET multi_project_system POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/models"
            "$<TARGET_FILE_DIR:multi_project_system>/models"
    COMMENT "Copying model files next to the executable"
)

# =========================
# 安装
# =========================
install(TARGETS multi_project_system RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/config DESTINATION ${CMAKE_INSTALL_SYSCONFDIR}/multi_project)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/models DESTINATION ${CMAKE_INSTALL_DATADIR}/multi_project)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/scripts DESTINATION ${CMAKE_INSTALL_DATADIR}/multi_project)

option(INSTALL_SYSTEMD_SERVICE "Install the legacy Raspberry Pi systemd service" OFF)
if(INSTALL_SYSTEMD_SERVICE)
    configure_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/scripts/multi_project.service.in
        ${CMAKE_CURRENT_BINARY_DIR}/multi_project.service
        @ONLY)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/multi_project.service
            DESTINATION ${CMAKE_INSTALL_LIBDIR}/systemd/system)
endif()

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
    BUILD_RPATH_USE_ORIGIN TRUE
    INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}"
)

message(STATUS "========== MultiProject build profile ==========")
message(STATUS "Target platform : ${TARGET_PLATFORM}")
message(STATUS "Inference       : ${INFERENCE_BACKEND}")
message(STATUS "ONNX Runtime    : ${ONNXRUNTIME_ROOT}")
message(STATUS "Raspberry Pi IO : ${ENABLE_RPI_IO}")
message(STATUS "OLED             : ${ENABLE_OLED}")
message(STATUS "AD4134 backend   : ${ENABLE_AD4134}")
message(STATUS "================================================")
