#include <iostream>
#include <unistd.h>

int main()
{
    std::cout << "Content-Type: text/plain; charset=utf-8\r\n";
    std::cout << "\r\n";

    std::cout << "C++ CGI OK" << std::endl;
    std::cout << "Bonjour depuis Webserv !" << std::endl;
    std::cout << "PID: " << getpid() << std::endl;

    return 0;
}
