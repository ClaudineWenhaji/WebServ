POLLIN et POLLOUT sont les deux drapeaux essentiels de poll() pour gérer les entrées/sorties non-bloquantes d'un serveur HTTP dans une boucle événementielle unique :

    POLLIN (Lecture — « des données sont prêtes à être lues ») :

        Sur un socket serveur (listen) : indique qu'une nouvelle connexion client est en attente -> appel à accept(), ajout du nouveau fd dans _poll_fds avec events = POLLIN.

        Sur un socket client : indique que des octets sont arrivés (ou que le client a fermé la connexion / EOF) -> appel à recv() pour alimenter le parseur HTTP. Si recv() retourne 0 ou une erreur, on ferme et nettoie le client.

    POLLOUT (Écriture — « le buffer d'envoi noyau a de la place pour écrire ») :

        Activation à la demande : quand une réponse HTTP est prête, on la place dans le _writeBuffer du Client et on ajoute POLLOUT (events |= POLLOUT).

        Envoi partiel possible : quand poll() signale POLLOUT, on appelle send() sur _writeBuffer et on retire les octets effectivement envoyés (erase). Tant qu'il reste des octets, on garde POLLOUT pour le prochain tour de poll().

        Désactivation : dès que _writeBuffer est vide, on retire POLLOUT (events &= ~POLLOUT) pour ne pas faire tourner poll() en boucle à vide à 100 % CPU (et on ferme la connexion à ce moment-là si Connection: close ou si une erreur l'exige).

    En résumé dans la boucle poll() : POLLIN fait entrer et parser la requête ; la réponse s'accumule dans _writeBuffer en levant POLLOUT ; POLLOUT vide progressivement _writeBuffer vers le socket jusqu'à ce qu'il soit vide.