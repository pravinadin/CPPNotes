#include <iostream>
#include <thread>
#include <vector>
static int shared_val;
std::mutex gLock;
void shared_val_incr()
{
    gLock.lock();
    {
        shared_val++;
    }
    gLock.unlock();
}

int main()
{
    std::vector<std::thread> myThrds;

    for (int i = 0; i < 1000; i++)
    {
        myThrds.push_back(std::thread(shared_val_incr));
    }

    for( auto & thrd : myThrds) {
        thrd.join();
    }

    std::cout << "Shared val : " << shared_val << std::endl;
    return 0;
}