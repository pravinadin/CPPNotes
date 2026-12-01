// Lab 03: ownership. (a) UniqueFd: a move-only RAII wrapper around a POSIX fd.
// (b) PacketBuffer: Rule of Five by hand, with an allocation counter that proves moves don't allocate.
// (c) shared_ptr/weak_ptr: break an ownership cycle.
#include <cassert>
#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>
#include <fcntl.h>
#include <unistd.h>

class UniqueFd {
public:
    UniqueFd() noexcept = default;
    explicit UniqueFd(int fd) noexcept : fd_{fd} {}
    ~UniqueFd() { reset(); }
    UniqueFd(const UniqueFd&) = delete;
    UniqueFd& operator=(const UniqueFd&) = delete;
    UniqueFd(UniqueFd&& o) noexcept : fd_{std::exchange(o.fd_, -1)} {}
    UniqueFd& operator=(UniqueFd&& o) noexcept {
        if (this != &o) reset(std::exchange(o.fd_, -1));
        return *this;
    }
    int get() const noexcept { return fd_; }
    explicit operator bool() const noexcept { return fd_ >= 0; }
    int release() noexcept { return std::exchange(fd_, -1); }
    void reset(int fd = -1) noexcept {
        if (fd_ >= 0) ::close(fd_);
        fd_ = fd;
    }
private:
    int fd_ = -1;
};

static bool fd_is_open(int fd) { return ::fcntl(fd, F_GETFD) != -1 || errno != EBADF; }

static int g_allocs = 0;

class PacketBuffer {
public:
    explicit PacketBuffer(std::size_t cap) : cap_{cap}, data_{alloc(cap)} {}
    ~PacketBuffer() { delete[] data_; }

    PacketBuffer(const PacketBuffer& o) : cap_{o.cap_}, len_{o.len_}, data_{alloc(o.cap_)} {
        std::memcpy(data_, o.data_, len_);
    }
    PacketBuffer& operator=(const PacketBuffer& o) {
        if (this != &o) { PacketBuffer tmp{o}; swap(tmp); }     // copy and swap
        return *this;
    }
    // noexcept matters: std::vector moves elements on reallocation ONLY if the move
    // constructor is noexcept; otherwise it copies, to keep the strong guarantee.
    PacketBuffer(PacketBuffer&& o) noexcept
        : cap_{std::exchange(o.cap_, 0)}, len_{std::exchange(o.len_, 0)},
          data_{std::exchange(o.data_, nullptr)} {}
    PacketBuffer& operator=(PacketBuffer&& o) noexcept {
        PacketBuffer tmp{std::move(o)};
        swap(tmp);
        return *this;
    }
    void swap(PacketBuffer& o) noexcept {
        std::swap(cap_, o.cap_); std::swap(len_, o.len_); std::swap(data_, o.data_);
    }
    bool append(const void* p, std::size_t n) {
        if (len_ + n > cap_) return false;
        std::memcpy(data_ + len_, p, n);
        len_ += n;
        return true;
    }
    std::size_t size() const noexcept { return len_; }
    const unsigned char* data() const noexcept { return data_; }
private:
    static unsigned char* alloc(std::size_t n) { ++g_allocs; return new unsigned char[n]; }
    std::size_t cap_ = 0, len_ = 0;
    unsigned char* data_ = nullptr;
};
static_assert(std::is_nothrow_move_constructible_v<PacketBuffer>);

// (c) A neighbor table entry and the interface it hangs off.
struct Interface;
struct Neighbor {
    std::weak_ptr<Interface> dev;   // weak: a neighbor doesn't keep its interface alive
};
struct Interface {
    std::vector<std::shared_ptr<Neighbor>> neighbors;
};

int main() {
    int raw;
    {
        UniqueFd fd{::open("/dev/null", O_RDONLY | O_CLOEXEC)};
        assert(fd);
        raw = fd.get();
        UniqueFd moved = std::move(fd);       // ownership moves; no double close
        assert(!fd && moved.get() == raw);
    }
    assert(!fd_is_open(raw));                 // closed exactly once, at scope exit

    PacketBuffer a{1500};
    const char hdr[] = "ETH|IP|UDP";
    assert(a.append(hdr, sizeof hdr));
    int before = g_allocs;
    PacketBuffer b = std::move(a);            // steals the pointer: no allocation
    assert(g_allocs == before && b.size() == sizeof hdr && a.size() == 0);
    PacketBuffer c = b;                       // deep copy: one allocation
    assert(g_allocs == before + 1 && std::memcmp(c.data(), b.data(), b.size()) == 0);

    std::vector<PacketBuffer> ring;
    for (int i = 0; i < 100; ++i) ring.emplace_back(64);
    assert(g_allocs == before + 1 + 100);     // reallocation moved, didn't copy

    std::weak_ptr<Interface> watch;
    {
        auto eth0 = std::make_shared<Interface>();
        auto n = std::make_shared<Neighbor>();
        n->dev = eth0;
        eth0->neighbors.push_back(n);
        watch = eth0;
        assert(!watch.expired());
        if (auto dev = n->dev.lock()) assert(dev->neighbors.size() == 1);
    }
    assert(watch.expired());                  // no cycle, so everything was freed
    std::puts("lab03: all checks passed");
}
