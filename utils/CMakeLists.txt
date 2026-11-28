include(${CMAKE_SOURCE_DIR}/cmake/library.cmake)

set(LIB utils)

# Options

option(ENABLE_LOGGING "Compile logging into all targets" ON)

# Find dependencies

find_package(readerwriterqueue CONFIG REQUIRED)
find_package(concurrentqueue CONFIG REQUIRED)
find_package(reflectcpp CONFIG REQUIRED)
find_package(glaze CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(RmlUi CONFIG REQUIRED)

find_path(P7_INCLUDE_DIR NAMES P7/P7_Trace.h REQUIRED)
set(P7_ROOT "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}")
find_library(P7_LIBRARY_RELEASE
        NAMES P7 P7x64 P7x32
        PATHS "${P7_ROOT}/lib"
        NO_DEFAULT_PATH REQUIRED)
find_library(P7_LIBRARY_DEBUG
        NAMES P7d P7x64d P7x32d P7
        PATHS "${P7_ROOT}/debug/lib"
        NO_DEFAULT_PATH REQUIRED)

# Link library

add_library_target(${LIB})

target_link_libraries(${LIB} PRIVATE concurrentqueue::concurrentqueue)
target_link_libraries(${LIB} PRIVATE readerwriterqueue::readerwriterqueue)
target_link_libraries(${LIB} PRIVATE reflectcpp::reflectcpp)
target_link_libraries(${LIB} PRIVATE glaze::glaze)
target_link_libraries(${LIB} PRIVATE glm::glm)
target_link_libraries(${LIB} PRIVATE RmlUi::RmlUi)

target_include_directories(${LIB} PRIVATE "${P7_INCLUDE_DIR}")
target_link_libraries(${LIB} PRIVATE
        debug "${P7_LIBRARY_DEBUG}"
        optimized "${P7_LIBRARY_RELEASE}")

if (NOT ENABLE_LOGGING)
    target_compile_definitions(${LIB} PUBLIC LOGGER_DISABLED=1)
endif ()