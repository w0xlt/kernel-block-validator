#include "kernel_validation.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

static std::string usage() {
    return
R"(Usage: kernel_validate [--hex PATH] [--datadir PATH]

Reads a serialized block (hex) from file and validates it with libbitcoinkernel.

Options:
  --hex PATH      File containing the full block hex (default: ./candidate_block.hex)
  --datadir PATH  Bitcoin datadir holding chainstate/ and blocks/index/ (default: platform-specific)
)";
}

static std::string read_file_trim_ws(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open hex file: " + path);
    std::ostringstream ss; ss << f.rdbuf();
    std::string s = ss.str();
    // remove all ASCII whitespace (space, \n, \r, \t, etc)
    s.erase(std::remove_if(s.begin(), s.end(),
                           [](unsigned char c){ return std::isspace(c); }),
            s.end());
    if (s.empty()) throw std::runtime_error("hex file is empty after trimming: " + path);
    return s;
}

int main(int argc, char** argv) {
    try {
        std::string hex_path = "candidate_block.hex";
        std::string datadir;
#ifdef _WIN32
        if (const char* a = std::getenv("APPDATA")) datadir = std::string(a) + "\\Bitcoin";
        else datadir = ".";
#else
        if (const char* h = std::getenv("HOME")) datadir = std::string(h) + "/.bitcoin";
        else datadir = ".";
#endif
        // CLI
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--help" || arg == "-h") { std::cout << usage(); return 0; }
            else if (arg == "--hex" && i+1 < argc) { hex_path = argv[++i]; }
            else if (arg == "--datadir" && i+1 < argc) { datadir = argv[++i]; }
            else { std::cerr << "Unknown/incomplete option: " << arg << "\n" << usage(); return 1; }
        }

        // Read and sanitize hex (remove whitespace/newlines)
        const std::string blk_hex = read_file_trim_ws(hex_path);
        std::cout << "[info] read " << blk_hex.size() << " hex chars from " << hex_path << "\n";

        // Validate with kernel (chain inferred from datadir suffix by kernel_validation.cpp)
        kernel_block_validation(blk_hex, datadir); // emits verdict to stdout
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Fatal: " << e.what() << "\n";
        return 1;
    }
}
