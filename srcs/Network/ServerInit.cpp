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
#include <set>

void Server::closeServerSockets()
{
    for (size_t i = 0; i < _server_sockets.size(); ++i)
    {
        if (_server_sockets[i] != -1)
        {
            close(_server_sockets[i]);
            _server_sockets[i] = -1;
        }
    }
}

// Initialisation des sockets d'ecoute
Server::Server(const std::vector<ServerConfig> &configs)
    : _configs(configs), 
      _router(_configs), 
      _cgiManager(_poll_fds, _clients, _router, _sender),
      _receiver(_router, _fdToEndpoint), 
      _sender()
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
        {
            closeServerSockets();
            throw std::runtime_error("Error: Socket creation  failed");
        }
        // --- Permet de reutiliser rapidement le port apres un redemarrage
        int opt = 1;
        setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        // Rend le socket non-bloquant
        if (fcntl(server_socket, F_SETFL, O_NONBLOCK) < 0)
        {
            close(server_socket);
            closeServerSockets();
            throw std::runtime_error("Error: fcntl failed.");
        }
        // FD_CLOEXEC ordonne au SE si ce processus lance un autre 
        //programme via exec (a cause de Fork), ferme automatiquement le fd
        if (fcntl(server_socket, F_SETFD, FD_CLOEXEC) < 0)
        {
            close(server_socket);
            closeServerSockets();
            throw std::runtime_error("Error: FD_CLOEXEC failed.");
        }

        // Configuration of IP's Address and Port avec bind() et listen()
        struct sockaddr_in server_address;
        std::memset(&server_address, 0, sizeof(server_address));
        server_address.sin_family = AF_INET;
        server_address.sin_port = htons(static_cast<uint16_t>(port));   // convertit le port: passer du format processeur au format reseau (network byte order)

        if (interface == "0.0.0.0" || interface == "*")
            server_address.sin_addr.s_addr = htonl(INADDR_ANY);         // lie sur INADDR_ANY (toutes les interfaces IPv4 locales).
        else
        {
            // IP litterale via inet_pton
            int addr = inet_pton(AF_INET, interface.c_str(), &server_address.sin_addr);
            if (addr != 1)
            {
                close(server_socket);
                closeServerSockets();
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
            closeServerSockets();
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
            closeServerSockets();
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

Server::~Server()
{
    closeServerSockets();

    for (std::map<int, Client*>::iterator it = _clients.begin(); it != _clients.end(); ++it)
        delete it->second;

    _clients.clear();
    _cgiManager.cleanupAll();
    _poll_fds.clear();
}