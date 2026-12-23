# Tests of the Amiga build, under volamos. They have the names of the build and the CPU
# they run on: `ctest --preset amiga -R 68020-on-68060` runs one set. The programs are
# found when ctest runs, so that this can be on another system than the build.
set(VOLAMOS volamos CACHE STRING "The volamos command")
set(HOST_CLIENT ${PROJECT_SOURCE_DIR}/build/host/host_client CACHE STRING
    "host_client of the host build, which exchanges files with the Amiga build")

set(TESTS ${PROJECT_SOURCE_DIR}/tests)
set(EXPECT ${PROJECT_SOURCE_DIR}/cmake/expect.cmake)

add_test(NAME vectors COMMAND python3 ${TESTS}/check_vectors.py ${SFD} ${TESTS}/test_library.c)

# xpkmaster.library beside the others, and beside the XPK packer without lz4.library.
foreach(cpu 68000 68020)
    set(bin ${PROJECT_BINARY_DIR}/${cpu})
    set(alone ${bin}/no-library)
    add_custom_command(
        OUTPUT ${bin}/xpkmaster.library ${alone}/xpkmaster.library ${alone}/compressors/xpkLZ04.library
        COMMAND ${CMAKE_COMMAND} -E make_directory ${alone}/compressors
        COMMAND ${CMAKE_COMMAND} -E copy ${XPK}/xpkmaster.library ${bin}/
        COMMAND ${CMAKE_COMMAND} -E copy ${XPK}/xpkmaster.library ${alone}/
        COMMAND ${CMAKE_COMMAND} -E copy ${bin}/compressors/xpkLZ04.library ${alone}/compressors/
        DEPENDS xpk-${cpu} ${XPK}/xpkmaster.library
        VERBATIM)
    add_custom_target(copies-${cpu} ALL
        DEPENDS ${bin}/xpkmaster.library ${alone}/xpkmaster.library ${alone}/compressors/xpkLZ04.library)
endforeach()

# run_test(NAME [RC code] [LIBS dir] [PLAIN] COMMAND program [argument...])
# Uses `cpu`, `run`, `bin` and `work`. The program has a caller stack of 4 KB, and
# without PLAIN its memory use is checked.
function(run_test name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "PLAIN" "RC;LIBS" "COMMAND")
    if(NOT arg_LIBS)
        set(arg_LIBS ${bin})
    endif()
    set(command ${VOLAMOS} --cpu ${run} --libs-dir ${arg_LIBS} -V WORK:${work} -V TESTS:${TESTS}
                --cwd WORK: --stack 4096)
    if(NOT arg_PLAIN)
        list(APPEND command --sanitize --sanitize-lowmem --sanitize-wild --dirty-heap)
    endif()
    list(APPEND command ${arg_COMMAND})
    if(arg_RC)
        set(command cmake -DRC=${arg_RC} -P ${EXPECT} -- ${command})
    endif()
    add_test(NAME ${cpu}-on-${run}.${name} COMMAND ${command} WORKING_DIRECTORY ${work})
endfunction()

# host_test(NAME COMMAND...)
function(host_test name)
    add_test(NAME ${cpu}-on-${run}.${name} COMMAND ${ARGN} WORKING_DIRECTORY ${work})
endfunction()

# after(NAME OTHER...): NAME needs the files of the others.
function(after name)
    list(TRANSFORM ARGN PREPEND ${cpu}-on-${run}.)
    set_tests_properties(${cpu}-on-${run}.${name} PROPERTIES DEPENDS "${ARGN}")
endfunction()

# The 68020 build must also run on a 68040 and a 68060.
foreach(pair 68000/68000 68020/68020 68020/68040 68020/68060)
    string(REPLACE "/" ";" pair ${pair})
    list(GET pair 0 cpu)
    list(GET pair 1 run)
    set(bin ${PROJECT_BINARY_DIR}/${cpu})
    set(work ${PROJECT_BINARY_DIR}/run/${cpu}-on-${run})
    file(MAKE_DIRECTORY ${work})

    run_test(library COMMAND ${bin}/test_library)
    # The fixed files, which tools/make_corpus.py made.
    run_test(corpus COMMAND ${bin}/test_corpus TESTS:)

    # Through the real xpkmaster.library, then with lz4.library missing.
    run_test(xpk-checked COMMAND ${bin}/test_xpk sanitized)
    run_test(xpk PLAIN COMMAND ${bin}/test_xpk)
    run_test(xpk-no-library PLAIN LIBS ${bin}/no-library COMMAND ${bin}/test_xpk missing)

    # Started as a program, the library does nothing.
    run_test(execute PLAIN RC 255 COMMAND ${bin}/lz4.library)

    # The host and the Amiga read each other's files.
    host_test(host-writes ${HOST_CLIENT} write host.lz4)
    run_test(amiga-reads COMMAND ${bin}/test_library read host.lz4)
    run_test(amiga-writes COMMAND ${bin}/test_library write amiga.lz4)
    host_test(host-reads ${HOST_CLIENT} read amiga.lz4)
    after(amiga-reads host-writes)
    after(host-reads amiga-writes)
endforeach()

# The 68020 build on a 68000: neither library opens, and nothing crashes.
set(cpu 68020)
set(run 68000)
set(bin ${PROJECT_BINARY_DIR}/68020)
set(work ${PROJECT_BINARY_DIR}/run/68020-on-68000)
file(MAKE_DIRECTORY ${work})
run_test(refuses PLAIN COMMAND ${PROJECT_BINARY_DIR}/68000/test_oldcpu)

# Also for slow machines.
get_property(tests DIRECTORY PROPERTY TESTS)
set_tests_properties(${tests} PROPERTIES TIMEOUT 3000)
