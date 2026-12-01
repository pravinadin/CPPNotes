#include <iostream>
#include <string>
#include <unordered_map>

struct Edge
{
    Edge() : v1{0}, v2{0} {}
    Edge(unsigned long _v1, unsigned long _v2) : v1{_v1}, v2{_v2} {}
    unsigned long v1;
    unsigned long v2;

    friend std::ostream &operator<<(std::ostream &os, const Edge &e);

    bool operator==(const Edge&rhs) const
    {
        return (v1==rhs.v1 && v2==rhs.v2);
    }
};

struct EdgeHash{
    std::size_t operator()(const Edge&e) const noexcept{
        return e.v1 + e.v2;
    }
};

std::ostream &operator<<(std::ostream &os, const Edge &e)
{
    os << "(" << e.v1 << ", " << e.v2 <<")";
    return os;
}

void printMap(std::unordered_map<Edge, std::string>& map)
{
    std::cout << "MyMap : \n\r";
    for (const auto &[key, value] : map)
    {
        std::cout << "[" << key << " : " << value <<"], "; 
    }
    std::cout << std::endl;
}

int main()
{
    std::unordered_map<Edge, std::string, EdgeHash> myMap;

    Edge e1(1, 2);
    Edge e2(5, 4);
    Edge e3(3, 3);

    myMap.insert({e1, "edge1"});

    std::cout << "BktCount#" << myMap.bucket_count() << ", Loadfactor: " << myMap.load_factor() << std::endl;

    std::cout << "MyMap : \n\r";
    for (const auto &[key, value] : myMap)
    {
        std::cout << "[" << key << " : " << value << "], ";
    }
    std::cout << std::endl;

    std::cout << "BktCount#" << myMap.bucket_count() << ", Loadfactor: " << myMap.load_factor() << std::endl;

    return 0;
}