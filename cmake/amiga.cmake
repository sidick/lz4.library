# lz4.library, xpkLZ04.library, their tests and the release archive.

# The targets set the CPU, FPU and C library themselves.
foreach(var M68K_CPU M68K_FPU M68K_CRT)
    if(NOT "${${var}}" STREQUAL "custom")
        message(FATAL_ERROR "${var} must be \"custom\". The preset \"amiga\" sets it.")
    endif()
endforeach()

get_filename_component(TOOLCHAIN_BIN ${CMAKE_C_COMPILER} DIRECTORY)
find_program(SFDC sfdc HINTS ${TOOLCHAIN_BIN} REQUIRED)
find_program(LHA lha REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(XPK ${PROJECT_SOURCE_DIR}/third_party/xpk)
if(NOT EXISTS ${XPK}/include/xpk/xpk.h)
    message(FATAL_ERROR "The XPK headers are missing. Run tools/fetch-xpk.sh first.")
endif()

include(${PROJECT_SOURCE_DIR}/cmake/CPM-init.cmake)

set(SFD ${PROJECT_SOURCE_DIR}/library/sfd/lz4_lib.sfd)
set(GEN ${PROJECT_BINARY_DIR}/gen)
file(MAKE_DIRECTORY ${GEN}/clib ${GEN}/inline ${GEN}/proto)

# ---- Files made from the SFD ----

# The headers for programs. AmigaPorts' function writes them to include/, and the
# corrected ones, which are used and released, go to gen/.
execute_process(COMMAND sfdc RESULT_VARIABLE result OUTPUT_QUIET ERROR_QUIET)
if(NOT result MATCHES "^[0-9]+$")
    message(FATAL_ERROR "sfdc() needs ${TOOLCHAIN_BIN} in PATH")
endif()
sfdc(library/sfd/lz4_lib.sfd)
set(generated)
foreach(header clib/lz4_protos.h inline/lz4.h proto/lz4.h)
    add_custom_command(
        OUTPUT ${GEN}/${header}
        COMMAND ${CMAKE_COMMAND} -DINPUT=${PROJECT_BINARY_DIR}/include/${header} -DOUTPUT=${GEN}/${header}
                -P ${PROJECT_SOURCE_DIR}/cmake/correct_header.cmake
        DEPENDS ${PROJECT_BINARY_DIR}/include/${header} ${PROJECT_SOURCE_DIR}/cmake/correct_header.cmake
        VERBATIM)
    list(APPEND generated ${GEN}/${header})
endforeach()

# The library's side: its function table, and functions that take registers.
function(gates file mode)
    add_custom_command(
        OUTPUT ${GEN}/${file}
        COMMAND ${SFDC} -q --target=m68k-amigaos --mode=${mode} --gateprefix=gate_ --libarg=none
                -o ${GEN}/${file} ${SFD}
        DEPENDS ${SFD}
        VERBATIM)
    set(generated ${generated} ${GEN}/${file} PARENT_SCOPE)
endfunction()
gates(gates.c       gatestubs)
gates(gateproto.h   gateproto)
gates(functable.inc functable)

add_custom_command(
    OUTPUT ${GEN}/lz4.doc
    COMMAND ${Python3_EXECUTABLE} tools/make_autodoc.py ${SFD} autodocs/lz4.txt ${GEN}/lz4.doc
    DEPENDS tools/make_autodoc.py ${SFD} autodocs/lz4.txt
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    VERBATIM)
add_custom_target(generated ALL DEPENDS ${generated} ${GEN}/lz4.doc)

# ---- The libraries ----

set(CLIENT_INCLUDES ${LZ4_INCLUDES} ${PROJECT_SOURCE_DIR}/library ${GEN})
set(WARNINGS -Wall -Wextra)
# The 68020 build must also run on a 68060, which lacks the 64-bit multiply.
set(FLAGS_68020 -m68020-60 -msoft-float)
set(FLAGS_68000 -m68000 -msoft-float)

# objects(NAME SOURCE... OPTIONS OPTION...)
function(objects name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;OPTIONS")
    add_library(${name} OBJECT ${arg_SOURCES})
    target_include_directories(${name} PRIVATE ${CLIENT_INCLUDES})
    target_compile_options(${name} PRIVATE -O2 -fomit-frame-pointer ${WARNINGS} ${arg_OPTIONS})
    add_dependencies(${name} generated)
endfunction()

# amiga_library(TARGET FILE CPU OBJECTS...): the objects are linked in this order.
function(amiga_library target file cpu)
    list(TRANSFORM ARGN REPLACE "(.+)" "$<TARGET_OBJECTS:\\1>")
    add_executable(${target} ${ARGN})
    cmake_path(GET file PARENT_PATH dir)
    cmake_path(GET file FILENAME name)
    set(map ${PROJECT_BINARY_DIR}/${file}.map)
    set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C OUTPUT_NAME ${name}
        RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/${dir})
    target_link_options(${target} PRIVATE ${FLAGS_${cpu}} -nostartfiles -Wl,-Map,${map})
    target_link_libraries(${target} PRIVATE -lgcc -lc -lgcc)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -DMAP=${map} -DLIBRARY=$<TARGET_FILE:${target}>
                -P ${PROJECT_SOURCE_DIR}/cmake/check_map.cmake
        VERBATIM)
