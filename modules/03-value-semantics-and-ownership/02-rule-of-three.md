# Rule of three

> 📍 [Module 03 · Value Semantics, Move & Ownership](README.md) · ← [Copy constructor & copy assignment](01-copy-constructor-and-assignment.md) · [Avoiding copies](03-avoiding-copies.md) →

https://www.youtube.com/watch?v=bvCEqS4S0sg&list=PLvv0ScY6vfd8j-tlhYVPYgiIyXduu6m-L&index=40

- **Rule of Three**: If a class requires a custom destructor, copy constructor, or copy assignment operator, it likely needs all three. This rule is essential for managing resources properly, especially memory, in C++.
- **Destructor**: The destructor is responsible for releasing resources when an object is no longer needed. Custom destructors are necessary when a class manages dynamic memory (e.g., using `new`).
- **Copy Constructor**: The copy constructor defines how a new object is created as a copy of an existing object. A custom copy constructor is needed to perform a deep copy when a class contains pointers to dynamically allocated memory. Without a custom copy constructor, a shallow copy would occur, leading to issues like double deletion.
- **Copy Assignment Operator**: ==The copy assignment operator defines how the content of an existing object is replaced with the content of another existing object.== Similar to the copy constructor, a custom copy assignment operator is required for deep copying to avoid shallow copies and related problems.
- **Law of the Big Two**: This lesser-known rule states that if a class requires either a custom copy constructor or a custom copy assignment operator, it likely needs both. This is because if you need to customize copying behavior in one context, you'll likely need to customize it in the other to maintain consistency and avoid unexpected behavior related to object copying.

## Worked example: a buffer that owns heap memory

The compiler-generated copy operations copy each member. For a raw owning pointer that means
**two objects point at one allocation**, and both destructors free it (double free).

```cpp
#include <algorithm>
#include <cstddef>
#include <utility>

class Buffer {
public:
    explicit Buffer(std::size_t n) : size_{n}, data_{new unsigned char[n]{}} {}

    ~Buffer() { delete[] data_; }                         // 1. destructor

    Buffer(const Buffer& other)                           // 2. copy constructor (deep copy)
        : size_{other.size_}, data_{new unsigned char[other.size_]} {
        std::copy_n(other.data_, size_, data_);
    }

    Buffer& operator=(const Buffer& other) {              // 3. copy assignment
        if (this != &other) {
            Buffer tmp{other};                            // copy first: strong exception guarantee
            swap(tmp);                                    // then commit with a no-throw swap
        }
        return *this;
    }

    void swap(Buffer& o) noexcept {
        std::swap(size_, o.size_);
        std::swap(data_, o.data_);
    }

    std::size_t size() const noexcept { return size_; }

private:
    std::size_t    size_;
    unsigned char* data_;
};
```

**Why copy-then-swap?** If `new` throws in the copy, `*this` is untouched. Writing
`delete[] data_; data_ = new ...` leaves a dangling pointer when the allocation fails.

## Where this leads

| Rule | When | Members you write |
|------|------|-------------------|
| Rule of 0 | Members are already RAII types (`std::vector`, `std::unique_ptr`) | none |
| Rule of 3 | You manage a resource by hand, C++98 style | dtor, copy ctor, copy assign |
| Rule of 5 | Same, plus you want cheap moves | + move ctor, move assign ([Rule of five](07-rule-of-five.md)) |

> **Trainer's note:** in production code, aim for the **Rule of 0**. Replace `unsigned char*` with
> `std::unique_ptr<unsigned char[]>` or `std::vector<unsigned char>` and all five special members
> come out right. Write the Rule of 3/5 by hand only in the one small class whose job is owning
> that resource. In kernel terms, that class plays the part of `kfree()` paired with `kmalloc()`:
> one place, one owner.

---

> 📍 [Module 03 · Value Semantics, Move & Ownership](README.md) · ← [Copy constructor & copy assignment](01-copy-constructor-and-assignment.md) · [Avoiding copies](03-avoiding-copies.md) →
