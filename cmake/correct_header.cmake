# Corrects a header made by sfdc:  cmake -DINPUT=... -DOUTPUT=... -P correct_header.cmake
file(READ ${INPUT} text)

string(REPLACE "**       All Rights Reserved\n" "**   BSD 2-Clause License: see LICENSE\n" text "${text}")
if(text MATCHES "Amiga, Inc|All Rights Reserved")
    message(FATAL_ERROR "${INPUT} has a copyright notice that is not ours")
endif()
file(WRITE ${OUTPUT} "${text}")
