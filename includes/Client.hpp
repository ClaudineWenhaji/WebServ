#ifndef CLIENT_HPP
# define CLIENT_HPP

#include "webserv.hpp"
#include "Server.hpp"

#include <unistd.h>
#include <string>

class Client
{
    private:
        int             _client_socket;
        std::string     _request_buffer;
    
    public:
        Client(int fd);
        ~Client(); 

        int getFd() const;
        std::string &getBuffer();
        void appendData(const char* data, size_t size); 
        coid clearBuffer();
};

#endif