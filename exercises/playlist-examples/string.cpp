#include <string>
#include <iostream>

int main()
{
    std::string s("Praveen");
    std::cout << s << std::endl;
    std::cout << s.size() << std::endl;
    std::cout << s.capacity() << std::endl;
    // s.shrink_to_fit();
    // s[0] = 'D';
    // printf("Data %s \n",s.data());
    //  std::cout << s << std::endl;
   std::cout << s.capacity() << std::endl; 

   std::string_view sview = s;
   //sview[0] = 'D';

   std::cout << "view :" << sview << " Size " <<sview.size() << std::endl;

   std::cout << s.find("en");
    return 0;
}