endfunction()

# It has a malloc() of its own. Nothing calls it, but it would link newlib's.
set_source_files_properties(upstream/xxhash.c PROPERTIES
    COMPILE_OPTIONS "-Dmalloc=LZ4_malloc;-Dfree=LZ4_free")

# Both are released.
foreach(cpu 68000 68020)
    set(flags ${FLAGS_${cpu}})
    # The files with a library's init are for any CPU, so that it can check for its own.
    set(init -m68000)
    if(NOT cpu STREQUAL "68000")
        list(APPEND init -DNEEDS_68020)
    endif()

    # The codec keeps its large tables off the caller's stack, which may be 4 KB.
    # XXH_FORCE_MEMORY_ACCESS=0 is safe on a 68000, and on a 68020 its checksums
    # take 16% fewer cycles than with the default.
    set(options -DLZ4_HEAPMODE=1 -DLZ4HC_HEAPMODE=1 -DLZ4F_HEAPMODE=1 -DLZ4_USER_MEMORY_FUNCTIONS=1
                -DLZ4_DISABLE_DEPRECATE_WARNINGS -DLZ4C_NO_STDLIB -DXXH_NO_LONG_LONG
                -DXXH_FORCE_MEMORY_ACCESS=0)
    if(cpu STREQUAL "68000")
        # It faults on word access to odd addresses: go through memcpy.
        list(APPEND options -DLZ4_FORCE_MEMORY_ACCESS=0)
    endif()

    # noexec.c first: it is what runs if the file is executed.
    objects(init-${cpu} SOURCES library/noexec.c library/lib_main.c OPTIONS ${init} ${options})
    objects(gates-${cpu} SOURCES ${GEN}/gates.c OPTIONS ${flags} ${options})
    objects(core-${cpu} SOURCES core/lz4core.c ${LZ4_SOURCES} OPTIONS ${flags} ${options})
    amiga_library(lz4-${cpu} ${cpu}/lz4.library ${cpu} init-${cpu} gates-${cpu} core-${cpu})

    # The XPK packer.
    objects(xpk-init-${cpu} SOURCES library/noexec.c xpk/xpk_main.c OPTIONS ${init} -DLZ4_DISABLE_DEPRECATE_WARNINGS)
    target_include_directories(xpk-init-${cpu} PRIVATE ${XPK}/include)
    amiga_library(xpk-${cpu} ${cpu}/compressors/xpkLZ04.library ${cpu} xpk-init-${cpu})
