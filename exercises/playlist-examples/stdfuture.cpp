#include <iostream>
#include <future>

int square(int x)
{
    return x*x;
}

int main ()
{
    std::future<int> asyncFunction = std::async(&square, 12);

    //We are blocked until result is computed.
    int result = asyncFunction.get();
    std::cout << "Result : " << result << std::endl;
    return 0;
}