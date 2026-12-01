// Sanitizer drill. Each mode contains ONE deliberate bug. Build with the sanitizer flags in
// the README, run `./bugs <mode>`, and read the report before you look at the code.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <climits>
#include <thread>

int heap_overflow() {
    int* a = new int[8];
    int x = a[8];                 // reads one past the end
    delete[] a;
    return x;
}

int* dangling() {
    int* p = new int{42};
    delete p;
    return p;
}

int signed_overflow(int v) { return v + 1; }   // UB when v == INT_MAX

int racy_counter() {
    int counter = 0;              // shared, not atomic, no lock
    std::thread t1{[&] { for (int i = 0; i < 100000; ++i) ++counter; }};
    std::thread t2{[&] { for (int i = 0; i < 100000; ++i) ++counter; }};
    t1.join(); t2.join();
    return counter;
}

void* volatile leak_sink;      // volatile: the optimizer can't delete the malloc

int main(int argc, char** argv) {
    const char* m = argc > 1 ? argv[1] : "";
    if (!std::strcmp(m, "overflow")) return heap_overflow();
    if (!std::strcmp(m, "uaf"))      return *dangling();
    if (!std::strcmp(m, "ub"))       return signed_overflow(INT_MAX) == INT_MIN;
    if (!std::strcmp(m, "race"))     return racy_counter() != 200000;
    if (!std::strcmp(m, "leak"))     { leak_sink = std::malloc(64); leak_sink = nullptr; return 0; }
    std::puts("usage: bugs overflow|uaf|ub|race|leak");
}
