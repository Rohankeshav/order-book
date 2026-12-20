// Contains real bugs on purpose. The CTest entries for it pass only if the
// ASan / UBSan report shows up in the output. See tests/CMakeLists.txt.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <vector>

namespace {

// Values come from argc so the compiler can't prove the bug at compile time
// and optimise it away or warn about it.
int heap_overflow(int argc) {
    std::vector<int> values(4, 0);
    const auto index = static_cast<std::size_t>(argc + 2);  // argc == 2, so index 4
    return values.data()[index];                            // one past the end
}

int signed_overflow(int argc) {
    int value = std::numeric_limits<int>::max() - 1;
    value += argc;  // argc == 2, so this overflows
    return value;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: sanitizer_check heap-overflow|signed-overflow\n");
        return EXIT_FAILURE;
    }
    int result = 0;
    if (std::strcmp(argv[1], "heap-overflow") == 0) {
        result = heap_overflow(argc);
    } else if (std::strcmp(argv[1], "signed-overflow") == 0) {
        result = signed_overflow(argc);
    } else {
        std::fprintf(stderr, "unknown check: %s\n", argv[1]);
        return EXIT_FAILURE;
    }
    std::printf("bug was not caught (result %d)\n", result);
    return EXIT_SUCCESS;
}
