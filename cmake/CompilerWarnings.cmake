# ob_set_warnings(<target>)
#
# Turns on a strict warning set for one of our own targets. Third-party code
# (GoogleTest) is deliberately not passed through this, because we can't fix
# warnings in code we don't own.
function(ob_set_warnings target)
    set(common_warnings
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
        -Wconversion
        -Wsign-conversion
        -Wold-style-cast
        -Wcast-align
        -Wnon-virtual-dtor
        -Woverloaded-virtual
        -Wnull-dereference
        -Wdouble-promotion
        -Wfloat-equal
        -Wimplicit-fallthrough
        -Wformat=2)

    set(gcc_only_warnings
        -Wduplicated-cond
        -Wduplicated-branches
        -Wlogical-op
        -Wuseless-cast)

    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        target_compile_options(${target} PRIVATE ${common_warnings} ${gcc_only_warnings})
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(${target} PRIVATE ${common_warnings})
    elseif(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    endif()

    if(OB_WARNINGS_AS_ERRORS)
        if(MSVC)
            target_compile_options(${target} PRIVATE /WX)
        else()
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()
