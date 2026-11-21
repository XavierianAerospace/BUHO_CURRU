cmake_minimum_required(VERSION 3.16)
project(buho_evidence LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 REQUIRED COMPONENTS Core DataVisualization)

# Root of the BUHO_CURRU tree under test. Default: this repository (docs/01-Audit/evidence/cpp -> repo root).
# The production sources are compiled UNMODIFIED; only main.cpp (the harness) is new.
set(BUHO_SOURCE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." CACHE PATH "Root of the BUHO_CURRU tree under test")

add_executable(buho_evidence
    main.cpp
    ${BUHO_SOURCE_ROOT}/Source_Files/data/DataCleaner.cpp
    ${BUHO_SOURCE_ROOT}/Source_Files/data/FileHelper.cpp)
target_include_directories(buho_evidence PRIVATE ${BUHO_SOURCE_ROOT}/Header_Files/data)
target_link_libraries(buho_evidence PRIVATE Qt6::Core Qt6::DataVisualization)
