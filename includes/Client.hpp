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
        int             _server_fd;
        std::string     _request_buffer;
    
    public:
        Client(int fd, int server_fd);
        ~Client(); 

        int getFd() const;
        int getServerFd() const;
        std::string &getBuffer();
        void appendData(const char* data, size_t size); 
        void clearBuffer();
};

#endif