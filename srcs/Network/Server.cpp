#include "../../includes/Server.hpp"
#include "../../includes/Client.hpp"
#include "../../includes/w_color.hpp"

#include <sys/socket.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <iostream>
#include <sstream>
#include <cstring>
#include <stdexcept>
#include <csignal>
#include <set>

#include "HttpHandler.hpp"
#include "HttpResponse.hpp"

extern volatile sig_atomic_t g_running;

Server::Server(const std::vector<ServerConfig> &configs)
    : _configs(configs), _router(_configs),
      _receiver(_router, _fdToEndpoint), _sender()
{
    if (_configs.empty())
        throw std::runtime_error("Error: No Server configuration provided");

    // eviter de faire deux fois bind() sur le meme endpoint (interface, port) :
    // plusieurs blocs server peuvent partager un endpoint (virtual hosts),
    // c'est le Router qui choisit ensuite le bon server avec le Host.
    std::set<std::pair<std::string, int> > endpointMap;
    for (size_t i = 0; i < _configs.size(); ++i)
    {
        for (size_t j = 0; j < _configs[i].listens.size(); ++j)
            endpointMap.insert(_configs[i].listens[j]);
    }

    if (endpointMap.empty())    // si aucune directive listen n'est presente.
        throw std::runtime_error("Error: No listen directive found in configuration");

    // Creation et configuration de chaque socket SERVER d'ecoute
    for (std::set<std::pair<std::string, int> >::const_iterator it = endpointMap.begin(); it != endpointMap.end(); ++it)
    {
        const std::string &interface = it->first;
        int port = it->second;

        int server_socket = socket(AF_INET, SOCK_STREAM, 0);   // AF_INET: IPv4 protocol   SOCK_STREAM: TCP socket

        if (server_socket < 0)
            throw std::runtime_error("Error: Socket creation  failed");

        // --- Permet de reutiliser rapidement le port apres un redemarrage
        int opt = 1;
        setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        // Rend le socket non-bloquant
        if (fcntl(server_socket, F_SETFL, O_NONBLOCK) < 0)
        {
            close(server_socket);
            throw std::runtime_error("Error: fcntl failed.");
        }

        if (fcntl(server_socket, F_SETFD, FD_CLOEXEC) < 0)
        {
            close(server_socket);
            throw std::runtime_error("Error: FD_CLOEXEC failed.");
        }

        // Configuration of IP's Address and Port avec bind() et listen()
        struct sockaddr_in server_address;
        std::memset(&server_address, 0, sizeof(server_address));
        server_address.sin_family = AF_INET;
        server_address.sin_port = htons(static_cast<uint16_t>(port));   // convertit le port: passer du format processeur au format reseau (network byte order)

        if (interface == "0.0.0.0" || interface == "*")
            server_address.sin_addr.s_addr = htonl(INADDR_ANY);         // accept connections on any IP
        else
        {
            // IP litterale via inet_pton
            int addr = inet_pton(AF_INET, interface.c_str(), &server_address.sin_addr);
            if (addr != 1)
            {
                close(server_socket);
                std::stringstream ss;
                ss << "Error: invalid listen interface '" << interface << "'";
                throw std::runtime_error(ss.str());
            }
        }

        // 1. On associe l'adresse IP de la Machine au socket du serveur
        // bind(): associe le socket au couple IP/Port

        if (bind(server_socket, (struct sockaddr*)&server_address, sizeof(server_address)) < 0)
        {
            close(server_socket);
            std::stringstream ss;
            ss << "Error: bind failed on port " << port;
            throw std::runtime_error(ss.str());
        }

        // 2. On ouvre l'ecoute des connections entrantes
        // listen(): met le socket serveur en mode écoute
        // en autorisant une file d'attente maximale définie par le système

        if (listen(server_socket, SOMAXCONN) < 0) // Sur Linux, SOMAXCONN = 128
        {
            close(server_socket);
            throw std::runtime_error("Error: listen failed");
        }

        _server_sockets.push_back(server_socket);       // enregistre le server_socket dans _server_sockets
        _fdToEndpoint[server_socket] = *it;             // fd d'ecoute -> (interface, port) pour le Router

        // Configurer le socket du serveur pour qu'il soit surveillé par poll()
        // ajoute une entrée struct pollfd avec events = POLLIN dans _poll_fds.
        struct pollfd server_poll;
        server_poll.fd = server_socket;
        server_poll.events = POLLIN;        // events: evenements attendus pour lecture
        server_poll.revents = 0;            // evenements detectes
        _poll_fds.push_back(server_poll);

        std::cout << "Server listening on port : " << interface << ":" << port
                  << " (fd: " << server_socket << ")" << std::endl;
    }
    if (_server_sockets.empty())
        throw std::runtime_error("Error: No listen directive provided");
}


