// Amdahl's law: speedup(N) = 1 / ((1 - p) + p / N), p = parallel fraction.
#include <cstdio>

constexpr double speedup(double p, int n) { return 1.0 / ((1.0 - p) + p / n); }

int main() {
    const double fractions[] = {0.50, 0.90, 0.95, 0.99};
    const int cores[] = {1, 2, 4, 8, 16, 64, 1024};
    std::printf("%-8s", "p \\ N");
    for (int n : cores) std::printf("%8d", n);
    std::printf("%10s\n", "limit");
    for (double p : fractions) {
        std::printf("%-8.2f", p);
        for (int n : cores) std::printf("%8.2f", speedup(p, n));
        std::printf("%10.1f\n", 1.0 / (1.0 - p));   // N -> infinity
    }
    static_assert(speedup(0.95, 1) == 1.0);
}
