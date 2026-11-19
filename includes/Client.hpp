#ifndef CLIENT_HPP
# define CLIENT_HPP

#include "Server.hpp"
#include "HttpParser.hpp"

#include <sys/types.h>
#include <unistd.h>
#include <string>


class Client
{
    private:
        int             _client_socket;
        int             _server_fd;
        HttpParser      _parser;
    
    public:
        Client(int fd, int server_fd);
        ~Client(); 

        int getFd() const;
        int getServerFd() const;
        HttpParser& getParser();
};

#endif
