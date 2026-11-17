#ifndef SERVER_HPP
# define SERVER_HPP

#include "webserv.hpp"
#include "Client.hpp"

#include <poll.h>
#include <vector>
#include <map>

class Client;

class Server
{
    private:
        std::vector<int>            _server_sockets;
        std::vector<struct pollfd>  _poll_fds;
        std::map<int, Client*>      _clients;

        void acceptNewConnection(int server_fd);
        void handleClientData(size_t i);

    public:
        Server(const std::vector<int> &ports);
        ~Server();

        void runServer();
};

#endif