#include <iostream>
#include <memory>
#include <chrono>
#include <iomanip>

static int ver;

class UDT
{
    public:
    UDT()
    {
        std::cout << ++ver << " UDT created \n";
    }
    ~UDT()
    {
        std::cout << ver-- << " UDT destroyed \n";
    }
};

int main ()
{
    std::unique_ptr<UDT> x = std::make_unique<UDT>();
    std::unique_ptr<UDT[]> uArr = std::make_unique<UDT[]>(100);

    return 0;
}