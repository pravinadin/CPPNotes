# C++ Summary: Core Concepts and Advanced Features

> **Origin:** imported verbatim from the `CppSummary` document in the claude.ai "CPP" project. The text below is unchanged.
>
> ⚠️ **Errata (trainer's corrections).** A few code samples lost their `[...]` subscripts somewhere upstream. Read them as follows:
> - *Dynamic Memory Allocation* example: `int* intArray = new int;` should be **`new int[10]`**. As written, the loop writes past a single `int`
>   (heap overflow) and `delete[]` on a non-array `new` is undefined behaviour. The "first element" line should print **`intArray[0]`**, not `intArray` (which prints the address).
> - *Command Line Arguments* example: the program name is **`argv[0]`**, not `argv` (printing `argv` prints a pointer). The same fix applies to the `Usage:` line and to the sentence "`argv` is typically the program's name".
>
> For the curriculum version of these topics, see [Module 01](../modules/01-language-fundamentals/README.md), [Module 03](../modules/03-value-semantics-and-ownership/README.md) and [Module 08](../modules/08-stl/README.md).

Hello C++ enthusiasts! As your C++ trainer, I'm thrilled to provide a comprehensive summary of the foundational and advanced C++ concepts covered in our recent discussions and sources. This overview is designed to deepen your understanding of C++ programming, from memory management to object-oriented principles and the powerful Standard Template Library (STL).

***

### C++ Mastery: Core Concepts and Advanced Features

The provided materials offer a rich exploration of C++ programming, emphasizing practical usage, design principles, and modern C++ features. Key themes include object-oriented programming with classes, efficient memory management using pointers and smart pointers, and leveraging the Standard Template Library for robust and high-performance applications.

***

### 1. C++ Fundamentals

#### Memory and Addresses
In C++, every variable resides at a specific memory location. The **ampersand (`&`) operator**, often called the "address-of operator," is used to retrieve the memory address of a variable. Memory types include your hard drive for persistent storage and **RAM (Random Access Memory)**, which serves as your working memory, enabling faster machine operation. Addresses are typically represented in hexadecimal format.

**Example:**
To see the memory address of variables `x`, `y`, `a`, `b`, and `c`:
```cpp
#include <iostream>

int main() {
    int x = 10;
    int y = 20;
    char a = 'A';
    float b = 3.14f;
    double c = 2.718;

    std::cout << "Address of x: " << &x << std::endl;
    std::cout << "Address of y: " << &y << std::endl;
    std::cout << "Address of a: " << &a << std::endl;
    std::cout << "Address of b: " << &b << std::endl;
    std::cout << "Address of c: " << &c << std::endl;

    return 0;
}
```
*(This code snippet demonstrates retrieving and printing the hexadecimal memory addresses of various variables using the `&` operator.)*

#### Scope
**Scope** in C++ defines where a variable can be used or accessed. C++ is a curly-braced language, and these braces `{}` define a **block scope**. Variables declared within a block are locally available only within that block and are "deleted" or become unavailable once the program exits that scope. This mechanism is crucial for **efficiency**, as it allows the system to reclaim memory for variables no longer needed, making room for new data.

You can reuse variable names like `x` or `i` in different scopes without conflict because each instance is distinct and local to its block.
**Global variables**, declared outside any function or class, are accessible anywhere in the program, even across multiple files. However, they are generally **avoided** in good programming practice due to potential dangers like unintended modifications across various parts of the program.

**Example:**
```cpp
#include <iostream>

int global_x = 100; // Global scope

int main() {
    int x = 7; // x in main's block scope
    std::cout << "Main's x: " << x << std::endl;
    std::cout << "Global x: " << global_x << std::endl;

    { // New block scope
        int x = 42; // New x, local to this block
        std::cout << "Inner block's x: " << x << std::endl;
    } // Inner block's x goes out of scope

    // std::cout << "Outer block's x (error if uncommented): " << x_outer << std::endl; // Error: x_outer not declared in this scope

    return 0;
}
```
*(This code illustrates how `x` can be used multiple times in different block scopes without conflict, and contrasts it with a global variable `global_x`.)*

#### Data Types
C++ is a **statically typed language**, meaning you must specify the type of data a variable will hold at compile time.
*   **Primitive (Built-in) Types:** These are fundamental data types directly supported by the language, such as `int`, `float`, `char`, `double`, and `bool`.
*   **User-Defined Types (UDTs):** These are new data types created by programmers, typically using `class` or `struct`.

#### The `const` Keyword
The `const` keyword is a qualifier that signals intent for immutability and enhances code safety, often referred to as **const correctness**.
1.  **Read-Only Variables:** Declaring a variable as `const` makes it immutable, meaning its value cannot be changed after initialization. Attempting to modify a `const` variable results in a compile-time error.
    ```cpp
    const int x = 10;
    // x = 20; // Error: assignment of read-only variable 'x'
    ```
2.  **Read-Only Function Parameters:** When used in function parameters, `const` ensures that the argument passed into the function cannot be modified by that function. This is especially useful for **pass by reference** to ensure data integrity while avoiding costly copies.
    ```cpp
    void printValue(const int& value) {
        // value = 100; // Error: assignment of read-only reference 'value'
        std::cout << value << std::endl;
    }
    ```
3.  **Const Member Functions:** When placed after the parameter list of a member function, `const` indicates that the function will not modify the object's member variables. This is crucial for preventing side effects and ensuring thread safety.
    ```cpp
    class MyClass {
        int m_value;
    public:
        void printValue() const {
            // m_value = 10; // Error: cannot assign to non-static data member within const member function
            std::cout << m_value << std::endl;
        }
    };
    ```
Additionally, `constexpr` variables are `const` variables that can be evaluated at compile time, implying `inline`.

#### Preprocessor and Macros
The **preprocessor** in C++ handles directives starting with `#` (pound symbol or hashtag) before compilation.
*   `#include`: This directive performs **textual replacement**, effectively copying and pasting the content of a specified file into the current file. This is how header files (`.hpp` or `.h`) are integrated.
*   `#define`: This macro defines symbols or function-like macros for textual replacement. For example, `#define PI 3.1415926` would replace every instance of `PI` with its defined value before compilation.
*   **Special Macros:** C++ provides built-in macros like `__LINE__` (current line number) and `__FILE__` (current file name), useful for debugging.
*   **`std::source_location` (C++20):** A more modern and type-safe alternative to traditional macros for obtaining source code location information (line, column, file name, function name).

**Example (`std::source_location`):**
*(Note: This feature requires C++20 or later. Your compiler needs to support it.)*
```cpp
#include <iostream>
#include <source_location> // Needs C++20

void myFunction(int value, std::source_location location = std::source_location::current()) {
    std::cout << "Value: " << value << std::endl;
    std::cout << "Called from file: " << location.file_name()
              << ", line: " << location.line()
              << ", function: " << location.function_name() << std::endl;
}

int main() {
    myFunction(10);
    return 0;
}
```
*(This code shows how `std::source_location` can automatically capture and provide source file information, useful for logging and debugging, replacing older macros like `__LINE__` and `__FILE__`.)*

#### Functions
Functions are fundamental blocks of code that perform specific tasks, taking inputs (parameters/arguments) and producing an output.
*   **Anatomy:** A function has a **return type**, a **name**, a list of **parameters** (which define the types of inputs it expects), and a **body** (the code that performs the work).
*   **`void` Return Type:** A function can have a `void` return type, indicating that it does not return any value.
*   **Function Signature:** Consists of the return type, function name, and its parameters. C++ allows **function overloading**, meaning multiple functions can have the same name as long as their signatures (parameters) differ.
*   **Recursion:** C++ supports recursive functions, where a function calls itself. However, excessive recursion can lead to a **stack overflow** due to limited call stack memory.

#### Pass by Value vs. Pass by Reference
How arguments are passed to functions significantly impacts efficiency and data mutation.
*   **Pass by Value:**
    *   **Mechanism:** When an argument is passed by value, the function receives a **copy** of the original data.
    *   **Mutation:** Changes made to the copy inside the function **do not affect** the original variable.
    *   **Efficiency:** This can be inefficient for large data structures, as copying takes time and memory.
    ```cpp
    #include <iostream>

    void setValueByValue(int arg) {
        std::cout << "  Inside setValue (by value) - initial arg: " << arg << std::endl;
        std::cout << "  Address of arg inside function: " << &arg << std::endl;
        arg = 9999; // Modifies the copy
        std::cout << "  Inside setValue (by value) - final arg: " << arg << std::endl;
    }

    int main() {
        int x = 42;
        std::cout << "Main - initial x: " << x << std::endl;
        std::cout << "Address of x in main: " << &x << std::endl;

        setValueByValue(x); // x is passed by value
        std::cout << "Main - x after function call: " << x << std::endl; // x remains 42
        return 0;
    }
    ```
    *(This code demonstrates that when `x` is passed by value to `setValueByValue`, a copy is made, and modifications to `arg` (the copy) do not affect the original `x`. The memory addresses of `x` and `arg` are different, proving they are separate variables.)*

*   **Pass by Reference (`&`):**
    *   **Mechanism:** The function receives a **reference** (an alias) to the original data, not a copy.
    *   **Mutation:** Changes made via the reference **do affect** the original variable.
    *   **Efficiency:** This is more efficient for large data, as it avoids the overhead of copying.
    *   **`const` Reference:** Using `const` with pass by reference (`const T&`) allows efficient passing of large data without allowing the function to modify the original, combining efficiency with safety.
    ```cpp
    #include <iostream>

    void setValueByReference(int& arg) {
        std::cout << "  Inside setValue (by reference) - initial arg: " << arg << std::endl;
        std::cout << "  Address of arg inside function: " << &arg << std::endl;
        arg = 9999; // Modifies the original x
        std::cout << "  Inside setValue (by reference) - final arg: " << arg << std::endl;
    }

    int main() {
        int x = 42;
        std::cout << "Main - initial x: " << x << std::endl;
        std::cout << "Address of x in main: " << &x << std::endl;

        setValueByReference(x); // x is passed by reference
        std::cout << "Main - x after function call: " << x << std::endl; // x is now 9999
        return 0;
    }
    ```
    *(This example shows that when `x` is passed by reference to `setValueByReference`, `arg` acts as an alias to `x`. Modifications to `arg` directly change `x`, and their memory addresses are the same.)*

***

### 2. Memory Management and Pointers

#### Pointers
A **pointer** is a variable that stores a memory address. It "points to" a location in memory where data is stored. The **dereference operator (`*`)** is used to access or modify the value at the address stored by the pointer. Thinking of memory addresses as house numbers, a pointer is a piece of paper with a house number, and dereferencing is like going to that house and looking inside.

**Example:**
```cpp
#include <iostream>

int main() {
    int x = 7; // x lives at some memory location
    int* ptr_x = &x; // ptr_x stores the address of x

    std::cout << "Value of x: " << x << std::endl;
    std::cout << "Address of x: " << &x << std::endl;
    std::cout << "Value of ptr_x (address of x): " << ptr_x << std::endl;
    std::cout << "Value at address pointed by ptr_x (dereferenced): " << *ptr_x << std::endl;

    *ptr_x = 42; // Modify the value of x through the pointer
    std::cout << "New value of x after dereferencing and assignment: " << x << std::endl;
    return 0;
}
```
*(This code demonstrates the creation of a pointer `ptr_x` to store the address of `x`, and how the dereference operator `*` can be used to read or modify the value at that address.)*

#### Dynamic Memory Allocation (`new` and `delete`)
C++ provides control over **dynamic memory allocation** using the `new` and `delete` operators, which interact with **heap memory**.
*   **Heap vs. Stack Memory:**
    *   **Stack Memory:** Used for local variables and function arguments. Memory is automatically allocated and deallocated (reclaimed) when objects enter and leave their scope.
    *   **Heap Memory:** A large pool of working memory (RAM) where you can explicitly allocate resources that persist beyond their creation scope.
*   **`new`:** Allocates memory on the heap and returns a pointer to the newly allocated object(s).
*   **`delete`:** Deallocates memory previously allocated with `new`.
*   **`delete[]`:** Used to deallocate arrays allocated with `new[]`. **It is crucial to match `new` with `delete` and `new[]` with `delete[]`** to avoid memory leaks or corruption.

**Pitfalls of Raw Pointers:** Managing raw pointers manually is prone to errors:
*   **Null Pointer Dereference:** Accessing memory through a pointer that holds `nullptr` (no valid address).
*   **Memory Leaks:** Forgetting to `delete` memory allocated with `new`, leading to unreclaimed memory.
*   **Dangling Pointers:** Pointers that still hold the address of memory that has already been deallocated.
*   **Double Free:** Attempting to `delete` the same memory block twice.

**Example:**
```cpp
#include <iostream>

int main() {
    int* single_int = new int; // Allocate a single integer on the heap
    *single_int = 100;
    std::cout << "Single int on heap: " << *single_int << std::endl;
    delete single_int; // Deallocate single integer
    single_int = nullptr; // Good practice to nullify after deletion

    int* intArray = new int; // Allocate an array of 10 integers on the heap
    for (int i = 0; i < 10; ++i) {
        intArray[i] = i * 10;
    }
    std::cout << "First element of array on heap: " << intArray << std::endl;
    delete[] intArray; // Deallocate the array
    intArray = nullptr; // Good practice to nullify after deletion

    // Example of a memory leak (if delete is omitted)
    // int* leaky_int = new int;

    return 0;
}
```
*(This code demonstrates allocating single integers and arrays on the heap using `new` and `new[]` respectively, and their corresponding deallocation using `delete` and `delete[]`.)*

#### RAII (Resource Acquisition Is Initialization)
**RAII** is a core C++ idiom where **resource acquisition** (like memory allocation or file opening) is tied to an object's **initialization** (constructor), and **resource deallocation** is tied to its **destruction** (destructor). This ensures that resources are automatically managed and released, even in the presence of exceptions, preventing leaks and other issues.

#### Smart Pointers
Modern C++ (C++11 and beyond) introduced **smart pointers** to automate memory management and adhere to the RAII principle, mitigating the pitfalls of raw pointers.
*   **`std::unique_ptr`:** Represents **exclusive ownership** of a dynamically allocated resource.
    *   It automatically deallocates memory when it goes out of scope.
    *   **Cannot be copied**, ensuring only one pointer owns the resource, but **can be moved**, transferring ownership.
    ```cpp
    #include <iostream>
    #include <memory> // For unique_ptr

    class MyObject {
    public:
        MyObject() { std::cout << "MyObject Constructor Called" << std::endl; }
        ~MyObject() { std::cout << "MyObject Destructor Called" << std::endl; }
    };

    int main() {
        std::unique_ptr<MyObject> ptr1 = std::make_unique<MyObject>(); // Allocates MyObject, ptr1 owns it
        // std::unique_ptr<MyObject> ptr2 = ptr1; // Compile error: unique_ptr is not copy constructible
        std::unique_ptr<MyObject> ptr3 = std::move(ptr1); // Ownership transferred from ptr1 to ptr3
        std::cout << "Ptr3 is managing MyObject." << std::endl;
        // ptr1 is now null after move

        return 0; // MyObject destructor called when ptr3 goes out of scope
    }
    ```
    *(This code demonstrates creating a `std::unique_ptr` that exclusively owns a `MyObject` instance. It highlights that `unique_ptr`s cannot be copied but can be moved, transferring ownership.)*

*   **`std::shared_ptr`:** Implements **shared ownership** via a **reference count**.
    *   Multiple `shared_ptr`s can point to and own the same resource.
    *   The resource is deallocated only when the last `shared_ptr` pointing to it is destroyed (i.e., its reference count drops to zero).
    ```cpp
    #include <iostream>
    #include <memory> // For shared_ptr

    class MyObject { /* ... same as above ... */
    public:
        MyObject() { std::cout << "MyObject Constructor Called" << std::endl; }
        ~MyObject() { std::cout << "MyObject Destructor Called" << std::endl; }
    };

    int main() {
        std::shared_ptr<MyObject> ptr1 = std::make_shared<MyObject>(); // ptr1 owns MyObject, count = 1
        std::cout << "Use count after ptr1 creation: " << ptr1.use_count() << std::endl;

        {
            std::shared_ptr<MyObject> ptr2 = ptr1; // ptr2 shares ownership, count = 2
            std::cout << "Use count after ptr2 creation: " << ptr1.use_count() << std::endl;
        } // ptr2 goes out of scope, count = 1

        std::cout << "Use count after ptr2 went out of scope: " << ptr1.use_count() << std::endl;
        return 0; // MyObject destructor called when ptr1 goes out of scope (count = 0)
    }
    ```
    *(This example illustrates `std::shared_ptr` managing an object with a reference count, deallocating only when the last `shared_ptr` referencing it is destroyed.)*

*   **`std::weak_ptr`:** A **non-owning** smart pointer used in conjunction with `shared_ptr`.
    *   It holds a "weak" reference to an object managed by `shared_ptr` without affecting its reference count.
    *   Primarily used to **break circular references** (e.g., in doubly-linked lists) that would otherwise prevent `shared_ptr`s from deallocating memory, leading to memory leaks. You can check if the `weak_ptr`'s managed object is still valid using `expired()` or by attempting to acquire a `shared_ptr` from it.
    ```cpp
    #include <iostream>
    #include <memory> // For weak_ptr and shared_ptr

    class MyObject { /* ... same as above ... */
    public:
        MyObject() { std::cout << "MyObject Constructor Called" << std::endl; }
        ~MyObject() { std::cout << "MyObject Destructor Called" << std::endl; }
    };

    int main() {
        std::shared_ptr<MyObject> s_ptr;
        std::weak_ptr<MyObject> w_ptr;

        {
            s_ptr = std::make_shared<MyObject>(); // Shared pointer created
            w_ptr = s_ptr; // Weak pointer points to it, no increment to use_count
            std::cout << "Shared ptr use count: " << s_ptr.use_count() << std::endl;
            std::cout << "Weak ptr expired? " << w_ptr.expired() << std::endl;
        } // s_ptr goes out of scope and MyObject is destroyed, as no other shared_ptr owns it

        std::cout << "Weak ptr expired after shared_ptr out of scope? " << w_ptr.expired() << std::endl;
        // Attempting to use w_ptr now would fail as object is destroyed (w_ptr.lock() would return nullptr)
        return 0;
    }
    ```
    *(This demonstrates `std::weak_ptr` holding a non-owning reference. It doesn't affect the reference count of the `shared_ptr`, and it can be used to check if the object it points to has already been destroyed, which helps in breaking circular dependencies.)*

#### Move Semantics (`std::move`)
Introduced in C++11, **move semantics** allow for **efficient transfer of resources** (like dynamically allocated memory) from one object to another without requiring a deep copy. This is enabled by **rvalue references (`&&`)**.
*   An **lvalue** is an expression that designates an object or bit-field and has a persistent memory address (e.g., a named variable like `int i = 10;`).
*   An **rvalue** is a temporary value that does not persist beyond the expression that creates it (e.g., a literal `10`, the result of an expression `a + b`, or a function's return value).
*   `std::move` is typically used to explicitly convert an lvalue into an rvalue reference, signaling that the resource can be "moved from" (stolen), not copied. This is a performance optimization, especially for large objects like strings or containers.

**Example:**
```cpp
#include <iostream>
#include <string> // For std::string
#include <utility> // For std::move

int main() {
    std::string s1 = "This is a very long string that we want to move efficiently.";
    std::string s2;

    std::cout << "s1 before move: " << s1 << std::endl;
    std::cout << "s2 before move: " << s2 << std::endl;

    s2 = std::move(s1); // Transfer resources from s1 to s2

    std::cout << "s1 after move: " << s1 << " (often left in a valid but unspecified state, e.g., empty)" << std::endl;
    std::cout << "s2 after move: " << s2 << std::endl;
    return 0;
}
```
*(This demonstrates `std::move` efficiently transferring the internal resources of `s1` to `s2` instead of performing a deep copy. After the move, `s1` is typically left in a valid but unspecified state (often empty for strings), and `s2` now contains the original content of `s1`.)*

***

### 3. C++ Classes and Object-Oriented Programming (OOP)

#### Classes as User-Defined Types (UDTs)
Classes are the cornerstone of object-oriented programming in C++, allowing you to create new **user-defined types (UDTs)**. A class acts as a **blueprint** for creating objects, encapsulating both data (member variables) and behavior (member functions) into a single unit.

The only fundamental difference between a **`class`** and a **`struct`** in C++ is their **default member access specifier**:
*   **`class`**: Members are `private` by default.
*   **`struct`**: Members are `public` by default.
Conventionally, `struct`s are often used for **Plain Old Data (POD) types** or simple collections of data where all members are intended to be public, while `class`es are used for more complex types requiring strict encapsulation.

**Example (`struct` vs `class`):**
```cpp
#include <iostream>

struct PointStruct { // Members are public by default
    int x;
    int y;
};

class PointClass { // Members are private by default
    int x;
    int y;
public: // Need to explicitly make public for access
    void set(int val_x, int val_y) { x = val_x; y = val_y; }
    void print() const { std::cout << "Class Point: (" << x << ", " << y << ")" << std::endl; }
};

int main() {
    PointStruct ps;
    ps.x = 10; // Direct access allowed
    ps.y = 20;
    std::cout << "Struct Point: (" << ps.x << ", " << ps.y << ")" << std::endl;

    PointClass pc;
    // pc.x = 30; // Compile error: 'int PointClass::x' is private
    pc.set(30, 40);
    pc.print();
    return 0;
}
```
*(This example highlights the sole difference between `struct` and `class`: `struct` members are public by default, while `class` members are private by default. Attempting to access private members of `PointClass` directly would result in a compile-time error.)*

#### Encapsulation and Access Specifiers
**Encapsulation** is an OOP principle that bundles data and methods that operate on the data within a single unit (the class), and restricts direct access to some of the object's components. This "information hiding" is managed by **access specifiers**:
*   **`public`**: Members are accessible from anywhere outside the class.
*   **`private`**: Members are hidden and only accessible from within the class itself. This enforces **data integrity** by preventing external code from directly manipulating internal state.
*   **`protected`**: Members are accessible within the class and by its derived classes (in inheritance hierarchies).

#### Constructors and Destructors
*   **Constructors**: Special member functions that define how an object is **created and initialized**. They are automatically called when an object is instantiated. Their primary role is to allocate memory for member variables and set initial states. If no constructor is explicitly defined, the compiler provides a **default constructor**.
    *   **Member Initializer Lists:** The preferred way to initialize member variables in a constructor, improving efficiency and correctness.
    *   **`explicit` Constructors:** Using the `explicit` keyword on a constructor that takes a single argument prevents implicit type conversions, making code safer and avoiding unintended object creation.
    *   **Delegating Constructors:** (C++11) Allow one constructor to call another within the same class, promoting code reuse and reducing duplication (the **DRY principle** - Don't Repeat Yourself).

*   **Destructors**: Special member functions that handle the **cleanup and deallocation of resources** when an object is destroyed. They are automatically called when an object goes out of scope or is explicitly `delete`d.
    *   **Virtual Destructors**: Crucial in polymorphic class hierarchies. If a base class's destructor is not `virtual`, then when a derived class object is `delete`d through a base class pointer, only the base class's destructor might be called, leading to **memory leaks** (resources allocated in the derived class not being freed). Marking the base class destructor as `virtual` ensures that the correct destructor sequence (derived then base) is called.

**Example (Constructor, Destructor, Access Specifiers):**
```cpp
#include <iostream>
#include <string>

class Student { // Default access private
private:
    std::string m_name; // Private data member
public:
    // Constructor with member initializer list
    Student(const std::string& name) : m_name(name) {
        std::cout << "Student " << m_name << " created! (Constructor)" << std::endl;
    }

    // Default constructor
    Student() : m_name("No Name") {
        std::cout << "Student (default) created! (Constructor)" << std::endl;
    }

    // Destructor (non-virtual for simplicity, but often virtual in inheritance)
    ~Student() {
        std::cout << "Student " << m_name << " destroyed! (Destructor)" << std::endl;
    }

    void printName() const { // Const member function
        std::cout << "Name is: " << m_name << std::endl;
    }

    // Example of a getter for a private member
    const std::string& getName() const { return m_name; }
};

int main() {
    Student s1("Alice"); // Calls Student(const std::string&)
    s1.printName();

    Student s2; // Calls default constructor
    s2.printName();

    // s1.m_name = "Bob"; // Error: 'm_name' is private

    return 0; // Destructors for s2 then s1 called automatically
}
```
*(This example demonstrates the basic structure of a class with constructors (including a default and a parameterized one using a member initializer list), a destructor, and a public member function accessing a private data member.)*

#### Rule of Three/Five
This is a crucial guideline for classes that manage resources (like dynamically allocated memory via raw pointers).
*   **Rule of Three (pre-C++11):** If a class defines any of these, it should define all three:
    1.  **Destructor:** For resource deallocation.
    2.  **Copy Constructor:** For creating a new object as a copy of an existing one. This typically involves a **deep copy** (allocating new memory for the copied data), unlike the compiler-generated **shallow copy** (which just copies pointer values, leading to double-free issues).
    3.  **Copy Assignment Operator (`operator=`):** For assigning an existing object to another existing object.
*   **Rule of Five (C++11 and later):** Extends the Rule of Three to include **move semantics** features:
    4.  **Move Constructor:** For constructing a new object by "stealing" resources from a temporary (rvalue) object.
    5.  **Move Assignment Operator:** For assigning an rvalue object's resources to an existing object.
Defining these special member functions ensures correct resource management, preventing issues like "double free" or memory leaks.

#### Operator Overloading
Allows you to redefine the behavior of standard C++ operators (e.g., `+`, `-`, `==`, `<<`, `[]`) for your user-defined types. This makes your classes behave more intuitively with familiar syntax.
*   **`friend` Functions:** Sometimes, non-member functions (like `operator<<` for output streams) need access to a class's private members. In such cases, they can be declared as `friend` functions within the class, granting them special access. While powerful, `friend` functions should be used judiciously to maintain encapsulation.

**Example (`operator<<` overloading with `friend`):**
```cpp
#include <iostream>
#include <string>

class Product {
    std::string m_name;
    double m_price;
public:
    Product(const std::string& name, double price) : m_name(name), m_price(price) {}

    // Declare operator<< as a friend function
    friend std::ostream& operator<<(std::ostream& os, const Product& p);

    // Accessors (optional, if you prefer not using friend)
    // const std::string& getName() const { return m_name; }
    // double getPrice() const { return m_price; }
};

// Definition of the overloaded operator<<
std::ostream& operator<<(std::ostream& os, const Product& p) {
    os << "Product: " << p.m_name << ", Price: $" << p.m_price; // Accesses private members
    return os;
}

int main() {
    Product laptop("Laptop", 1200.50);
    std::cout << laptop << std::endl; // Uses the overloaded operator<<
    return 0;
}
```
*(This code demonstrates overloading the `operator<<` for a `Product` class to allow direct printing to an output stream. It is declared as a `friend` function within the class to enable access to its private members.)*

#### Inheritance
**Inheritance** is a cornerstone of OOP, allowing a new class (**derived class**) to inherit properties and behaviors (member variables and functions) from an existing class (**base class**). This models an "is-a" relationship (e.g., a `Dog` is an `Animal`).
*   **Access Levels in Inheritance:** When inheriting, the base class's members' access levels (`public`, `protected`, `private`) affect their accessibility in the derived class and from outside the derived class.
*   **Constructor/Destructor Order:** When a derived class object is created, the base class constructor is called first, followed by the derived class constructor. Destructors are called in the reverse order (derived class destructor first, then base class destructor).

#### Virtual Functions (Dynamic Dispatch)
**Virtual functions** enable **polymorphism** (the ability to take on many forms) and **dynamic dispatch** in C++.
*   When a member function in a base class is declared `virtual`, it allows derived classes to provide their own implementation (override) of that function.
*   If you call a `virtual` function through a pointer or reference to the base class, C++ determines which specific implementation to call at **runtime** based on the actual type of the object being pointed to (even if it's a derived type). This mechanism is often managed by a **vtable**.
*   **Pure Virtual Functions and Interfaces:** A `virtual` function can be declared as **pure virtual** by assigning `= 0;` to it (e.g., `virtual void draw() = 0;`). A class containing one or more pure virtual functions is an **abstract class** and cannot be instantiated directly. Abstract classes serve as **interfaces**, defining a contract that derived classes must implement.

#### Multiple Inheritance
C++ allows a class to inherit from **multiple base classes**. While this provides powerful flexibility, it can lead to increased complexity, ambiguity (e.g., "diamond problem" where a common base is inherited multiple times), and harder-to-understand code. It is generally recommended to use multiple inheritance sparingly and with caution, or prefer alternative design patterns like composition or mixins.

#### PIMPL (Pointer to Implementation) Idiom
The PIMPL (Pointer to Implementation) idiom is a design pattern that separates a class's interface from its implementation details.
*   **Mechanism:** The public class declaration in the header file contains only a private pointer to a forward-declared inner implementation class. The actual data members and private functions are then defined within this inner class in the `.cpp` file.
*   **Benefits:**
    *   **Reduced Compilation Times:** Changes to private implementation details do not require recompilation of all files that include the header, as the header's size and contents remain stable.
    *   **Information Hiding:** Clients of the API cannot see the internal data members or private helper functions, improving encapsulation and reducing coupling.
    *   **API Stability:** The public interface remains stable even if internal details change.
*   **Trade-offs:** Adds a layer of indirection (a pointer dereference) for every member access, which can have a minor performance cost. Smart pointers like `std::unique_ptr` are often used to manage the implementation pointer, ensuring RAII.

#### Header (`.hpp`) vs. Implementation (`.cpp`) Files
C++ projects typically separate code into **header files** (interface, `.hpp` or `.h`) and **implementation files** (source, `.cpp`).
*   **Header Files (`.hpp`):** Contain **declarations** of classes, functions, and global variables. They define the public API or "contract" of a module. They typically use **include guards** (e.g., `#ifndef`/`#define`/`#endif`) to prevent multiple inclusions.
*   **Implementation Files (`.cpp`):** Contain the **definitions** (actual logic) of the declarations from their corresponding header files.
**Why the separation?**
1.  **Separate Compilation:** Allows `.cpp` files to be compiled independently into object files (`.o`), which are then linked together. This significantly reduces compilation times during development, as only changed files need to be recompiled.
2.  **Information Hiding:** Conceals implementation details from users of a library, protecting proprietary code and simplifying the API for clients.
3.  **Organization:** Promotes better project structure by logically grouping related declarations and definitions.
*   **`#include` Paths:**
    *   **Quotation Marks (`""`):** Used for **relative paths** to your own project's header files (e.g., `#include "my_header.hpp"`). The compiler searches in the current directory and then other specified include paths.
    *   **Angle Brackets (`<>`):** Used for **system header files** from the standard library or installed libraries (e.g., `#include <iostream>`). The compiler searches in standard system include directories.
*   **Important Rule:** **Always include header files, never `.cpp` files.** Including a `.cpp` file can lead to multiple definition errors during linking.

**Example (Header vs. Implementation):**
```cpp
// -- mymath.hpp (Header File - Interface) --
#ifndef MYMATH_HPP
#define MYMATH_HPP

int add(int a, int b); // Declaration

#endif // MYMATH_HPP
```

```cpp
// -- mymath.cpp (Implementation File) --
#include "mymath.hpp" // Includes the declaration
#include <iostream> // Needed for std::cout if used in implementation

int add(int a, int b) { // Definition
    return a + b;
}
```

```cpp
// -- main.cpp (Using the library) --
#include <iostream>
#include "mymath.hpp" // Include the header to use add()

int main() {
    std::cout << "Sum: " << add(7, 2) << std::endl;
    return 0;
}
```
*(This setup shows the separation of `add` function's declaration in `mymath.hpp` and its definition in `mymath.cpp`. `main.cpp` includes only the header to use the function, and both `mymath.cpp` and `main.cpp` are compiled separately and then linked.)*

#### The `using` Keyword
The `using` keyword has multiple roles in C++:
1.  **`using namespace`**: Brings all names from a specified namespace (e.g., `std`) into the current scope. While convenient (`std::cout` becomes `cout`), it's generally advised to use it sparingly (e.g., within function scopes) to avoid name collisions in large projects.
    ```cpp
    #include <iostream>
    // using namespace std; // Avoid in header files or global scope for large projects

    int main() {
        std::cout << "Hello" << std::endl; // Preferred
        // using std::cout; // Can bring specific names into scope
        // cout << "Hello" << std::endl;
        return 0;
    }
    ```
2.  **Type Aliases**: Provides an alias for an existing type, similar to `typedef`, but with more flexibility, especially with templates. `using` is generally preferred for type aliases in modern C++.
    ```cpp
    // Type alias for a long integer
    using long_int = long;
    long_int myLong = 123456789L;

    // Type alias for a vector of integers (especially useful with templates)
    // using VecInt = std::vector<int>;
    // VecInt myVec = {1, 2, 3};
    ```

***

### 4. Standard Template Library (STL)

The **Standard Template Library (STL)** is a powerful collection of generic, templated components that provide common data structures and algorithms, promoting code reuse and efficiency. It's often described as a "batteries included" language feature due to its comprehensive tools. The core components of STL are **containers**, **iterators**, and **algorithms**.

#### Containers
Containers are objects that store collections of data. They are classified into:
*   **Sequence Containers:** Ordered collections that maintain the insertion order.
    *   **`std::vector`**: A dynamically sized array that stores elements contiguously in memory. It's the most common and versatile container, often recommended as a default choice. It provides efficient random access and `push_back` (amortized constant time). Can use `.data()` to get a raw pointer to its underlying array for C-API compatibility.
    *   **`std::array`**: A fixed-size array available since C++11, allocated on the stack. It's safer than C-style raw arrays and offers STL-like interface.
    *   **`std::list`**: A doubly-linked list, providing efficient insertions and deletions anywhere in the list (constant time), but slower random access.
    *   **`std::forward_list`**: A singly-linked list (C++11), more lightweight and efficient than `std::list` if you only need to traverse forwards.
    *   **`std::deque`**: A double-ended queue, allowing efficient insertions/deletions at both front and back.
    *   **`std::string`**: A container of characters, internally an array of characters, with added functionalities for string manipulation.
        *   **`std::string_view` (C++17):** A lightweight, non-owning "view" into a string (or any character sequence). It consists of just a pointer to the underlying data and a length, avoiding memory allocations and copies when only read access is needed. Ideal for function parameters that only read string data.

**Example (`std::vector` and `std::string_view`):**
```cpp
#include <iostream>
#include <vector> // For std::vector
#include <string> // For std::string
#include <string_view> // For std::string_view

void printVector(const std::vector<int>& vec) {
    std::cout << "Vector elements: ";
    for (int x : vec) {
        std::cout << x << " ";
    }
    std::cout << std::endl;
}

void processString(std::string_view sv) {
    std::cout << "Processing string_view: " << sv << std::endl;
    // sv = 'X'; // Compile error if string_view is const-qualified (default for string_view)
}

int main() {
    std::vector<int> myVec = {10, 20, 30, 40};
    printVector(myVec);

    std::string myString = "Hello, C++!";
    processString(myString); // Implicit conversion from std::string to std::string_view

    std::cout << "Size of std::string: " << sizeof(myString) << " bytes" << std::endl;
    std::string_view sv_from_literal = "Hello Literal";
    std::cout << "Size of std::string_view: " << sizeof(sv_from_literal) << " bytes" << std::endl;
    // String_view is much smaller as it doesn't own data, just points to it

    return 0;
}
```
*(This code illustrates `std::vector` for dynamic arrays and `std::string_view` for efficient, read-only string access, showing its smaller footprint compared to `std::string`.)*

*   **Associative Containers:** Store elements in a sorted or unordered manner based on keys.
    *   **`std::set`**: Stores **unique**, sorted elements (keys). Typically implemented as a self-balancing binary search tree (e.g., red-black tree), offering logarithmic time complexity for search, insertion, and removal.
    *   **`std::multiset`**: Similar to `std::set`, but allows **duplicate** elements, maintaining sorted order.
    *   **`std::map`**: Stores **unique** key-value pairs, sorted by key. Also typically implemented as a red-black tree, providing logarithmic time complexity.
    *   **`std::multimap`**: Similar to `std::map`, but allows **duplicate keys**, maintaining sorted order.
    *   **`std::unordered_set` (C++11):** Stores **unique**, unsorted elements. Implemented as a hash table, offering average constant-time complexity for search, insertion, and removal (worst-case linear). Requires a **hash function** for custom types.
    *   **`std::unordered_multiset` (C++11):** Similar to `std::unordered_set`, but allows **duplicate** elements, unsorted.
    *   **`std::unordered_map` (C++11):** Stores **unique** key-value pairs, unsorted. Implemented as a hash table, average constant-time complexity. Requires hash and equality comparison for custom keys.
    *   **`std::unordered_multimap` (C++11):** Similar to `std::unordered_map`, but allows **duplicate keys**, unsorted.

**Example (`std::map` vs `std::unordered_map`):**
```cpp
#include <iostream>
#include <map> // For std::map
#include <string>
#include <unordered_map> // For std::unordered_map

int main() {
    // std::map: Ordered by key
    std::map<std::string, int> ages_map;
    ages_map["Alice"] = 30;
    ages_map["Bob"] = 25;
    ages_map["Charlie"] = 35;

    std::cout << "std::map (ordered):" << std::endl;
    for (const auto& pair : ages_map) {
        std::cout << pair.first << ": " << pair.second << std::endl;
    }

    // std::unordered_map: Unordered, uses hashing
    std::unordered_map<std::string, int> ages_unordered_map;
    ages_unordered_map["Alice"] = 30;
    ages_unordered_map["Bob"] = 25;
    ages_unordered_map["Charlie"] = 35;

    std::cout << "\nstd::unordered_map (unordered):" << std::endl;
    for (const auto& pair : ages_unordered_map) { // Order might vary
        std::cout << pair.first << ": " << pair.second << std::endl;
    }

    // Accessing elements
    std::cout << "\nBob's age (map): " << ages_map["Bob"] << std::endl;
    std::cout << "Charlie's age (unordered_map): " << ages_unordered_map["Charlie"] << std::endl;

    return 0;
}
```
*(This code compares `std::map` (ordered) and `std::unordered_map` (hash-based, unordered), showcasing how keys are stored and accessed in both associative containers.)*

*   **Container Adapters:** Provide a specific interface on top of underlying sequence containers.
    *   **`std::stack`**: A **LIFO (Last-In, First-Out)** data structure, like a stack of dishes. Operations include `push` (add to top), `pop` (remove from top), and `top` (peek at top element).
    *   **`std::priority_queue`**: A queue-like structure where elements are ordered based on priority, with the highest priority element always at the top.

#### Iterators
**Iterators** are a generalization of pointers that allow C++ programs to traverse and access elements in different container types in a **uniform manner**. They act as an abstraction layer between algorithms and containers.
*   **Iterator Categories:** Define the capabilities of an iterator (e.g., input, output, forward, bidirectional, random access). For example, a random access iterator (like for `std::vector`) can jump to any element directly, while a forward iterator (like for `std::forward_list`) can only move sequentially forward.
*   **Range Access Functions:** Non-member functions like `std::begin()`, `std::end()`, `std::cbegin()`, `std::cend()` provide iterators to the start and end of a container or range.
*   **Custom Iterators:** You can write your own iterators for custom data structures to enable them to work seamlessly with STL algorithms and range-based for loops.

**Example (Iterators and Range-Based For Loop):**
```cpp
#include <iostream>
#include <vector>
#include <list>

int main() {
    std::vector<int> myVector = {1, 2, 3, 4, 5};
    std::list<char> myList = {'a', 'b', 'c'};

    // Using traditional iterators
    std::cout << "Vector elements (traditional iterator): ";
    for (std::vector<int>::iterator it = myVector.begin(); it != myVector.end(); ++it) {
        std::cout << *it << " ";
    }
    std::cout << std::endl;

    // Using range-based for loop (syntactic sugar for iterators)
    std::cout << "List elements (range-based for loop): ";
    for (char c : myList) { // This internally uses iterators
        std::cout << c << " ";
    }
    std::cout << std::endl;

    return 0;
}
```
*(This demonstrates iterating through `std::vector` and `std::list` using both traditional iterators and the more concise range-based for loop, which is built upon iterators.)*

#### Algorithms
STL algorithms are generic functions that perform operations on ranges of elements, typically defined by a pair of iterators. They encourage a **"no raw loops"** philosophy, promoting clearer, more expressive, and self-documenting code over manual `for` or `while` loops.
*   **Categories:** Algorithms are categorized by their functionality:
    *   **Non-Modifying Sequence Operations:** (`find`, `find_if`, `search`, `adjacent_find`, `mismatch`, `equal`, `all_of`, `any_of`, `none_of`, `count`, `count_if`, `is_sorted`, `is_sorted_until`, `binary_search`, `lower_bound`, `upper_bound`).
    *   **Modifying Sequence Operations:** (`copy`, `copy_if`, `copy_n`, `fill`, `fill_n`, `generate`, `generate_n`, `remove`, `remove_if`, `reverse`, `reverse_copy`, `rotate`, `unique`, `unique_copy`, `partition`, `partition_copy`, `inplace_merge`, `merge`, `sample`).
*   **Erase-Remove Idiom:** Before C++20, removing elements from containers (like `std::vector`) that do not have `remove` member functions typically involved a two-step process: `std::remove` (which shifts elements to the front and returns an iterator to the new end) followed by the container's `erase()` method (to actually remove elements from the end). C++20 introduced non-member `std::erase` and `std::erase_if` functions to simplify this common task.

#### Lambdas
**Lambdas** (or **lambda expressions**) are unnamed function objects (or **closures**) that can be defined inline within your code. They are essentially compiler-generated **functors** (objects that can be called like functions by overloading `operator()`).
*   **Structure:** Lambdas have a **capture clause (`[]`)**, an optional parameter list `()`, and a function body `{}`.
*   **Capture Clause (`[]`):** Determines how variables from the surrounding scope are brought into the lambda.
    *   `[var]`: Captures `var` by value (a copy is made).
    *   `[&var]`: Captures `var` by reference (an alias to the original).
    *   `[=]`: Captures all used variables by value.
    *   `[&]`: Captures all used variables by reference.
    *   `[this]` or `[*this]`: Captures the current object's `this` pointer or the object itself (by value for `*this`), allowing the lambda to access member variables in a member function.
*   **`mutable` Keyword:** When a variable is captured by value, it is `const` by default within the lambda. Adding the `mutable` keyword after the parameter list allows you to modify variables captured by value inside the lambda, but these changes do not affect the original variable outside the lambda's scope.

**Example (Lambda with Capture and `mutable`):**
```cpp
#include <iostream>
#include <vector>
#include <algorithm> // For std::for_each

int main() {
    std::vector<int> numbers = {1, 2, 3, 4, 5};
    int sum = 0; // Variable in outer scope

    // Lambda capturing 'sum' by reference to modify it
    std::for_each(numbers.begin(), numbers.end(), [&](int n) {
        sum += n; // Modifies the original 'sum' variable
    });
    std::cout << "Sum using capture by reference: " << sum << std::endl;

    int counter = 0; // Another variable in outer scope
    std::cout << "Initial counter: " << counter << std::endl;

    // Lambda capturing 'counter' by value, but mutable allows modifying the copy
    auto incrementer = [counter]() mutable {
        counter++; // Modifies the *copy* of counter inside the lambda
        std::cout << "  Inside mutable lambda, counter: " << counter << std::endl;
    };

    incrementer(); // Call the lambda
    incrementer();

    std::cout << "Final counter (outside lambda): " << counter << std::endl; // Original 'counter' is unchanged

    return 0;
}
```
*(This code illustrates how lambdas can capture variables by reference to modify the original value, and how the `mutable` keyword allows modification of value-captured variables within the lambda itself, without affecting the original variable in the outer scope.)*

#### Command Line Arguments
C++ programs can receive **command-line arguments** through the `main` function's parameters: `argc` (argument count) and `argv` (argument values).
*   `argc`: An integer representing the total number of command-line arguments, including the program's name itself.
*   `argv`: An array of C-style strings (`char*[]` or `char**`) where each string is one of the command-line arguments. `argv` is typically the program's name. Arguments are separated by spaces, but quotes can be used to pass a string with spaces as a single argument.

**Example:**
```cpp
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    std::cout << "Program Name: " << argv << std::endl;
    std::cout << "Number of arguments: " << argc << std::endl;

    if (argc > 1) {
        std::cout << "Arguments provided:" << std::endl;
        for (int i = 1; i < argc; ++i) {
            std::cout << "  Arg " << i << ": " << argv[i] << std::endl;
        }
    } else {
        std::cout << "No additional arguments provided." << std::endl;
    }

    // Example of usage check
    if (argc < 2) {
        std::cerr << "Usage: " << argv << " <some_string>" << std::endl;
        return 1; // Indicate error
    }

    return 0;
}
```
*(This code demonstrates how to access command-line arguments passed to a C++ program using `argc` and `argv`, including showing a basic usage message if arguments are missing.)*

#### Comments
Comments are vital for good code readability and maintainability. In C++, comments are primarily used to explain **_why_** a particular piece of code exists or was implemented in a certain way, rather than just _what_ it does. Well-named functions and variables should explain _what_ they do, while comments provide the rationale or context.

***

