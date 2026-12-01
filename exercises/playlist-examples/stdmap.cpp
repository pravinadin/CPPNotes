#include <iostream>
#include <string>
#include <map>

struct Edge
{
    Edge() : v1{0}, v2{0} {}
    Edge(unsigned long _v1, unsigned long _v2) : v1{_v1}, v2{_v2} {}
    unsigned long v1;
    unsigned long v2;

    friend std::ostream &operator<<(std::ostream &os, const Edge &e);
};

struct EdgeCompare
{
    bool operator()(const Edge &lhs, const Edge &rhs) const
    {
        return ((lhs.v1 + lhs.v2) < (rhs.v1 + rhs.v2));
    }
};

std::ostream &operator<<(std::ostream &os, const Edge &e)
{
    os << e.v1 << ", " << e.v2;
    return os;
}

int main()
{
    std::map<std::string, Edge> myMap;
    myMap["edge1"] = Edge(0, 0);
    std::cout << myMap["edge1"] << std::endl;

    myMap["edge1"] = Edge(1, 1);
    std::cout << myMap.at("edge1") << std::endl;
    myMap["edge2"] = Edge(2, 2);
    std::cout << myMap.at("edge2") << std::endl;
    myMap["edge7"] = Edge(7, 7);

    const auto [it, success] = myMap.insert(std::pair("edge3", Edge(3, 3)));
    std::cout << "edge 3 added: " << success << std::endl;
    std::cout << it->first << " : " << success << std::endl;

    for (const auto &[key, value] : myMap)
    {
        std::cout << key << " : " << value << std::endl;
    }

    std::map<Edge, std::string, EdgeCompare> myMap2;
    Edge e1(7, 7);
    Edge e2(6, 2);
    myMap2[e1] = "edge1";
    myMap2[e2] = "edge2";

    for (const auto &[key, value] : myMap2)
    {
        std::cout << key << " : " << value << std::endl;
    }

    return 0;
}