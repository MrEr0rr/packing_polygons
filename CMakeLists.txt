
cmake_minimum_required(VERSION 3.16)

project(polygon_packing
    VERSION 1.0.0
    DESCRIPTION "2D polygon packing library and tests"
    LANGUAGES C
)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# Исходные файлы ядра библиотеки.
set(PACKING_CORE_SOURCES
    src/geometry.c
    src/control.c
    src/bottom_left.c
    src/backtracking.c
)

# Общие настройки библиотечных целей.
function(configure_packing_target target_name)
    target_include_directories(${target_name}
        PUBLIC
            ${CMAKE_CURRENT_SOURCE_DIR}/include
    )

    if(MSVC)
        target_compile_options(${target_name} PRIVATE /W4)
    else()
        target_compile_options(${target_name} PRIVATE
            -Wall -Wextra -Wpedantic
        )
        target_link_libraries(${target_name} PUBLIC m)
    endif()
endfunction()

# Статическая библиотека для C-программ, тестов и демонстрации.
add_library(packing STATIC ${PACKING_CORE_SOURCES})

if(WIN32)
    set_target_properties(packing PROPERTIES
        OUTPUT_NAME packing_static
    )
endif()

configure_packing_target(packing)

# Динамическая библиотека для Python через ctypes.
add_library(packing_shared SHARED
    ${PACKING_CORE_SOURCES}
    src/packing_api.c
)

set_target_properties(packing_shared PROPERTIES
    OUTPUT_NAME packing
    WINDOWS_EXPORT_ALL_SYMBOLS ON
)

configure_packing_target(packing_shared)

# Демонстрационная программа.
add_executable(packing_demo example/demo.c)
target_link_libraries(packing_demo PRIVATE packing)

if(MSVC)
    target_compile_options(packing_demo PRIVATE /W4)
else()
    target_compile_options(packing_demo PRIVATE
        -Wall -Wextra -Wpedantic
    )
endif()

# Модульные тесты.
include(CTest)

if(BUILD_TESTING)
    add_executable(packing_tests tests/test.c)
    target_link_libraries(packing_tests PRIVATE packing)

    if(MSVC)
        target_compile_options(packing_tests PRIVATE /W4)
    else()
        target_compile_options(packing_tests PRIVATE
            -Wall -Wextra -Wpedantic
        )
    endif()

    add_test(
        NAME geometry_and_control_tests
        COMMAND packing_tests
    )

    add_test(
        NAME packing_algorithms_demo
        COMMAND packing_demo
    )
endif()
