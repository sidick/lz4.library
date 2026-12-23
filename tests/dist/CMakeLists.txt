# Tests the release archive: programs are built with the headers in it alone, and run
# with the libraries in it.
#   cmake -G Ninja -S tests/dist -B build/dist-test
cmake_minimum_required(VERSION 3.21)
# For the toolchain file: the CPU, FPU and C library are set below.
foreach(var M68K_CPU M68K_FPU M68K_CRT)
    set(${var} custom CACHE STRING "")
endforeach()
project(lz4_library_test LANGUAGES C)
enable_testing()

cmake_path(SET ROOT NORMALIZE ${PROJECT_SOURCE_DIR}/../..)
set(ARCHIVE ${ROOT}/build/amiga/dist/lz4_library.lha CACHE FILEPATH "The release archive")
set(VOLAMOS volamos CACHE STRING "The volamos command")
find_program(LHA lha REQUIRED)

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${ARCHIVE})
set(DIST ${PROJECT_BINARY_DIR}/lz4_library)
file(REMOVE_RECURSE ${DIST})
execute_process(COMMAND ${LHA} xq ${ARCHIVE} WORKING_DIRECTORY ${PROJECT_BINARY_DIR} RESULT_VARIABLE result)
if(NOT result EQUAL 0 OR NOT EXISTS ${DIST}/Libs-68000/lz4.library)
    message(FATAL_ERROR "cannot unpack ${ARCHIVE}: ${result}")
endif()

set(CMAKE_C_FLAGS_RELEASE "")
add_compile_options(-O2 -m68000 -msoft-float -Wall -Wextra -DLZ4_DISABLE_DEPRECATE_WARNINGS)
add_link_options(-m68000 -msoft-float)
include_directories(${DIST}/Developer/include)
foreach(test test_library test_xpk test_corpus test_oldcpu)
    add_executable(${test} ${ROOT}/tests/${test}.c)
endforeach()
target_include_directories(test_library PRIVATE ${ROOT}/library)   # version.h
set(XPK ${ROOT}/third_party/xpk)
target_include_directories(test_xpk PRIVATE ${XPK}/include)
target_include_directories(test_corpus PRIVATE ${XPK}/include)

# run_test(NAME CPU LIBS COMMAND...)
function(run_test name cpu libs)
    set(work ${PROJECT_BINARY_DIR}/run/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} WORKING_DIRECTORY ${work}
        COMMAND ${VOLAMOS} --cpu ${cpu} --stack 4096 --libs-dir ${libs} -V WORK:${work}
                -V TESTS:${ROOT}/tests --cwd WORK: ${ARGN})
    set_tests_properties(${name} PROPERTIES TIMEOUT 3000)
endfunction()

set(bin ${PROJECT_BINARY_DIR})
foreach(cpu 68000 68020)
    set(libs ${DIST}/Libs-${cpu})
    file(COPY ${XPK}/xpkmaster.library DESTINATION ${libs})
    run_test(library-${cpu} ${cpu} ${libs} ${bin}/test_library)
    run_test(xpk-${cpu}     ${cpu} ${libs} ${bin}/test_xpk)
    run_test(corpus-${cpu}  ${cpu} ${libs} ${bin}/test_corpus TESTS:)
endforeach()
run_test(refuses 68000 ${DIST}/Libs-68020 ${bin}/test_oldcpu)
