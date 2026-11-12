// -------- création du socket d'écoute, 
// -------- la boucle d'événements non bloquante (poll), 
// -------- l'acceptation des clients et la réception de leurs données.

#include "../../includes/Server.hpp"

#include <sys/socket.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <iostream>
#include <cerrno>
#include <cstring>

Server::Server(int port)
{
    _server_socket = socket(AF_INET, SOCK_STREAM, 0);   // AF_INET: IPv4 protocol   SOCK_STREAM: TCP socket
    
    if (_server_socket < 0)
    {
        std::cerr << "Error: Socket creation  failed" << std::endl;
        return;
    }

    // Rend le socket non-bloquant
    fcntl(_server_socket, F_SETFL, O_NONBLOCK);

    // --- Permet de réutiliser le port immédiatement après si on relance le serveur juste apres l'avoir ferme 
    int opt = 1;
    setsockopt(_server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));


    // --------- Configuration of IP's Address and Port avec bind() et listen() --------- //

    // On definit l'adresse du serveur

    struct sockaddr_in server_address;
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(port);              // convertit le port: passer du format processeur au format reseau (network byte order)
    server_address.sin_addr.s_addr = htonl(INADDR_ANY); // accept connections on any IP


    // 1. On Lie le socket du serveur a l'adresse IP de la Machine
    // bind(): associe le socket au couple IP/Port

    if (bind(_server_socket, (struct sockaddr*)&server_address, sizeof(server_address)) < 0)
    {
        std::cerr << "Error: bind failed" << std::endl;
        close(_server_socket);
        return;
    }

    // 2. Ecoute les connections entrantes
    // listen(): met le socket serveur en mode écoute 
    // en autorisant une file d'attente maximale définie par le système

    if (listen(_server_socket, SOMAXCONN) < 0) // Sur Linux, SOMAXCONN = 128
    {
        std::cerr << "Error: listen failed" << std::endl;
        close(_server_socket);
        return;
    }

    std::cout << "Server listening on port: " << port << std::endl;

    // --------------- END OF BIND AND LISTEN ------------//

    // Configurer le socket du serveur pour qu'il soit surveillé par poll()
    struct pollfd server_poll;
    server_poll.fd = _server_socket;    
    server_poll.events = POLLIN;        // events: evenements attendus pour lecture
    server_poll.revents = 0;            // evenements detectes

    _poll_fds.push_back(server_poll);
}

void Server::acceptNewConnection()
{
    int client_socket = accept(_server_socket, NULL, NULL);
                
    if (client_socket > 0)
    {
        fcntl(client_socket, F_SETFL, O_NONBLOCK);
                    
        struct pollfd client_poll;
        client_poll.fd = client_socket;
        client_poll.events = POLLIN;        // surveille quand le client enverra une requete HTTP
        client_poll.revents = 0;            // aucune activite encore sur le client

        _poll_fds.push_back(client_poll);
        _clients[client_socket] = new Client(client_socket); // allocation dynamique

        std::cout << "New Client connected!" << std::endl;

    }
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
        if (bytes_read == 0)
        {
            std::cout << "Client disconnected cleanly." << std::endl;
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
        buffer[bytes_read] = '\0';

        // --- LA REPONSE HTTP "HELLO WORLD" ---
        /*std::string response = 
                            "HTTP/1.1 200 OK\r\n"
                            "Content-Type: text/html\r\n"
                            "Content-Length: 38\r\n"
                            "\r\n"
                            "Hello World!";

        send(client_fd, response.c_str(), response.size(), 0);*/

        if (_clients.find(client_fd) != _clients.end()) 
        {
            // On accumule les données dans le buffer interne du client concerné
            _clients[client_fd]->appendData(buffer, bytes_read);
        }
        std::cout << "Request chunk received from client_fd: " << client_fd << std::endl;
        
        // TODO: Vérifier si la requête HTTP est complète pour l'envoyer au parseur

        if (_clients[client_fd]->isRequestComplete())
        {
            std::cout << "Complete HTTP request received!" << std::endl;

            std::string raw_request = _clients[client_fd]->getBuffer();
            // (Ici, tu appelles le module de parsing de ton équipe, par exemple :)
            // HttpRequest req(raw_request);
            // if (!req.isParseSuccess()) {
            //     // Gérer une erreur 400 Bad Request
            // }

            Response res;
            
            // Exemple : tu analyses ce que le client demande (ex: req.getPath())
            std::string path = "www/index.html"; // chemin par défaut

            if (res.loadFile(path)) 
            {
                res.setStatus(200);
            } 
            else 
            {
                res.setStatus(404);
                res.setBody("<h1>404 Not Found</h1>");
            }

            std::string response = res.toString();
            send(client_fd, response.c_str(), response.size(), 0);

            /*delete _clients[client_fd];         
            _clients.erase(client_fd);          
            close(client_fd);
            _poll_fds.erase(_poll_fds.begin() + i); 
            --i;*/
        }
    }
}

void Server::run()
{
    while (true)
    {
        // int poll(struct pollfd *fds, nnfds_t nfds, int timeout)
        // poll wait for some event on a file descriptor
        // Le serveur se met en pause et attend qu'un evenement se produise 
        // sur l'un des fds surveilles 

        /*struct pollfd {
            int fd;         // the socket descriptor
            short events;   // donnees a lire ou encore nouvelle connexion prete a etre acceptee
            short revents;  // evenements retournes qui se sont reellement produits
        };*/

        int num_events = poll(&_poll_fds[0], _poll_fds.size(), -1); // -1: Pas de timeout (on attend indefinitivement qu'il se passe quelque chose)
                                                                    // sinon par exemple 2500 2.5 second timeout
                                                                    // if (num_events == 0)
                                                                    //    std::cout << "Poll timed out!" << std::endl;
        if (num_events < 0)
        {
            std::cerr << "Error when poll()" << std::endl;
            break;
        }

        // une fois le serveur reveille par poll, on parcourt tous les fds
        // pour voir lesquels ont une activite (revents)

        size_t current_size = _poll_fds.size();

        for (size_t i = 0; i < current_size; i++)
        {
            // Si evenement de lecture (POLLIN)
            if (_poll_fds[i].revents & POLLIN) 
            {
                

                if (_poll_fds[i].fd == _server_socket)   // si l'evenement provient du serveur d'ecoute, 
                                                         // nouvelle connexion entrante
                                                         // on fait un accept pour creer un lien avec le client
                    acceptNewConnection();
            
                else                                     // s'il provient d'un client, 
                                                         // on fait un recv pour lire sa requete HTTP                          
                    handleClientData(i);
            }
        }
    }

}

Server::~Server()
{
    // Nettoyage de tous les clients connectés restants
    for (std::map<int, Client*>::iterator it = _clients.begin(); it != _clients.end(); ++it) 
    {
        delete it->second; // detruit le client et ferme aussi automatiquement son socket
    }
    _clients.clear();

    if (_server_socket != -1) 
    {
        close(_server_socket);

        // shutdown(_server_socket, 2); 
        // 0: No more receives, 1: no more sends, 2: no more receives neither sends 
        // shutdown() returns 0 on success, and -1 on error (with errno set accordingly).
        // shutdown() doesn’t actually close the file descriptor—it just changes its usability. 
        // To free a socket descriptor, you need to use close()
    }
}

