# The library has its own memory functions: newlib's must not be linked in.
file(STRINGS ${MAP} found REGEX "libc_a-(malloc|impure)")
if(found)
    file(REMOVE ${LIBRARY})
    list(JOIN found "\n" found)
    message(FATAL_ERROR "newlib's malloc was linked in:\n${found}")
endif()
