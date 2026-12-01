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

    std::shared_ptr<UDT> ptr1 = std::make_shared<UDT>();
    {
        std::shared_ptr<UDT> ptr2 = ptr1;
        std::cout << ptr2 << " Lock count : " << ptr2.use_count() << std::endl;
    }
    std::cout << ptr1 << " Lock count : " << ptr1.use_count() << std::endl;
    

    return 0;
}