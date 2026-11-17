// -------- création du socket d'écoute, 
// -------- la boucle d'événements non bloquante (poll), 
// -------- l'acceptation des clients et la réception de leurs données.

#include "../../includes/Server.hpp"
#include "../../includes/HttpRequest.hpp"
#include "../../includes/HttpResponse.hpp"

#include <sys/socket.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <iostream>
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
        server_address.sin_addr.s_addr = htonl(INADDR_ANY); // accept connections on any IP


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

    std::cout << "New Client connected on server socket " << server_fd << "!" << std::endl;

}

// lorsqu'un client existant envoie des données (ou se déconnecte)
void Server::handleClientData(size_t i)
{
    int client_fd = _poll_fds[i].fd;
    char buffer[1024];
    
    // recv(): Lit les octets envoyes par le client et les stocke dans buffer
    //int bytes_read = recv(client_fd, buffer, sizeof(buffer) - 1, 0); 
    ssize_t bytes_read = recv(client_fd, buffer, sizeof(buffer) - 1, 0);           
    
    if (bytes_read <= 0)
    {
        int server_fd = -1;
        if (_clients.find(client_fd) != _clients.end())
            server_fd = _clients[client_fd]->getServerFd();

        if (bytes_read == 0)
        {
            std::cout << "Client (fd: " << client_fd << ") disconnected cleanly from server fd: " << server_fd << std::endl;
        }
        else
        {
            if (errno == EAGAIN || errno == EWOULDBLOCK) // Mode NON Bloquant - aucun octet disponible a lire. Pas une erreur juste return
                return;

            // vraie erreur system
            std::cerr << "Error: recv failed -> " << strerror(errno) << " (errno: " << errno << ")" << std::endl;
        }

        if (_clients.find(client_fd) != _clients.end())
        {
            delete _clients[client_fd];         // appelle de destructeur de l'objet Client
            _clients.erase(client_fd);          // supprime le client
        }
        close(client_fd);
        _poll_fds.erase(_poll_fds.begin() + i); // poll arrete de le surveiller
         --i;
    }
    else
    {
        /*buffer[bytes_read] = '\0';
        if (_clients.find(client_fd) != _clients.end()) 
        {
            // On accumule les données dans le buffer interne du client concerné
            _clients[client_fd]->appendData(buffer, bytes_read);
        }
        std::cout << "Request chunk received from client_fd: " << client_fd << std::endl;*/
        
        // TODO: Vérifier si la requête HTTP est complète pour l'envoyer au parseur

        Client* client = _clients[client_fd];
        HttpParser& parser = client->getParser();
        size_t consumed = 0;

        // J'alimente le parseur avec les donnees clients brutes recues
        std::string data(buffer, bytes_read);
        HttpParser::ParseResult result = parser.feed(data, consumed);

        if (result == HttpParser::PARSE_COMPLETE)
        {
            std::cout << "Complete HTTP request received!" << std::endl;

            // Je recupere la requete analysee
            const HttpRequest& req = parser.getRequest();
            std::cout << " Method: " << req.getMethod() << std::endl;
            std::cout << " URI:    " << req.getUri() << std::endl;

            // je prepare la reponse HTTP 
            
            // J'analyse par exemple ce que le client demande 
            // (ex: req.getPath() ou fichier html, page d'erreur, script CGI, etc...)
            //std::string filepath = "www/index.html"; // chemin par défaut

            HttpResponse res;
            std::string filepath = "www" + req.getUri();
            if (filepath[filepath.size() - 1] == '/')
                filepath += "index.html";

            // tentative d'ouverture du fichier sur le disque
            std::ifstream file(filepath.c_str(), std::ios::binary);
            if (file.is_open()) 
            {
                std::stringstream content;
                content << file.rdbuf();
                res.setStatusCode(200);
                res.setBody(content.str());
            } 
            else 
            {
                res.setStatusCode(404);
                res.setBody("<h1>404 Not Found</h1>");
            }

            // J'envoie la reponse au client
            std::string response = res.serialize();
            send(client_fd, response.c_str(), response.size(), 0);

            // On verifie si le client veut fermer la connection

            bool should_close = (req.getHeader("Connection") == "close");
            
            if (should_close)
            {
                std::cout << "Closing connection for client  " << client_fd << " (Connection: close)." << std::endl;
                delete _clients[client_fd];         
                _clients.erase(client_fd);          
                close(client_fd);
                _poll_fds.erase(_poll_fds.begin() + i); 
                --i;
                
            }
            else
            {
                //std::cout << "Keep-Alive: Client_fd " << client_fd << " kept open for next request." << std::endl;
                //_clients[client_fd]->clearBuffer();
                // Reinitialiser le parseur pour la prochaine requete sur la meme connection
                parser.reset();
            }
                // si on laisse une connexion ouverte sans vider le buffer
                // la requete precedente reste stockee dedans
                // si le meme client envoie une 2e requete plus tard
                // _request_buffer = ancienne requete + nouvelle requete
                // donc il faut vider sinon le parseur aura des problemes
        }
        else if (result == HttpParser::PARSE_ERROR)
        {
            int error_code = parser.getErrorCode();
            std::cerr << "HTTP Parsing Error: code " << error_code << std::endl;

            HttpResponse res;

            std::stringstream err_body;
            err_body << "<h1>HTTP Error " << error_code << "</h1>";
            res.setBody(err_body.str());

            std::string response = res.serialize();
            send(client_fd, response.c_str(), response.size(), 0);
            
            delete _clients[client_fd];         
            _clients.erase(client_fd);          
            close(client_fd);
            _poll_fds.erase(_poll_fds.begin() + i); 
            --i;
        }
        
    }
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

        for (size_t i = 0; i < _poll_fds.size(); i++)
        {
            // Si evenement de lecture (POLLIN)
            if (_poll_fds[i].revents & POLLIN) 
            {
                int current_fd = _poll_fds[i].fd;
                bool is_server_socket = false;
                for (size_t j = 0; j < _server_sockets.size(); j++)
                {
                    if (current_fd == _server_sockets[j])   // si l'evenement provient du serveur d'ecoute, 
                    {
                        is_server_socket = true;
                        break;
                    }
                }
                if (is_server_socket)                    // nouvelle connexion entrante
                                                         // on fait un accept pour creer un lien avec le client
                    acceptNewConnection(current_fd);
            
                else                                     // s'il provient d'un client, 
                                                         // on fait un recv pour lire sa requete HTTP                          
                    handleClientData(i);
            }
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

