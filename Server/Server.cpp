#include "../Headers/webserv.hpp"

#include <sys/socket.h>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>
#include <vector>


//int socket(int domain, int type, int protocol)
// return a file descriptor in success otherwise -1 and errno to indicate the error

void	runServer()
{
    // Creation d'un 1er socket d'ecoute pour se positionner 
    //et attendre les connections entrantes

    int server_socket = socket(AF_INET, SOCK_STREAM, 0);  // AF_INET: IPv4 protocol   SOCK_STREAM: TCP socket

    if (server_socket < 0)
    {
        std::cerr << "Error: Socket creation  failed" << std::endl;
        return;
    }

    // Rend le server non-bloquant
    fcntl(server_socket, F_SETFL, O_NONBLOCK);

    // --- Permet de réutiliser le port immédiatement après un kill du serveur ---
    int opt = 1;
    setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // --------- configuration of IP's Address and Port through bind() et listen() -----//
    
                    // 1. Lie le socket a l'adresse IP
    struct sockaddr_in server_address;
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(8080); // convert port to network byte order
    server_address.sin_addr.s_addr = INADDR_ANY; // accept connections on any IP

    if (bind(server_socket, (struct sockaddr*)&server_address, sizeof(server_address)) < 0)
    {
        std::cerr << "Error: bind failed" << std::endl;
        close(server_socket);
        return;
    }
                     // 2. Ecoute les connections entrantes
    if (listen(server_socket, SOMAXCONN), < 0) // Sur Linux, SOMAXCONN = 128
    {
        std::cerr << "Error: listen failed" << std::endl;
        close(server_socket);
        return;
    }

    std::cout << "Server listening on port 8080 ..." << std::endl;

    // --------------- END OF BIND AND LISTEN ------------//

    // Plusieurs sockets a surveiller
    std::vector<struct pollfd> poll_fds; // Tableau dynamique de structures

    struct pollfd server_poll;

    server_poll.fd = server_socket;  // fd: descripteur de fichier
    server_poll.events = POLLIN; // events: evenements attendus pour lecture
    server_poll.revents = 0;     // evenements detectes

    poll_fds.push_back(server_poll);

    while (true)
    {
        // int poll(struct pollfd *fds, nnfds_t nfds, int timeout)
        // poll wait for some event on a file descriptor

        int activity = poll(&poll_fds[0], poll_fds.size(), -1);

        if (activity == -1)
        {
            std::cerr << "Error when poll()" << std::endl;
            break;
        }

        for (size_t i = 0; i < poll_fds.size(); i++)
        {
            if (poll_fds[i].fd == server_socket) 
            // si cest le serveur, on fait un accept pour creer un lien avec le client
            {
                int client_socket = accept(server_socket, NULL, NULL);
                
                if (client_socket > 0)
                {
                    fcntl(client_socket, F_SETFL, O_NONBLOCK);
                    
                    struct pollfd client_poll;
                    client_poll.fd = client_socket;
                    client_poll.events = POLLIN;
                    client_poll.revents = 0;
                    
                    poll_fds.push_back(client_poll);

                    std::cout << "New Customer connected!" << std::endl;
                }
            }
            else
            // si cest un client, on fait un recv pour lire sa requete HTTP
            {
                char buffer[1024];
                int bytes_read = recv(poll_fds[i].fd, buffer, sizeof(buffer) - 1, 0);
                
                if (bytes_read <= 0)
                {
                    std::cerr << "Error: Customer disconnected" << std::endl;
                    close(poll_fds[i].fd);
                    poll_fds.erase(poll_fds.begin() + i);
                    --i;
                }
                else
                {
                    buffer[bytes_read] = '\0';
                    std::cout << "Request received!" << std::endl;

                    // TODO: TREAT the Request AND SEND a RESPONSE back with send() //
                }
            }
        }
    }
    close(server_socket);
}
