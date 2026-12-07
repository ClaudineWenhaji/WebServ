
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