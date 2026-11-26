
// -------- la boucle d'événements non bloquante (poll),
// -------- l'acceptation des clients et la réception de leurs données.
// -------- et renvoi de la reponse

#include "../../includes/Server.hpp"
#include "../../includes/Client.hpp"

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

extern volatile sig_atomic_t g_running;

Server::Server(const std::vector<ServerConfig> &configs)
    : _configs(configs), _receiver(_configs, _listen_to_configs), _sender()
{
    if (_configs.empty())
        throw std::runtime_error("Error: No Server configuration provided");

    // eviter de faire deux fois bind() sur le meme endpoint (interface, port) 
    // deduplication des couples (interface, port) via endpointMap et regroupement via std::map 
    
    std::map<std::pair<std::string, int>, std::vector<ServerConfig> > endpointMap;
    for (size_t i = 0; i < _configs.size(); ++i)
    {
        for (size_t j = 0; j < _configs[i].listens.size(); ++j)
            endpointMap[_configs[i].listens[j]].push_back(_configs[i]); // regroupe dans un std::vector<ServerConfig> tous les blocs server 
                                                                        // qui partagent le meme couple (interface, port)
    }

    if (endpointMap.empty())    // si aucune directive listen n'est presente.
        throw std::runtime_error("Error: No listen directive found in configuration");

    // Craation et configuration de chaque socket SERVER d'ecoute
    for (std::map<std::pair<std::string, int>, std::vector<ServerConfig> >::const_iterator it = endpointMap.begin(); it != endpointMap.end(); ++it)
    {
        const std::string &interface = it->first.first;
        int port = it->first.second;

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
        _listen_to_configs[server_socket] = it->second; // associe la liste des configs dans _listen_to_configs[server_socket]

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
    
        // Configurer le socket du client pour qu'il soit surveillé par poll()
        struct pollfd client_poll;
        client_poll.fd = client_socket;
        client_poll.events = POLLIN;        // surveille quand le client enverra une requete HTTP
        client_poll.revents = 0;            // aucune activite encore sur le client

        _poll_fds.push_back(client_poll);
        _clients[client_socket] = new Client(client_socket, server_fd); // allocation dynamique

        std::cout << "New Client connected on Server Socket " << server_fd 
                  << " (client fd: " << client_socket << ")" << std::endl;
    }
}

// NETTOYAGE 
// recupere le fd à l'indice i, 
// supprime et delete l'objet Client* dans _clients 
// retire l'elt  de _poll_fds

bool Server::removeClient(size_t i)
{
    int client_fd = _poll_fds[i].fd;

    std::map<int, Client*>::iterator it = _clients.find(client_fd);
    if (it != _clients.end())
    {
        delete it->second;
        _clients.erase(it);
    }

    _poll_fds.erase(_poll_fds.begin() + i);
    return true;
}

bool Server::isServerSocket(int fd) const
{
    for (size_t i = 0; i < _server_sockets.size(); ++i)
    {
        if (_server_sockets[i] == fd)
            return true;
    }
    return false;
}

void Server::runServer()
{   //while (i < _poll_fds.size() && g_running)
    while (g_running)
    {
        // Le serveur se met en pause et attend qu'un evenement se produise sur l'un des fds surveilles
        // int poll(struct pollfd *fds, nnfds_t nfds, int timeout)

        if (_poll_fds.empty())
            break;

        int num_events = poll(&_poll_fds[0], _poll_fds.size(), -1);         // -1: Pas de timeout (on attend indefinitivement qu'il se passe quelque chose)                                                                     // sinon par exemple 2500 2.5 second timeout // if (num_events == 0)                                                                                                                //    std::cout << "Poll timed out!" << std::endl;
        if (num_events < 0 || !g_running)
            break;

        // une fois le serveur reveille par poll, on parcourt tous les fds pour voir lesquels ont une activite (revents)

        size_t i = 0;
        while (i < _poll_fds.size())
        {
            bool removed = false;                       // removed:  pour ne pas faire ++i si l'elt i a ete supprime et _poll_fds decale
                                                        // sert à savoir si l'elt i vient d'etre efface de _poll_fds 
            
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
                        removed = removeClient(i);
                    else if (_receiver.receiveAndProcess(_poll_fds[i], *(it->second), _sender)) // on fait un recv pour lire sa requete HTTP. l'elt i a ete efface,
                        removed = removeClient(i);                                                                                 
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
    }
}

Server::~Server()
{
    for (size_t i = 0; i < _server_sockets.size(); i++)
    {
        if (_server_sockets[i] != -1)
            close(_server_sockets[i]);

    }
    // Nettoyage de tous les clients connectés restants
    for (std::map<int, Client*>::iterator it = _clients.begin(); it != _clients.end(); ++it)
    {
        delete it->second; // detruit le client et ferme aussi automatiquement son socket
    }
    _clients.clear();
    _poll_fds.clear();
}

