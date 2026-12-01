// Lab 04: the same driver interface two ways: a C-style ops table (as in the
// kernel's struct net_device_ops) and a C++ abstract base class. Compare layout and dispatch.
#include <cassert>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

// ---- C style: explicit function-pointer table + container_of-style downcast ----
struct c_netdev;
struct c_netdev_ops {
    int (*open)(c_netdev*);
    int (*xmit)(c_netdev*, const void* pkt, unsigned len);
};
struct c_netdev {
    const c_netdev_ops* ops;    // this IS a hand-written vptr
    const char* name;
    unsigned long tx_bytes;
};
struct c_loopback { c_netdev dev; int opened; };          // "derived" embeds "base" first

static int lo_open(c_netdev* d) { reinterpret_cast<c_loopback*>(d)->opened = 1; return 0; }
static int lo_xmit(c_netdev* d, const void*, unsigned len) { d->tx_bytes += len; return 0; }
static const c_netdev_ops lo_ops = {lo_open, lo_xmit};    // one shared table, like a vtable

// ---- C++ style: the compiler builds the table and the vptr for you ----
class NetDevice {
public:
    explicit NetDevice(std::string name) : name_{std::move(name)} {}
    virtual ~NetDevice() = default;                     // REQUIRED: deleted through a base pointer
    NetDevice(const NetDevice&) = delete;               // polymorphic types: no slicing copies
    NetDevice& operator=(const NetDevice&) = delete;

    virtual int open() = 0;
    int xmit(const void* pkt, unsigned len) {           // non-virtual interface (NVI) idiom:
        int rc = do_xmit(pkt, len);                     // the base enforces the accounting
        if (rc == 0) tx_bytes_ += len;
        return rc;
    }
    unsigned long tx_bytes() const { return tx_bytes_; }
    const std::string& name() const { return name_; }
private:
    virtual int do_xmit(const void* pkt, unsigned len) = 0;
    std::string name_;
    unsigned long tx_bytes_ = 0;
};

class Loopback final : public NetDevice {               // final lets the compiler devirtualize
public:
    Loopback() : NetDevice{"lo"} {}
    int open() override { opened_ = true; return 0; }
    bool opened() const { return opened_; }
private:
    int do_xmit(const void*, unsigned) override { return 0; }
    bool opened_ = false;
};

class Dummy final : public NetDevice {
public:
    Dummy() : NetDevice{"dummy0"} {}
    int open() override { return 0; }
private:
    int do_xmit(const void*, unsigned len) override { return len > 1500 ? -1 : 0; }  // MTU check
};

int main() {
    c_loopback lo{{&lo_ops, "lo", 0}, 0};
    lo.dev.ops->open(&lo.dev);
    lo.dev.ops->xmit(&lo.dev, "x", 100);
    assert(lo.opened && lo.dev.tx_bytes == 100);

    std::vector<std::unique_ptr<NetDevice>> devs;
    devs.push_back(std::make_unique<Loopback>());
    devs.push_back(std::make_unique<Dummy>());
    char pkt[9000] = {};
    for (auto& d : devs) {
        d->open();
        d->xmit(pkt, 1000);
        d->xmit(pkt, 9000);   // Dummy rejects it: over the MTU
    }
    assert(devs[0]->tx_bytes() == 10000);
    assert(devs[1]->tx_bytes() == 1000);

    // The cost of polymorphism, in bytes: one vptr per object.
    struct NoVirt { int x; };
    struct WithVirt { virtual ~WithVirt() = default; int x; };
    std::printf("sizeof NoVirt=%zu WithVirt=%zu (vptr + padding)\n", sizeof(NoVirt), sizeof(WithVirt));
    static_assert(sizeof(WithVirt) == sizeof(void*) + sizeof(void*));   // vptr + int padded to 8 (LP64)

    // dynamic_cast: the checked downcast (needs RTTI; returns nullptr on mismatch)
    assert(dynamic_cast<Loopback*>(devs[0].get()) != nullptr);
    assert(dynamic_cast<Loopback*>(devs[1].get()) == nullptr);
    std::puts("lab04: all checks passed");
}
