// -------- création du socket d'écoute,
// -------- la boucle d'événements non bloquante (poll),
// -------- l'acceptation des clients et la réception de leurs données.

#include "../../includes/Server.hpp"
#include "../../includes/HttpRequest.hpp"
#include "../../includes/HttpResponse.hpp"
#include "../../includes/HttpHandler.hpp"

#include <sys/socket.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <iostream>
#include <sstream>
#include <cerrno>
#include <cstring>

Server::Server(const std::vector<int> &ports)
{
    if (ports.empty())
    {
        throw std::runtime_error("Error: No ports provided in configuration");
    }

    for (size_t i = 0; i < ports.size(); i++)
    {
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
            throw std::runtime_error("Error: tcntl failed.");
        }

        // --------- Configuration of IP's Address and Port avec bind() et listen() --------- //

        // On definit l'adresse du serveur

        struct sockaddr_in server_address;
        std::memset(&server_address, 0, sizeof(server_address));
        server_address.sin_family = AF_INET;
        server_address.sin_port = htons(ports[i]);              // convertit le port: passer du format processeur au format reseau (network byte order)
        server_address.sin_addr.s_addr = htonl(INADDR_ANY);     // accept connections on any IP


        // 1. On Lie le socket du serveur a l'adresse IP de la Machine
        // bind(): associe le socket au couple IP/Port

        if (bind(server_socket, (struct sockaddr*)&server_address, sizeof(server_address)) < 0)
        {
            close(server_socket);
            std::stringstream ss;
            ss << "Error: bind failed on port " << ports[i];
            throw std::runtime_error(ss.str());
        }

        // 2. Ecoute les connections entrantes
        // listen(): met le socket serveur en mode écoute 
        // en autorisant une file d'attente maximale définie par le système

        if (listen(server_socket, SOMAXCONN) < 0) // Sur Linux, SOMAXCONN = 128
        {
            close(server_socket);
            throw std::runtime_error("Error: Error: listen failed");
        }

        _server_sockets.push_back(server_socket);
        // --------------- END OF BIND AND LISTEN ------------//

        // Configurer le socket du serveur pour qu'il soit surveillé par poll()
        struct pollfd server_poll;
        server_poll.fd = server_socket;    
        server_poll.events = POLLIN;        // events: evenements attendus pour lecture
        server_poll.revents = 0;            // evenements detectes
        _poll_fds.push_back(server_poll);

        std::cout << "Server listening on port : " << ports[i] << " (fd: " << server_socket << ")" << std::endl;
    }
}

void Server::acceptNewConnection(int server_fd)
{
    struct sockaddr_in client_address;
    socklen_t client_len = sizeof(client_address);

    //int client_socket = accept(server_fd, NULL, NULL);
    int client_socket = accept(server_fd, (struct sockaddr*)&client_address, &client_len);
                
    if (client_socket < 0)
    {
        std::cerr << "Error: accept failed -> " << strerror(errno) << std::endl;
        return;
    }

    fcntl(client_socket, F_SETFL, O_NONBLOCK);
                    
    struct pollfd client_poll;
    client_poll.fd = client_socket;
    client_poll.events = POLLIN;        // surveille quand le client enverra une requete HTTP
    client_poll.revents = 0;            // aucune activite encore sur le client

    _poll_fds.push_back(client_poll);
    _clients[client_socket] = new Client(client_socket, server_fd); // allocation dynamique

    std::cout << "New Client connected on Server Socket " << server_fd << "!" << std::endl;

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

    close(client_fd);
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
        std::cout << "Client (fd: " << client_fd << ") disconnected cleanly from server fd: " << server_fd << std::endl;
    }
    else
    {
        if (errno == EAGAIN || errno == EWOULDBLOCK) // Mode NON Bloquant - aucun octet disponible a lire. Pas une erreur juste return
            return false;

        // vraie erreur system
        std::cerr << "Error: recv failed -> " << strerror(errno) << " (errno: " << errno << ")" << std::endl;
    }
    return removeClient(i);
}

