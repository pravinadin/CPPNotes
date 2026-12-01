#include <iostream>
#include <vector>

class Array
{
public:
    Array();
    ~Array();
    Array(const Array &rhs);
    Array &operator=(const Array &rhs);

    void printData();
    void setData(int index, int val);

private:
    std::vector<int> data;
};

Array::Array(const Array &rhs)
{
    std::cout << "Copy constructor" << std::endl;
    for (auto x : rhs.data)
    {
        data.push_back(x);
    }
}
Array::Array()
{
    std::cout << "Constructor" << std::endl;
    data.reserve(10);
    for (int i = 0; i < 10; i++)
    {
        data.push_back(i);
    }
}
Array::~Array()
{
    data.clear();
}

Array &Array::operator=(const Array &rhs)
{
    std::cout << "Copy assignment operator=" << std::endl;
    if (&rhs == this)
    {
        return *this;
    }
    data.clear();
    for (auto x : rhs.data)
    {
        data.push_back(x);
    }
    return *this;
}

void Array::setData(int idx, int val)
{
    data[idx] = val;
}

void Array::printData()
{
    for (auto x : data)
    {
        std::cout << x << ", ";
    }
    std::cout << std::endl;
}

int main()
{
    Array x;
    x.setData(1, 12);
    x.setData(2, 2);
    x.setData(4, 5);
    x.printData();

    Array y = x;
    y.printData();

    Array z;
    z = x;
    z.printData();

    return 0;
}