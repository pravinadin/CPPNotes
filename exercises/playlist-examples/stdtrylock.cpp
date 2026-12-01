#include <iostream>
#include <thread>
#include <mutex>

std::mutex g_lock;
void job1()
{
    if (g_lock.try_lock()) {
        std::cout << "Job1" << std::endl;
        g_lock.unlock();
    }
}
void job2()
{
    if (g_lock.try_lock()) {
        std::cout << "Job2" << std::endl;
        g_lock.unlock();
    } else {
        using namespace std::chrono_literals;
        std::this_thread::sleep_for(5s);
        if (g_lock.try_lock()) 
        {
            std::cout <<"Job2 2ndtry.." << std::endl;
            g_lock.unlock();
        }
    }
}

int main()
{
    std::thread thread1(job1);
    std::thread thread2(job2);

    thread1.join();
    thread2.join();
    return 0;
}