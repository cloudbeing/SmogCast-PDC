// Build: g++ -O2 -std=c++17 -o io_probe bench/io_probe.cpp ; run: ./io_probe dataset/data_S/hourly_forcing.csv
// Splits the cost of reading hourly_forcing.csv: fgets only (text / binary mode) vs fgets + strtod.
#include <chrono>
#include <cstdio>
#include <cstdlib>
int main(int argc, char** argv) {
    auto now = [] { return std::chrono::steady_clock::now(); };
    auto secs = [](auto a, auto b) { return std::chrono::duration<double>(b - a).count(); };
    const char* modes[2] = {"r", "rb"};
    for (const char* m : modes) {
        FILE* f = std::fopen(argv[1], m); char buf[512]; long n = 0;
        auto t0 = now(); while (std::fgets(buf, sizeof buf, f)) ++n; auto t1 = now(); std::fclose(f);
        std::printf("fgets only, mode %-2s: %.3f s (%ld lines)\n", m, secs(t0, t1), n);
    }
    FILE* f = std::fopen(argv[1], "r"); char buf[512]; double sum = 0;
    std::fgets(buf, sizeof buf, f);
    auto t0 = now();
    while (std::fgets(buf, sizeof buf, f)) { char* p = buf;
        for (int k = 0; k < 3; ++k) { std::strtol(p, &p, 10); ++p; }
        for (int k = 0; k < 5; ++k) { sum += std::strtod(p, &p); ++p; } }
    auto t1 = now(); std::fclose(f);
    std::printf("fgets + strtol/strtod, mode r: %.3f s (checksum %.1f)\n", secs(t0, t1), sum);
}