// ACCEPTATION DES CONNEXIONS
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
        detachClientCgi(*(it->second));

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

void Server::runServer()
{   
    while (g_running)
    {
        // Le serveur se met en pause et attend qu'un evenement se produise sur l'un des fds surveilles
        // int poll(struct pollfd *fds, nnfds_t nfds, int timeout)

        if (_poll_fds.empty())
            break;
        
        int num_events = poll(&_poll_fds[0], _poll_fds.size(), POLL_TIMEOUT_MS);

        if (!g_running)
            break;

        if (num_events < 0)
        {
            if (errno == EINTR)
                continue;
            break;
        }

        // une fois le serveur reveille par poll, on parcourt tous les fds pour voir lesquels ont une activite (revents)

        size_t i = 0;
        while (i < _poll_fds.size())
        {
            if (_poll_fds[i].fd == -1)
            {
                ++i;
                continue;
            }

            if (isCgiFd(_poll_fds[i].fd))
            {
                if (_poll_fds[i].revents != 0)
                {
                    handleCgiEvent(
                        _poll_fds[i].fd,
                        _poll_fds[i].revents);
                }

                ++i;
                continue;
            }

            bool removed = false;                       // removed:  pour ne pas faire ++i si l'elt i a ete supprime et _poll_fds decale                                                        // sert à savoir si l'elt i vient d'etre efface de _poll_fds
            // Si evenement de lecture (POLLIN)
            if (_poll_fds[i].revents & POLLIN)
            {
                int current_fd = _poll_fds[i].fd;

                if (isServerSocket(current_fd))         // s'il provient du serveur,
                    acceptNewConnection(current_fd);     // on fait un accept pour creer un lien avec le client

                else                                     // s'il provient d'un client,
                {
                    std::map<int, Client*>::iterator it = _clients.find(current_fd);
                    if (it == _clients.end())
                    {
                        removed = removeClient(i);
                    }
                    else
                    {
                        Client *client = it->second;

                        if (_receiver.receiveAndProcess(
                            _poll_fds[i], *client, _sender))
                        {
                            removed = removeClient(i);
                        }
                        else if (client->hasCgi())
                        {
                            registerClientCgi(*client);
                        }
                    }
                }
            }
            // Si evenement d'ecriture (POLLOUT non supprime et socket_client)
            if (!removed && i < _poll_fds.size() && (_poll_fds[i].revents & POLLOUT))
            {
                if (!isServerSocket(_poll_fds[i].fd))
                {
                    std::map<int, Client*>::iterator it = _clients.find(_poll_fds[i].fd);

                    if (it == _clients.end())
                        removed = removeClient(i);
                    else if (_sender.handleClientWrite(_poll_fds[i], *(it->second)))
                        removed = removeClient(i);
                }
            }
            // Si non supprime, removeClient
            if (!removed && i < _poll_fds.size() && (_poll_fds[i].revents & (POLLERR | POLLHUP | POLLNVAL)))
            {
                if (!isServerSocket(_poll_fds[i].fd))
                    removed = removeClient(i);
            }

            if (!removed)   // rien n'a ete efface, on passe a l'elt suivant
                ++i;
        }
        checkCgiProcesses();
        checkOrphanCgis();
        compactPollFds();
        checkClientTimeouts(std::time(NULL), CLIENT_TIMEOUT_SEC);
    }
}

Server::~Server()
{
    for (size_t i = 0; i < _server_sockets.size(); i++)
    {
        if (_server_sockets[i] != -1)
            close(_server_sockets[i]);
    }

    for (std::map<int, Client*>::iterator it =
        _clients.begin(); it != _clients.end(); ++it)
    {
        delete it->second;
    }

    _clients.clear();

    for (size_t i = 0; i < _orphanCgis.size(); ++i)
    {
        delete _orphanCgis[i];
    }

    _orphanCgis.clear();
    _cgiFds.clear();
    _poll_fds.clear();
}

// déterminer si un descripteur appartient à un CGI
bool Server::isCgiFd(int fd) const
{
    return _cgiFds.find(fd) != _cgiFds.end();
}

void Server::registerCgiFd(int fd, int clientFd, short events)
{
    if (fd < 0 || isCgiFd(fd))
        return;

    struct pollfd cgi_poll;

    cgi_poll.fd = fd;
    cgi_poll.events = events;
    cgi_poll.revents = 0;

    _poll_fds.push_back(cgi_poll);
    _cgiFds[fd] = clientFd;
}

void Server::unregisterCgiFd(int fd)
{
    _cgiFds.erase(fd);

    for (size_t i = 0; i < _poll_fds.size(); ++i)
    {
        if (_poll_fds[i].fd == fd)
        {
            _poll_fds[i].fd = -1;
            _poll_fds[i].events = 0;
            _poll_fds[i].revents = 0;
            return;
        }
    }
}

