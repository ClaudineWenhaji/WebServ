
## Fil conducteur du CGI

routage -> lancement isolé -> E/S non bloquantes via poll() -> construction de la réponse & gestion d'erreurs.

1. Décision du routage (Router)

    Le Router identifie qu'une requête cible un CGI via l'extension de fichier (.py, .php, .sh, .cgi, etc.) configurée dans la location, et résout filePath, scriptName, pathInfo, queryString ainsi que l'interpréteur (ou "direct" pour un binaire compilé).

    Si ce n'est pas configuré ou pas exécutable/accessible selon les droits, le serveur renvoie l'erreur HTTP appropriée (403, 404, 500) au lieu d'exécuter le fichier.

2. Lancement isolé du processus (CgiHandler::start)

    Le serveur crée deux pipes (stdin et stdout du point de vue de l'enfant) configurés en FD_CLOEXEC et avec des extrémités non bloquantes (O_NONBLOCK) côté serveur.

    Un fork() crée un processus enfant : il remet SIGPIPE à SIG_DFL, redirige les pipes avec dup2(), fait chdir() vers le dossier du script (pour les chemins relatifs), prépare l'environnement CGI/1.1 (REQUEST_METHOD, QUERY_STRING, CONTENT_LENGTH, SCRIPT_FILENAME, PATH_INFO, etc.) et appelle execve().

3. Intégration dans la boucle unique poll() (Server)

    Les descripteurs des pipes CGI sont enregistrés dans _poll_fds et surveillés par le même poll() que les sockets d'écoute et clients : POLLOUT pour envoyer le corps de la requête (POST) vers l'entrée du CGI, POLLIN pour lire sa sortie.

    Aucune lecture ou écriture bloquante n'est faite hors des événements signalés par poll().

4. Réponse HTTP, erreurs et timeouts (checkProcess / buildResponse)

    waitpid(..., WNOHANG) surveille la fin du processus sans bloquer la boucle principale.

    buildResponse() parse les en-têtes CGI (Content-Type, Status, Location, séparation par \r\n\r\n ou \n\n) et fabrique la HttpResponse finale.

    Si le CGI échoue ou renvoie une sortie invalide, le serveur répond en 502 ; s'il dépasse CGI_TIMEOUT (boucle infinie), il est tué (SIGKILL) et le serveur répond en 504, sans crash ni fuite de descripteurs.


Un CGI (Common Gateway Interface) est une interface standard qui permet à un serveur web d'exécuter un programme ou un script externe (Python, PHP, C, C++, Rust, Bash…) pour générer dynamiquement la réponse HTTP à renvoyer au client, plutôt que de simplement lire un fichier statique sur le disque.

Comment fonctionne un CGI en pratique ?

1.    Réception de la requête par le serveur : le client envoie une requête HTTP (GET ou POST) vers une URL associée à un script CGI (par exemple /cgi-bin/demo.py?nom=Webserv).

2.    Préparation du contexte par le serveur : le serveur web crée un processus enfant (fork / execve) pour exécuter le script CGI et lui transmet les informations de la requête :

    *    Via des variables d'environnement : REQUEST_METHOD (GET, POST, etc.), QUERY_STRING (la partie après ?), CONTENT_LENGTH (taille du corps en octets), CONTENT_TYPE, PATH_INFO, etc.

    *    Via l'entrée standard (stdin) : pour les requêtes POST, le serveur envoie le corps de la requête dans le flux stdin du processus CGI.

3.    Exécution du script CGI : le script lit l'environnement et stdin si besoin, effectue son traitement (calcul, génération de texte, de JSON, d'image, etc.), puis écrit sa réponse sur sa sortie standard (stdout).

4.    Format de sortie du CGI : le script commence par des en-têtes CGI (Content-Type: ..., éventuellement Status: 201 Created ou Location: ...), suivis d'une ligne vide (\r\n\r\n ou \n\n), puis du corps de la réponse.

5.    Construction de la réponse HTTP par le serveur : le serveur lit stdout du processus CGI, interprète ces en-têtes CGI et le statut éventuel, ajoute les en-têtes HTTP nécessaires (comme Content-Length ou Connection), et renvoie la réponse HTTP complète au client.


## Ce que CGI apporte vs. un fichier statique

Aspect            Fichier statique (ex. multicgi.html)              Script CGI (ex. demo.py)

Contenu           Préparé à l'avance sur le disque                  Généré ou adapté à la volée selon la requête

Entrées           Chemin du fichier (et en-têtes HTTP de base)      QUERY_STRING, variables d'environnement, corps POST sur stdin

Exécution         Lecture directe du fichier par le serveur         Lancement d'un processus externe (avec gestion des pipes, codes de retour et timeouts)


Dans mon architecture :

    RequestReceiver détecte que la route correspond à un CGI (Router::CGI) et déclenche client.startCgi(req).

    CgiManager surveille les descripteurs de communication (inputFd pour stdin, outputFd pour stdout) dans poll(), gère le timeout (504) et les erreurs d'exécution (502), puis transforme la sortie du script en HttpResponse via ResponseSender