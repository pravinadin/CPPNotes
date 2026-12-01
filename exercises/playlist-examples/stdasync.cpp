#include <iostream>
#include <future>
#include <thread>  // added: operator<< for std::thread::id lives in <thread>; without it this fails to link

bool bufferedFileLoader()
{
    size_t bytesLoaded = 0;
    while (bytesLoaded < 20000)
    {
        std::cout << "Thread :" << std::this_thread::get_id() << "Bytes Loading " << bytesLoaded << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        bytesLoaded += 100;
    }
    return true;
}

int main() 
{
    std::future<bool> backgroundThread = std::async(std::launch::async, bufferedFileLoader);

    std::future_status status;

    while (true)
    {
        std::cout << "Main thread is running .." << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));

        status = backgroundThread.wait_for(std::chrono::milliseconds(1));

        if (status == std::future_status::ready)
        {
            std::cout << "Our data is ready.." << std::endl;
            break;
        }
    }

    return 0;
}