#include <string>
#include <vector>
#include <map>

struct LocationConfig 
{
    std::string                 root;               // Dossier specifique a la route
    std::string                 path;               // ex: /upload 
    std::vector<std::string>    allowed_methods;    // ex: GET, POST, DELETE
    std::vector<std::string>    index_files;        // ex: index.html
    bool                        autoindex;          // true or false
    std::map<std::string, std::string>  cgi_handlers; // ex: .php -> /usr/bin/php-cgi
};

struct ServerConfig
{
    int                 port;                       // ex: 8080
    std::string         host;                       // ex: 127.0.0.1
    std::string         server_name;                // ex: localhost 
    std::string         root;                       // dossier racine global
    size_t              client_max_body_size;       // taille max du body
    std::map<int, std::string>  error_pages;        // ex: 404 -> /error/404.html
    std::vector<LocationConfig> locations;          // liste des routes
};

struct Config
{
    // Liste de ServerConfig car un fichier peut configurer plusieurs serveurs virtuels sur differents ports
     
    std::vector<ServerConfig>   servers;
};