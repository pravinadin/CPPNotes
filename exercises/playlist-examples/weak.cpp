#include <iostream>
#include <memory>
static int ver;

class UDT {
    public:
    UDT() { std::cout << ++ver << " UDT created \n"; }
    ~UDT() { std::cout << ver-- << " UDT destroyed \n"; }
};

int main()
{
    std::weak_ptr<UDT> ptr2;
    {
        std::shared_ptr<UDT> ptr1 = std::make_shared<UDT>();
        std::shared_ptr<UDT> ptr3 = ptr1;
        ptr2 = ptr1;
        std::cout << "Use count :" << ptr2.use_count() << std::endl;
        std::cout << "ptr2 Expired? : " << ptr2.expired() << std::endl;
    }
    std::cout << "ptr2 Expired? : " << ptr2.expired() << std::endl;

    return 0;
}