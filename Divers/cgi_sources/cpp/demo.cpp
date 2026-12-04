#include <iostream>
#include <cstdlib>
#include <string>
#include <unistd.h>
static std::string env(const char *k) { const char *v = std::getenv(k); return v ? v : ""; }
int main() {
    if (env("QUERY_STRING") == "status=201") std::cout << "Status: 201 Created\r\n";
    std::cout << "Content-Type: text/plain; charset=utf-8\r\n\r\nLANG=C++\n";
    std::cout << "REQUEST_METHOD=" << env("REQUEST_METHOD") << "\nQUERY_STRING=" << env("QUERY_STRING") << "\nCONTENT_LENGTH=" << env("CONTENT_LENGTH") << "\nPID=" << getpid() << "\nBODY=";
    char c; while (std::cin.get(c)) std::cout.put(c);
    std::cout << '\n';
    return 0;
}
