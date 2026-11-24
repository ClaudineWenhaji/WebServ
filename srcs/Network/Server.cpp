
// -------- la boucle d'événements non bloquante (poll),
// -------- l'acceptation des clients et la réception de leurs données.

#include "../../includes/Server.hpp"

#include "../../includes/HttpRequest.hpp"
#include "../../includes/HttpResponse.hpp"
#include "../../includes/HttpHandler.hpp"

#include "../../includes/ServerConfig.hpp"

#include <sys/socket.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <iostream>
#include <sstream>
#include <cstring>


#include <csignal>
extern volatile sig_atomic_t g_running;

Server::Server(const std::vector<ServerConfig> &configs): _configs(configs)
{
    if (_configs.empty())
    {
        throw std::runtime_error("Error: No Server configuration provided");
    }

    // éviter de faire deux fois bind() sur le même endpoint (interface, port) 
    // Dedupliquer les couples (interface, port) si deux blocs server écoutent sur le même port 
    // (sinon le second bind() échouera avec EADDRINUSE).

    // deduplication et regroupement via std::map 
    // endpointMap associe chaque paire (interface, port) à la liste std::vector<ServerConfig> 
    // de tous les blocs server qui écoutent sur ce même couple
    
    std::map<std::pair<std::string, int>, std::vector<ServerConfig> > endpointMap;

    for (size_t i = 0; i < _configs.size(); ++i)
    {
        for (size_t j = 0; j < _configs[i].listens.size(); ++j)
        {
            endpointMap[_configs[i].listens[j]].push_back(_configs[i]);
        }
    }
    if (endpointMap.empty())
        throw std::runtime_error("Error: No listen directive found in configuration");

    for (std::map<std::pair<std::string, int>, std::vector<ServerConfig> >::const_iterator it = endpointMap.begin(); it != endpointMap.end(); ++it)
    {
        const std::string &interface = it->first.first;
        int port = it->first.second;

        int server_socket = socket(AF_INET, SOCK_STREAM, 0);   // AF_INET: IPv4 protocol   SOCK_STREAM: TCP socket
    
        if (server_socket < 0)
        {
            throw std::runtime_error("Error: Socket creation  failed");
        }

        // --- Permet de réutiliser le port immédiatement après si on relance le serveur juste apres l'avoir ferme 
        int opt = 1;
        setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        // Rend le socket non-bloquant
        if (fcntl(server_socket, F_SETFL, O_NONBLOCK) < 0)
        {
            close(server_socket);
            throw std::runtime_error("Error: fcntl failed.");
        }

        // --------- Configuration of IP's Address and Port avec bind() et listen() --------- //

        // Definir l'adresse du serveur

        struct sockaddr_in server_address;
        std::memset(&server_address, 0, sizeof(server_address));
        server_address.sin_family = AF_INET;
        server_address.sin_port = htons(static_cast<uint16_t>(port));   // convertit le port: passer du format processeur au format reseau (network byte order)
        
        if (interface == "0.0.0.0" || interface == "*")
            server_address.sin_addr.s_addr = htonl(INADDR_ANY);         // accept connections on any IP
        else
        {
            int addr = inet_pton(AF_INET, interface.c_str(), &server_address.sin_addr);
            if (addr != 1)
            {
                close(server_socket);
                std::stringstream ss;
                ss << "Error: invalid listen interface '" << interface << "'";
                throw std::runtime_error(ss.str());
            }
        }

        // 1. On Lie le socket du serveur a l'adresse IP de la Machine
        // bind(): associe le socket au couple IP/Port

        if (bind(server_socket, (struct sockaddr*)&server_address, sizeof(server_address)) < 0)
        {
            close(server_socket);
            std::stringstream ss;
            ss << "Error: bind failed on port " << port;
            throw std::runtime_error(ss.str());
        }

        // 2. Ecoute les connections entrantes
        // listen(): met le socket serveur en mode écoute 
        // en autorisant une file d'attente maximale définie par le système

        if (listen(server_socket, SOMAXCONN) < 0) // Sur Linux, SOMAXCONN = 128
        {
            close(server_socket);
            throw std::runtime_error("Error: listen failed");
        }

        _server_sockets.push_back(server_socket);
        _listen_to_configs[server_socket] = it->second;

        // --------------- END OF BIND AND LISTEN ------------//

        // Configurer le socket du serveur pour qu'il soit surveillé par poll()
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

namespace
{
    std::string toLowerCopy(const std::string &str)
    {
        std::string out = str;
        for (size_t i = 0; i < out.size(); ++i)
        {
            if (out[i] >= 'A' && out[i] <= 'Z')
                out[i] = static_cast<char>(out[i] - 'A' + 'a');
        }
        return out;
    }

    std::string stripPort(const std::string &hostHeader)
    {
        size_t pos = hostHeader.find(':');
        if (pos == std::string::npos)
            return hostHeader;
        return hostHeader.substr(0, pos);
    }
}

const ServerConfig& Server::selectServerConfig(int server_fd, const HttpRequest& req) const
{
    std::map<int, std::vector<ServerConfig> >::const_iterator it = _listen_to_configs.find(server_fd);
    if (it == _listen_to_configs.end() || it->second.empty())
        return _configs[0];

    const std::vector<ServerConfig> &candidates = it->second;
    std::string host = toLowerCopy(stripPort(req.getHeader("host")));

    if (!host.empty())
    {
        for (size_t i = 0; i < candidates.size(); ++i)
        {
            for (size_t j = 0; j < candidates[i].serverNames.size(); ++j)
            {
                if (toLowerCopy(candidates[i].serverNames[j]) == host)
                    return candidates[i];
            }
        }
        return candidates[0];
    }
    return candidates[0];
}

void Server::acceptNewConnection(int server_fd)
{
    while (true)
    {
        struct sockaddr_in client_address;
        socklen_t client_len = sizeof(client_address);

        //int client_socket = accept(server_fd, NULL, NULL);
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


bool Server::handleDisconnectError(int client_fd, ssize_t bytes_read, size_t i)
{
    int server_fd = -1;

    std::map<int, Client*>::iterator it = _clients.find(client_fd);
    if (it != _clients.end())
        server_fd = it->second->getServerFd();

    if (bytes_read == 0)
    {
        std::cout << "Client (fd: " << client_fd << ") disconnected cleanly from server fd: " 
                  << server_fd << std::endl;
    }
    else
    {
        std::cerr << "Error: recv returned " 
                  << bytes_read << " on fd" << client_fd << std::endl;
    }
    return removeClient(i);
}

void Server::queueResponse(size_t i, Client* client, const HttpResponse &res, bool closeAfter)
{
    std::string serialized = res.serialize();
    if (!serialized.empty())
    {
        client->appendWriteData(serialized);
        _poll_fds[i].events |= POLLOUT;
    }
    if (closeAfter)
        client->setCloseAfterWrite(true);
}

bool Server::processCompleteRequest(int client_fd, Client* client, size_t i)
{
   // Je recupere la requete analysee
    HttpParser& parser = client->getParser();
    const HttpRequest& req = parser.getRequest();

    //std::cout << "Method: " << req.getMethod() << std::endl;
    //std::cout << "URI:    " << req.getUri() << std::endl;

    const ServerConfig& serverCfg = selectServerConfig(client->getServerFd(), req);
    parser.setMaxBodySize(serverCfg.maxBodySize);

    // je prepare la reponse HTTP 
    HttpHandler handler(serverCfg);
    HttpResponse res = handler.handleRequest(req);

    bool closeAfter(toLowerCopy(req.getHeader("connection")) == "close");
    if (closeAfter)
        res.setHeader("Connection", "close");

    queueResponse(i, client, res, closeAfter);

    // Reinitialiser le parseur pour la prochaine requete sur la meme connection
    parser.reset();
    (void)client_fd;
    return false;

    // si on laisse une connexion ouverte sans vider le buffer ou reset le parseur
    // la requete precedente reste stockee dans le buffer
    // si le meme client envoie une 2e requete plus tard
    // buffer = ancienne requete + nouvelle requete
    // donc il faut vider sinon le parseur aura des problemes
}

bool Server::sendParseErrorResponse(int client_fd, int error_code, size_t i)
{
    std::cerr << "HTTP Parsing Error: code " << error_code << std::endl;

    HttpResponse res;
    res.setStatusCode(error_code);

    std::stringstream err_body;
    err_body << "<h1>HTTP Error " << error_code << "</h1>";
    res.setBody(err_body.str());
    res.setHeader("Content-Type", "text/html");
    res.setHeader("Connection", "close");

    std::map<int, Client *>::iterator it = _clients.find(client_fd);
    if (it == _clients.end())
        return removeClient(i);

    Client* client = it->second;
    queueResponse(i, client, res, true);
    (void)client_fd;
    return false;
/*
    std::string response = res.serialize();
    send(client_fd, response.c_str(), response.size(), 0);

    return removeClient(i);
*/
}

bool Server::handleClientWrite(size_t i)
{
    int client_fd = _poll_fds[i].fd;
    
    std::map<int, Client*>::iterator it = _clients.find(client_fd);
    if (it== _clients.end())
        return removeClient(i);

    Client *client = it->second;
    const std::string &buf = client->getWriteBuffer();
    if (buf.empty())
    {
        _poll_fds[i].events &= ~POLLOUT;
        if (client->shouldCloseAfterWrite())
            return removeClient(i);
        return false;
    }
    
    ssize_t sent = send(client_fd, &buf[0], buf.size(), 0);
    if (sent <= 0)
    {
        std::cerr << "Error: send returned " << sent << " on fd " << client_fd << std::endl;
        return removeClient(i);
    }

    client->eraseWriteData(static_cast<size_t>(sent));

    if (!client->hasPendingWrite())
    {
        _poll_fds[i].events &= ~POLLOUT;

        if (client->shouldCloseAfterWrite())
        {
            std::cout << "Closing connection for client " << client_fd
                      << " after sending response." << std::endl;
            return removeClient(i);
        }
    }

    return false;
}

// lorsqu'un client existant envoie des données (ou se déconnecte)
bool Server::handleClientData(size_t i)
{
    int client_fd = _poll_fds[i].fd;
    char buffer[1024];

    // recv(): Lit les octets envoyes par le client et les stocke dans buffer
    ssize_t bytes_read = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
    std::cout << "recv " << bytes_read << " bytes on fd " << client_fd << std::endl;

    if (bytes_read <= 0)
        return handleDisconnectError(client_fd, bytes_read, i);

    // qd un client est accepte, fd est incremente dans _poll_fds et son objet Client* dans _clients
    // Client* contient HttpParser
    // se rassurer que _poll_fds et _clients sont synchronises sinon segfault ou boucle infinie
    std::map<int, Client*>::iterator client_it = _clients.find(client_fd);
    if (client_it == _clients.end())
        return removeClient(i);

    Client* client = client_it->second;
    HttpParser& parser = client->getParser();

    const ServerConfig& serverCfg = selectServerConfig(client->getServerFd(), parser.getRequest());
    parser.setMaxBodySize(serverCfg.maxBodySize);

    std::string remaining(buffer, static_cast<size_t>(bytes_read));

    // J'alimente le parseur avec les donnees clients brutes recues
    while (!remaining.empty())
    {
        size_t consumed = 0;
        HttpParser::ParseResult result = parser.feed(remaining, consumed);
        if (consumed > remaining.size())
            consumed = remaining.size();
        remaining.erase(0, consumed);

        if (result == HttpParser::PARSE_COMPLETE)
        {
            std::cout << "Complete HTTP request received!" << std::endl;
            processCompleteRequest(client_fd, client, i);
            parser.reset();
            continue;
        }
        if (result == HttpParser::PARSE_INCOMPLETE)
        {
            std::cout << "Request incomplete, waiting for more data..." << std::endl;
            return false;
        }
        int errCode = parser.getErrorCode();
        if (errCode == 0)
            errCode = 400;
        sendParseErrorResponse(client_fd, errCode, i);
        parser.reset();
        return false;
    }
    return false;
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
{
    while (g_running)
    //while (true)
    {
        // Le serveur se met en pause et attend qu'un evenement se produise sur l'un des fds surveilles
        // int poll(struct pollfd *fds, nnfds_t nfds, int timeout)

        if (_poll_fds.empty())
            break;

        int num_events = poll(&_poll_fds[0], _poll_fds.size(), -1);         // -1: Pas de timeout (on attend indefinitivement qu'il se passe quelque chose)                                                                     // sinon par exemple 2500 2.5 second timeout // if (num_events == 0)                                                                                                                //    std::cout << "Poll timed out!" << std::endl;
        if (num_events < 0 || !g_running)
            break;

        // une fois le serveur reveille par poll, on parcourt tous les fds pour voir lesquels ont une activite (revents)
        //while (i < _poll_fds.size() && g_running)
        size_t i = 0;
        while (i < _poll_fds.size())
        {
            // removed:  sert à savoir si l'elt i vient d'etre efface de _poll_fds
            // pendant le tour de boucle en cours,
            // afin de decider si on doit incrementer i (++i) ou non

            bool removed = false;                       // removed:  sert à savoir si l'elt i vient d'etre efface de _poll_fds 
                                                        // pendant le tour de boucle en cours, afin de decider si on doit incrementer i (i++) ou non
            // Si evenement de lecture (POLLIN)
            if (_poll_fds[i].revents & POLLIN)
            {
                int current_fd = _poll_fds[i].fd;
                if (isServerSocket(current_fd))
                    acceptNewConnection(current_fd);     // on fait un accept pour creer un lien avec le client

                else                                     // s'il provient d'un client, 
                    removed = handleClientData(i);       // on fait un recv pour lire sa requete HTTP. l'elt i a ete efface,
                                                         // handleClientData(i) ferme et supprime le client i (_poll_fds.erase(_poll_fds.begin() + i)), 
                                                         // le vecteur se décale 
            }

            if (!removed && i < _poll_fds.size() && (_poll_fds[i].revents & POLLOUT))
            {
                if (!isServerSocket(_poll_fds[i].fd))
                    removed = handleClientWrite(i);
            }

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

