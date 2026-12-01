#include <iostream>

class Vector3f{
    public:

    Vector3f(){
        x = 0.0f;
        y = 0.0f;
        z = 0.0f;
    }

    Vector3f operator+(const Vector3f& rhs){
        Vector3f res;
        res.x += rhs.x;
        res.y += rhs.y;
        res.z += rhs.z;
        return res; 
    }

    void print()
    {
        std::cout << "{x:" << x << ", y:" << y <<", z:" << z << "} \n";
    }

    float x,y,z;
};

int main() {
    Vector3f vec1;
    vec1.x = 1.f;
    vec1.y = 2.f;
    vec1.z = 3.f;
    vec1.print();

    return 0;
}