Client *Server::getCgiClient(int fd) const
{
    std::map<int, int>::const_iterator cgiIt =
        _cgiFds.find(fd);

    if (cgiIt == _cgiFds.end())
        return NULL;

    std::map<int, Client*>::const_iterator clientIt =
        _clients.find(cgiIt->second);

    if (clientIt == _clients.end())
        return NULL;

    return clientIt->second;
}

//Traiter les évènements CGI
void Server::handleCgiEvent(int fd, short revents)
{
    Client *client = getCgiClient(fd);

    if (client == NULL || !client->hasCgi())
    {
        unregisterCgiFd(fd);
        return;
    }

    CgiHandler *cgi = client->getCgi();

    int inputFd = cgi->getInputFd();
    int outputFd = cgi->getOutputFd();

    bool success = true;

    if (revents & POLLNVAL)
        success = false;

    else if (fd == inputFd)
    {
        if (revents & (POLLERR | POLLHUP))
            success = false;

        else if (revents & POLLOUT)
            success = cgi->writeInput();
    }
    else if (fd == outputFd)
    {
        if (revents & (POLLIN | POLLHUP))
            success = cgi->readOutput();

        else if (revents & POLLERR)
            success = false;
    }
    else
    {
        unregisterCgiFd(fd);
        return;
    }

    if (!success)
        cgi->fail();

    if (inputFd != -1 && cgi->getInputFd() == -1)
        unregisterCgiFd(inputFd);

    if (outputFd != -1 && cgi->getOutputFd() == -1)
        unregisterCgiFd(outputFd);
}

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

void Server::checkCgiProcesses()
{
    std::map<int, Client *>::iterator it;

    for (it = _clients.begin(); it != _clients.end(); ++it)
    {
        Client *client = it->second;

        if (!client->hasCgi())
            continue;

        CgiHandler *cgi = client->getCgi();

        int inputFd = cgi->getInputFd();
        int outputFd = cgi->getOutputFd();

        if (!cgi->checkProcess())
            cgi->fail();

        if (!cgi->isFinished())
            cgi->checkTimeout();

        if (inputFd != -1 && cgi->getInputFd() == -1)
            unregisterCgiFd(inputFd);

        if (outputFd != -1 && cgi->getOutputFd() == -1)
            unregisterCgiFd(outputFd);

        // Finalisation du CGI
        if (cgi->isFinished())
            finalizeCgi(*client);
    }
}

void Server::detachClientCgi(Client &client)
{
    if (!client.hasCgi())
        return;

    CgiHandler *cgi = client.getCgi();

    _orphanCgis.push_back(cgi);

    client.releaseCgi();

    int inputFd = cgi->getInputFd();
    int outputFd = cgi->getOutputFd();

    if (inputFd != -1)
        unregisterCgiFd(inputFd);

    if (outputFd != -1)
        unregisterCgiFd(outputFd);

    cgi->terminate();
}

void Server::checkOrphanCgis()
{
    size_t i = 0;

    while (i < _orphanCgis.size())
    {
        CgiHandler *cgi = _orphanCgis[i];

        if (!cgi->checkProcess())
            cgi->fail();

        if (cgi->hasExited())
        {
            delete cgi;

            _orphanCgis.erase(
                _orphanCgis.begin() + i);
        }
        else
            ++i;
    }
}

void Server::registerClientCgi(Client &client)
{
    if (!client.hasCgi())
        return;

    CgiHandler *cgi = client.getCgi();

    int inputFd = cgi->getInputFd();
    int outputFd = cgi->getOutputFd();

    if (inputFd != -1)
        registerCgiFd(inputFd, client.getFd(), POLLOUT);

    if (outputFd != -1)
        registerCgiFd(outputFd, client.getFd(), POLLIN);
}

// responsable de la finalisation du traitement CGI
void Server::finalizeCgi(Client &client)
{
    CgiHandler *cgi = client.getCgi();

    if (cgi == NULL || !cgi->isFinished())
        return;

    HttpResponse response;
    HttpHandler handler(_router);

    if (cgi->hasTimedOut())
    {
        response = handler.errorResponse(
            client.getRoute().server, 504);
    }
    else if (!cgi->isSuccessful())
    {
        response = handler.errorResponse(
            client.getRoute().server, 502);
    }
    else if (!cgi->buildResponse(response))
    {
        response = handler.errorResponse(
            client.getRoute().server, 502);
    }

    response.setHeader("Connection", "close");

    for (std::size_t i = 0; i < _poll_fds.size(); ++i)
    {
        if (_poll_fds[i].fd == client.getFd())
        {
            _poll_fds[i].events &= ~POLLIN;

            _sender.queueResponse(
                _poll_fds[i], client, response, true);

            break;
        }
    }

    client.clearCgi();
    client.getParser().reset();
    client.setRoute(Router::Result());
}