bool Server::processCompleteRequest(int client_fd, Client* client, size_t i)
{
   // Je recupere la requete analysee
    HttpParser& parser = client->getParser();
    const HttpRequest& req = parser.getRequest();
    std::cout << " Method: " << req.getMethod() << std::endl;
    std::cout << " URI:    " << req.getUri() << std::endl;

    // je prepare la reponse HTTP 
    HttpHandler handler("www");
    HttpResponse res = handler.handleRequest(req);

    // J'envoie la reponse au client
    std::string response = res.serialize();
    send(client_fd, response.c_str(), response.size(), 0);

    // On verifie si le client veut fermer la connection
    if(req.getHeader("Connection") == "close")
    {
        std::cout << "Closing connection for client  " << client_fd << " (Connection: close)." << std::endl;
        return removeClient(i);
    }
    // Reinitialiser le parseur pour la prochaine requete sur la meme connection
    parser.reset();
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

    std::string response = res.serialize();
    send(client_fd, response.c_str(), response.size(), 0);
            
    return removeClient(i);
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

    Client* client = _clients[client_fd];
    size_t consumed = 0;
    std::string data(buffer, bytes_read);

    // J'alimente le parseur avec les donnees clients brutes recues
    HttpParser& parser = client->getParser();
    HttpParser::ParseResult result = parser.feed(data, consumed);

    if (result == HttpParser::PARSE_COMPLETE)
    {          
        std::cout << "Complete HTTP request received!" << std::endl;
        return processCompleteRequest(client_fd, client, i);
    }
    if (result == HttpParser::PARSE_INCOMPLETE)
    {
        std::cout << "Request incomplete, waiting for more data..." << std::endl;
        return false;
    }
    return sendParseErrorResponse(client_fd, client->getParser().getErrorCode(), i);
}

void Server::runServer()
{
    while (true)
    {
        // Le serveur se met en pause et attend qu'un evenement se produise sur l'un des fds surveilles
        // int poll(struct pollfd *fds, nnfds_t nfds, int timeout) 
                    /*struct pollfd {
                        int fd;         // the socket descriptor
                        short events;   // donnees a lire ou encore nouvelle connexion prete a etre acceptee
                        short revents;  // evenements retournes qui se sont reellement produits
                    };*/

        int num_events = poll(_poll_fds.data(), _poll_fds.size(), -1);         // -1: Pas de timeout (on attend indefinitivement qu'il se passe quelque chose)
                                                                               // sinon par exemple 2500 2.5 second timeout // if (num_events == 0)
                                                                                                                         //    std::cout << "Poll timed out!" << std::endl;
        if (num_events < 0)
        {
            if (errno == EINTR) 
                continue;
            break;
        }

        // une fois le serveur reveille par poll, on parcourt tous les fds pour voir lesquels ont une activite (revents)

        //for (size_t i = 0; i < _poll_fds.size(); i++)
        size_t i = 0;
        while (i < _poll_fds.size())
        {
            bool removed = false;
            // removed:  sert à savoir si l'elt i vient d'etre efface de _poll_fds 
            // pendant le tour de boucle en cours, 
            // afin de decider si on doit incrementer i (i++) ou non


            // Si evenement de lecture (POLLIN)
            if (_poll_fds[i].revents & POLLIN)
            {
                int current_fd = _poll_fds[i].fd;
                bool is_server_socket = false;

                for (size_t j = 0; j < _server_sockets.size(); j++)
                {
                    if (current_fd == _server_sockets[j])   
                    {
                        is_server_socket = true;
                        break;
                    }
                }
                if (is_server_socket)                   // si l'evenement provient du serveur d'ecoute, 
                                                        // nouvelle connexion entrante
                                                         // on fait un accept pour creer un lien avec le client
                    acceptNewConnection(current_fd);
            
                else                                     // s'il provient d'un client, 
                                                         // on fait un recv pour lire sa requete HTTP                          
                    removed = handleClientData(i);       // l'elt i a ete efface,
                                                         // handleClientData(i) ferme et supprime le client i (_poll_fds.erase(_poll_fds.begin() + i)), 
                                                         // le vecteur se décale 
            }
            if (!removed)   // rien n'a ete efface, on passe a l'elt suivant
                i++;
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
}