endforeach()

# ---- Programs that use them ----

# client(TARGET CPU SOURCE)
function(client target cpu source)
    add_executable(${target}-${cpu} ${source})
    set_target_properties(${target}-${cpu} PROPERTIES OUTPUT_NAME ${target}
        RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/${cpu})
    target_include_directories(${target}-${cpu} PRIVATE ${CLIENT_INCLUDES} ${XPK}/include)
    target_compile_options(${target}-${cpu} PRIVATE -O2 ${FLAGS_${cpu}} ${WARNINGS} -DLZ4_DISABLE_DEPRECATE_WARNINGS)
    target_link_options(${target}-${cpu} PRIVATE ${FLAGS_${cpu}})
    add_dependencies(${target}-${cpu} generated)
endfunction()

foreach(cpu 68000 68020)
    foreach(test test_library test_xpk test_corpus)
        client(${test} ${cpu} tests/${test}.c)
    endforeach()
endforeach()
# One of each is enough, as they run anywhere. See tools/bench.py for the benchmark.
client(bench 68000 tests/bench.c)
client(test_oldcpu 68000 tests/test_oldcpu.c)

# ---- The release archive ----

# `cmake --install` makes its directory, and the target "dist" packs it.
set(DISTNAME lz4_library)
foreach(cpu 68000 68020)
    foreach(target lz4 xpk)
        get_target_property(name ${target}-${cpu} OUTPUT_NAME)
        set(file ${PROJECT_BINARY_DIR}/stripped/${cpu}/${name})
        add_custom_command(
            OUTPUT ${file}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${PROJECT_BINARY_DIR}/stripped/${cpu}
            COMMAND ${CMAKE_STRIP} -o ${file} $<TARGET_FILE:${target}-${cpu}>
            DEPENDS ${target}-${cpu}
            VERBATIM)
        list(APPEND stripped ${file})
    endforeach()
    install(PROGRAMS ${PROJECT_BINARY_DIR}/stripped/${cpu}/lz4.library DESTINATION Libs-${cpu})
    install(PROGRAMS ${PROJECT_BINARY_DIR}/stripped/${cpu}/xpkLZ04.library DESTINATION Libs-${cpu}/compressors)
endforeach()
add_custom_target(stripped ALL DEPENDS ${stripped})

install(FILES upstream/lz4.h upstream/lz4hc.h upstream/lz4frame.h DESTINATION Developer/include)
foreach(header clib/lz4_protos.h inline/lz4.h proto/lz4.h)
    cmake_path(GET header PARENT_PATH dir)
    install(FILES ${GEN}/${header} DESTINATION Developer/include/${dir})
endforeach()
install(FILES ${SFD} DESTINATION Developer/sfd)
install(FILES ${GEN}/lz4.doc DESTINATION Developer/autodocs)
install(FILES docs/benchmarks.md DESTINATION Docs)
install(FILES LICENSE release/README.txt release/${DISTNAME}.readme DESTINATION .)
install(FILES upstream/LICENSE DESTINATION . RENAME LICENSE-LZ4)

set(DIST ${PROJECT_BINARY_DIR}/dist)
add_custom_target(dist
    COMMAND ${CMAKE_COMMAND} -E rm -rf ${DIST}
    COMMAND ${CMAKE_COMMAND} --install ${PROJECT_BINARY_DIR} --prefix ${DIST}/${DISTNAME}
    COMMAND ${CMAKE_COMMAND} -E copy ${PROJECT_SOURCE_DIR}/release/${DISTNAME}.readme ${DIST}
    COMMAND ${CMAKE_COMMAND} -E chdir ${DIST} ${LHA} aq ${DISTNAME}.lha ${DISTNAME}
    COMMAND ${LHA} l ${DIST}/${DISTNAME}.lha
    VERBATIM)
add_dependencies(dist generated stripped)

include(cmake/amiga_tests.cmake)
