#include "../../includes/Server.hpp"
#include "../../includes/Client.hpp"
#include "../../includes/w_color.hpp"

#include <sys/socket.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <unistd.h>
#include <iostream>

void Server::acceptNewConnection(int server_fd)
{
    while (true)    // accepte ttes les connexions jusqu'a ce que accept() < 0
    {
        struct sockaddr_in client_address;
        socklen_t client_len = sizeof(client_address);

        int client_socket = accept(server_fd, (struct sockaddr*)&client_address, &client_len);
        if (client_socket < 0)
            break;

        if (fcntl(client_socket, F_SETFL, O_NONBLOCK) < 0)
        {
            std::cerr << "Error: fcntl failed on client fd " << client_socket << std::endl;
            close(client_socket);
            continue;
        }

        if (fcntl(client_socket, F_SETFD, FD_CLOEXEC) < 0)
        {
            std::cerr << "Error: FD_CLOEXEC failed on client fd "
                    << client_socket << std::endl;

            close(client_socket);
            continue;
        }

        // Configurer le socket du client pour qu'il soit surveillé par poll()
        struct pollfd client_poll;
        client_poll.fd = client_socket;
        client_poll.events = POLLIN;        // surveille quand le client enverra une requete HTTP
        client_poll.revents = 0;            // aucune activite encore sur le client

        _poll_fds.push_back(client_poll);
        _clients[client_socket] = new Client(client_socket, server_fd); // allocation dynamique

        std::cout   << GREEN
                    << "New Client connected on Server Socket "
                    << YELLOW << server_fd << RESET
                    << GREEN << " (client fd: "
                    << YELLOW << client_socket << RESET
                    << GREEN << ")"
                    << RESET << std::endl;
    }
}

// NETTOYAGE
// recupere le fd à l'indice i,
// supprime et delete l'objet Client* dans _clients
// retire l'elt  de _poll_fds

bool Server::removeClient(size_t i)
{
    int client_fd = _poll_fds[i].fd;

    std::cout << BG_GREEN
        << BLACK << "Removing client fd: "
        << client_fd << RESET << std::endl;

    std::map<int, Client*>::iterator it = _clients.find(client_fd);
    if (it != _clients.end())
    {
        _cgiManager.detachClientCgi(*(it->second));
        delete it->second;
        _clients.erase(it);
    }

    _poll_fds.erase(_poll_fds.begin() + i);
    return true;
}

bool Server::isServerSocket(int fd) const
{
    return (_fdToEndpoint.find(fd) != _fdToEndpoint.end());
}

void Server::checkClientTimeouts(time_t now, int timeoutSec)
{
    size_t i = 0;
    while(i < _poll_fds.size())
    {
        int fd = _poll_fds[i]. fd;
        if (!isServerSocket(fd))
        {
            std::map<int, Client*>::iterator it = _clients.find(fd);
            if (it != _clients.end() && it->second->isTimedOut(now, timeoutSec))
            {
                removeClient(i);
                continue;
            }
        }
        ++i;
    }
}

// retire les entrées de _poll_fds dont le fd a été marqué à -1 ailleurs 
// (par exemple lors de la fermeture d'un pipe CGI).
void Server::compactPollFds()
{
    size_t i = 0;

    while (i < _poll_fds.size())
    {
        if (_poll_fds[i].fd == -1)
            _poll_fds.erase(_poll_fds.begin() + i);
        else
            ++i;
    }
}
