// Tiny STREAM-style triad to estimate sustainable memory bandwidth for the
// performance model (a[i] = b[i] + s*c[i], 3 arrays x 8 bytes per element).
// Build: g++ -O2 -o membw bench/membw.cpp
#include <chrono>
#include <cstdio>
#include <vector>
int main() {
    const size_t n = 40'000'000;                 // 3 x 320 MB, far larger than cache
    std::vector<double> a(n, 0.0), b(n, 1.0), c(n, 2.0);
    double best = 1e30;
    for (int rep = 0; rep < 5; ++rep) {
        auto t0 = std::chrono::steady_clock::now();
        for (size_t i = 0; i < n; ++i) a[i] = b[i] + 3.0 * c[i];
        double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        if (t < best) best = t;
    }
    std::printf("triad best time %.4f s, bandwidth %.2f GB/s (check %.1f)\n",
                best, 3.0 * 8 * n / best / 1e9, a[n / 2]);
}
