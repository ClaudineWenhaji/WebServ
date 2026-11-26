#include "ResponseSender.hpp"
#include <sys/socket.h>
#include <iostream>
#include "../../includes/Client.hpp"

// PREPARATION DE LA REPONSE - Mise en file d'attente
void ResponseSender::queueResponse(struct pollfd &pfd, Client &client, const HttpResponse &res, bool closeAfter)
{
    std::string serialized = res.serialize(); // reponse serialisee
    if (!serialized.empty())
    {
        client.appendWriteData(serialized); // ajout de la reponse au buffer d'ecriture
        pfd.events |= POLLOUT;              // activation du flag POLLOUT d'ecriture
                                            // indique à poll() de surveiller si le socket client 
                                            // est prêt en écriture au prochain tour de boucle.
    }
    if (closeAfter)
        client.setCloseAfterWrite(true);    // memorise si la connexion doit etre fermee apres envoi
}

// ENVOI DE LA REPONSE en cas de POLLOUT sur le socket client
// retourne true si le serveur doit supprimer/fermer le client, et false sinon.
bool ResponseSender::handleClientWrite(struct pollfd &pfd, Client &client)
{
    int client_fd = pfd.fd;
    const std::string &buf = client.getWriteBuffer();

    // si le buf d'ecriture est deja vide
    if (buf.empty())                         
    {
        pfd.events &= ~POLLOUT;     // retire le POLLOUT
        if (client.shouldCloseAfterWrite()) 
            return true;           // et on ferme le client sil le faut
        return false;
    }

    // Sinon
    ssize_t sent = send(client_fd, &buf[0], buf.size(), 0); 
    if (sent <= 0)
    {
        std::cerr << "Error: send returned " << sent << " on fd " << client_fd << std::endl;
        return true;
    }

    // On efface les octets envoyes: Mise à jour du buffer et fin d'envoi
    client.eraseWriteData(static_cast<size_t>(sent));

    // buffer vide
    if (!client.hasPendingWrite())
    {
        pfd.events &= ~POLLOUT;        // retire POLLOUT

        if (client.shouldCloseAfterWrite())    // ferme la connexion si demande
        {
            std::cout << "Closing connection for client " << client_fd
                      << " after sending response." << std::endl;
            return true;
        }
    }

    return false;
}
