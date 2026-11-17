#include "../../includes/webserv.hpp"
#include "../../includes/ConfigManager.hpp"


ConfigParser::ConfigParser(const std::string& filepath): _filepath(filepath), _in_server(false), _in_location(false) {}

ConfigParser::~ConfigParser() {}

void ConfigParser::throwConfigError(const std::string& message) const
{
    std::stringstream ss;
    ss << "Error: " << message;
    throw std::runtime_error(ss.str());
}

void ConfigParser::removeSemiColon(std::string& str)
{
    if (!str.empty() && str[str.length() - 1] == ';')
        str.erase(str.length() - 1);
}

std::string ConfigParser::trim(const std::string& str)
{
    // find_first_not_of: 
    // cherche de gauche a droite, le 1er caractere qui nest pas dans " \t\n\r" et retourne sa position
    size_t first = str.find_first_not_of(" \t\n\r");
   
    if (std::string::npos == first)
        return "";

    // find_first_not_of:
    // cherche de droite a gauche, le dernier caractere qui nest pas dans " \t\n\r" et retourne sa position 
    size_t last = str.find_last_not_of(" \t\n\r");
     
    return str.substr(first, (last - first + 1));
}

void ConfigParser::parseLocationDirective(const std::string& line, LocationConfig& current_location)
{
    std::stringstream ss(line); // transforme la ligne en flux de lecture
                                // permet d'utiliser les opérateurs de flux (>>) pour découper facilement la ligne mot par mot.
    std::string key;            // va contenir le nom de la directive. ex: listen, port
    ss >> key;                  // lit le flux ss en extrayant le 1er elmt separé par des espaces (ou des tabulations) et on le stocke dans key

    if (key == "root")
    {
        if (!(ss >> current_location.root))
            throwConfigError("Missing value for 'root' directive in location block");
        removeSemiColon(current_location.root);
    }
    else if (key == "autoindex")
    {
        std::string val;
        if (!(ss >> val))
            throwConfigError("Missing value for 'autoindex' directive");
        removeSemiColon(val);
        current_location.autoindex = (val == "on");
    }
            // Vous pourrez ajouter allowed_methods, index, etc. ici
    else if (key == "allowed_methods")
    {
        std::string method;
        while (ss >> method)
        {
            if (!method.empty() && method[method.length() - 1] == ';')
            {
                method.erase(method.length() - 1);
                if (!method.empty())
                    current_location.allowed_methods.push_back(method);
                break;
            }
            current_location.allowed_methods.push_back(method);
        }
        if (current_location.allowed_methods.empty())
            throwConfigError("Empty 'allowed_methods' directive");
    }
    else if (key == "index")
    {
        std::string idx;
        while (ss >> idx)
        {
            if (!idx.empty() && idx[idx.length() - 1] == ';')
            {
                idx.erase(idx.length() - 1);
                if (!idx.empty())
                    current_location.index_files.push_back(idx);
                break;
            }
            current_location.index_files.push_back(idx);
        }
    }
    else if (key == "cgi_extension")
    {
        std::string ext, handler;
        if (!(ss >> ext >> handler))
            throwConfigError("Invalid syntax for 'cgi_extension'. Expected extension + handler path");
        removeSemiColon(handler);
        current_location.cgi_handlers[ext] = handler;
    }
    else
        throwConfigError("Unknown directive '" + key +"' inside location block");
}

void ConfigParser::parseServerDirective(const std::string& line, ServerConfig& current_server)
{
    std::stringstream ss(line);
    std::string key;
    ss >> key;

    if (key == "listen")
    {
        int port;
        if (!(ss >> port))
            throwConfigError("Invalid or missing port number after 'listen'");
        if (port < 1 || port > 65535)
            throwConfigError("Port out of range (must be betw. 1 and 65535)"); 
        current_server.port = port;
    }
    else if (key == "host")
    {
        ss >> current_server.host;
        removeSemiColon(current_server.host);
        if (current_server.host.empty())
            throwConfigError("Missing host value");
    }
    else if (key == "server_name")
    {
        ss >> current_server.server_name;
        removeSemiColon(current_server.server_name);    
    }
    else if (key == "client_max_body_size")
        ss >> current_server.client_max_body_size;
    else if (key == "error_page")
    {
        int code; // ex: 404
        std::string path; // ex: /error/404.html
        if (!(ss >> code >> path))
            throwConfigError("Invalid syntax for 'error_page'");
        removeSemiColon(path);
        current_server.error_pages[code] = path;
    }
    else
        throwConfigError("Unknown directive '" + key + "' in server block");
}

Config ConfigParser::parse()
{
    std::ifstream file(_filepath.c_str());
    if (!file.is_open())
        throw std::runtime_error("Error: Impossible to open the Config File");

    std::string line;

    while(std::getline(file, line))
    {
        size_t comment_pos = line.find("#");
        if (comment_pos != std::string::npos)
            line = line.substr(0, comment_pos);

        line = trim(line);
        if (line.empty())
            continue;

        if (line == "server {")
        {
            _in_server = true;
            _current_server = ServerConfig(); // on remet a 0 pr un nveau serveur
            continue;
        }

        if (line == "}")
        {
            if (_in_location)
            {
                _in_location = false;
                _current_server.locations.push_back(_current_location); // on sauvegarde la route
            }
            else if (_in_server)
            {
                _in_server = false;
                _config.servers.push_back(_current_server); // on sauvegarde le serveur

                // Des qu'on rencontre l'accolade fermante } du serveur (in_server), 
                // on stocke le serveur complet dans le vecteur config.servers. 
                // S'il y a un deuxième bloc "server {"", le processus recommence, 
                // et un deuxième serveur est ajouté au vecteur !
                
            }
            continue;
        }

        // Si on est a l'interieur d'un bloc LOCATION ou une ROUTE
        if (_in_server && _in_location)
        {
            parseLocationDirective(line, _current_location);
        }

        // Si on est a l'interieur du SERVEUR GLOBAL
        else if (_in_server && !_in_location) 
        {
            // Verifier si on ouvre un bloc location (ex: "location /upload {")
            if (line.rfind("location", 0) == 0) // la ligne commence par 'location'
            {
                _in_location = true;
                _current_location = LocationConfig(); // remise a 0 de la route

                // Extraction du chemin de la route 
                std::stringstream ss(line);
                std::string dummy;
                ss >> dummy >> _current_location.path; // Récupère "/upload" ou "/"
                
                // Nettoyer l'accolade ouvrante si elle est collée ou gérée
                // (par exemple si la ligne est "location /upload{")
                size_t brace_pos = _current_location.path.find('{');
                if (brace_pos != std::string::npos)
                    _current_location.path = _current_location.path.substr(0, brace_pos);
            }
            else
            {
                parseServerDirective(line, _current_server);
            }
        }
    }
    file.close();
    return _config;
}
