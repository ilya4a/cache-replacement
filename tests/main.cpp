#include "checks.hpp"

#include <exception>
#include <iostream>
#include <string_view>

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: bufcache_tests <buffer_cache|experiment_code>\n";
        return 2;
    }

    const std::string_view suite = argv[1];
    try {
        if (suite == "buffer_cache") {
            check_buffer_cache();
        } else if (suite == "experiment_code") {
            check_experiment_code();
        } else {
            std::cerr << "Unknown test suite: " << suite << '\n';
            return 2;
        }
    } catch (const std::exception& error) {
        std::cerr << suite << ": " << error.what() << '\n';
        return 1;
    }
}
