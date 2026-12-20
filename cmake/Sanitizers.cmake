# ob_enable_sanitizers()
#
# Adds AddressSanitizer and UndefinedBehaviorSanitizer to Debug builds only.
# Release builds stay uninstrumented because sanitizers slow code down by
# roughly 2x and would make benchmark numbers meaningless.
#
# The generator expressions mean this also works with multi-config generators
# (Visual Studio, Ninja Multi-Config), where the build type is picked at build
# time rather than configure time.
function(ob_enable_sanitizers)
    if(NOT OB_ENABLE_SANITIZERS)
        return()
    endif()
    if(MSVC)
        message(STATUS "Sanitizers: skipped (only GCC and Clang are configured)")
        return()
    endif()

    set(sanitizer_flags
        -fsanitize=address,undefined
        # Abort on the first UBSan report instead of printing and carrying on,
        # so a test that triggers undefined behaviour fails rather than passes.
        -fno-sanitize-recover=all
        # Keeps stack traces in sanitizer reports readable.
        -fno-omit-frame-pointer)

    add_compile_options("$<$<CONFIG:Debug>:${sanitizer_flags}>")
    add_link_options("$<$<CONFIG:Debug>:-fsanitize=address,undefined>")
    message(STATUS "Sanitizers: ASan + UBSan enabled for Debug builds")
endfunction()
