#ifndef SERVER_HPP
# define SERVER_HPP

#include "Client.hpp"

#include <poll.h>
#include <vector>
#include <map>
#include <cstddef>
#include <sys/types.h>


class Client;
class Server
{
    private:
        std::vector<int>            _server_sockets;
        std::vector<struct pollfd>  _poll_fds;
        std::map<int, Client*>      _clients;

        bool removeClient(size_t i);
        bool handleDisconnectError(int client_fd, ssize_t bytes_read, size_t i);
        bool processCompleteRequest(int client_fd, Client* client, size_t i);
        bool sendParseErrorResponse(int client_fd, int error_code, size_t i);

        void acceptNewConnection(int server_fd);
        bool handleClientData(size_t i);

    public:
        Server(const std::vector<int> &ports);
        ~Server();

        void runServer();
};

#endif
