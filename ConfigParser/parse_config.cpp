#include "webserv.hpp"

std::string trim(const std::string& str)
{
    // cherche de gauche a droite,
    size_t first = str.find_first_not_of(" \t\n\r");
    // find_first_not_of: le 1er caractere qui nest pas dans " \t\n\r"
    // et retourne sa position

    if (std::string::npos == first)
        return "";

    // cherche de droite a gauche
    size_t last = str.find_last_not_of(" \t\n\r");
     // find_first_not_of: le dernier caractere qui nest pas dans " \t\n\r"
    // et retourne sa position 

    return str.substr(first, (last - first + 1));
}

Config ParseConfig(const std::string& filepath)
{
    std::ifstream file(filepath.c_str());
    
    if (!file.is_open())
    {
        std::cerr << "Error: Impossible to open the Config File" << std::endl;
        exit(1);
    }

    Config config;
    std::string line;
    // int line_number = 0;

    bool in_server = false;
    bool in_location = false;

    ServerConfig current_server;
    LocationConfig current_location;

    while(std::getline(file, line))
    {
        // line_number++;

        size_t comment_pos = line.find("#");

        if (comment_pos != std::string::npos)
            line = line.substr(0, comment_pos);

        line = trim(line);

        if (line.empty())
            continue;

        if (line == "server {")
        {
            in_server = true;
            current_server = ServerConfig(); // on remet a 0 pr un nveau serveur
            continue;
        }

        if (line == "}")
        {
            if (in_location)
            {
                in_location = false;
                current_server.locations.push_back(current_location); // on sauvegarde la route
            }
            else if (in_server)
            {
                in_server = false;
                config.servers.push_back(current_server); // on sauvegarde le serveur

                // Des qu'on rencontre l'accolade fermante } du serveur (in_server), 
                // on stocke le serveur complet dans le vecteur config.servers. 
                // S'il y a un deuxième bloc server {, le processus recommence, 
                // et un deuxième serveur est ajouté au vecteur !
                
            }
            continue;
        }

        // Si on est a l'interieur d'un bloc LOCATION ou une ROUTE
        if (in_server && in_location)
        {
            std::stringstream ss(line);
            std::string key;
            ss >> key;

            if (key == "root")
            {
                ss >> current_location.root;
                if (!current_location.root.empty() && current_location.root[current_location.root.length() - 1] == ';')
                    current_location.root.erase(current_location.root.length() - 1);
            }
            else if (key == "autoindex")
            {
                std::string val;
                ss >> val;
                if (!val.empty() && val[val.length() - 1] == ';')
                    val.erase(val.length() - 1);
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
                ss >> ext >> handler;
                if (!handler.empty() && handler[handler.length() - 1] == ';')
                    handler.erase(handler.length() - 1);
                current_location.cgi_handlers[ext] = handler;
            }
        }

        // Si on est a l'interieur du SERVEUR GLOBAL
        else if (in_server && !in_location) 
        {
            // Verifier si on ouvre un bloc location (ex: "location /upload {")
            if (line.rfind("location", 0) == 0)
            {
                in_location = true;
                current_location = LocationConfig(); // remise a 0 de la route

                // Extraction du chemin de la route 
                std::stringstream ss(line);
                std::string dummy;
                ss >> dummy >> current_location.path; // Récupère "/upload" ou "/"
                
                // Nettoyer l'accolade ouvrante si elle est collée ou gérée
                // (par exemple si la ligne est "location /upload{")
                size_t brace_pos = current_location.path.find('{');
                if (brace_pos != std::string::npos)
                    current_location.path = current_location.path.substr(0, brace_pos);
            }
            else
            {
                std::stringstream ss(line);
                std::string key;
                ss >> key;

                if (key == "listen")
                {
                    int port;
                    ss >> port;
                    current_server.port = port;
                }
                else if (key == "host")
                {
                    ss >> current_server.host;
                    // Nettoyer le point-virgule de 127.0.0.1;
                    if (!current_server.host.empty() && current_server.host[current_server.host.length() - 1] == ';')
                        current_server.host.erase(current_server.host.length() - 1);
                }
                else if (key == "server_name")
                {
                    ss >> current_server.server_name;
                    if (!current_server.server_name.empty() && current_server.server_name[current_server.server_name.length() - 1] == ';')
                        current_server.server_name.erase(current_server.server_name.length() - 1);
                }
                else if (key == "client_max_body_size")
                    ss >> current_server.client_max_body_size;
                else if (key == "error_page")
                {
                    int code;
                    std::string path;
                    ss >> code >> path;
                    if (!path.empty() && path[path.length() - 1] == ';')
                        path.erase(path.length() - 1);
                    current_server.error_pages[code] = path;
                }
            }
        }
    }
    file.close();
    return config;
}