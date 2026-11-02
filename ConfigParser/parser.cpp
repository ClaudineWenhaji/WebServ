#include <iostream>
#include <fstream>
#include <sstream>
#include <string>

#include "data_struct_config.hpp"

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
    int line_number = 0;

    bool in_server = false;
    bool in_location = false;

    ServerConfig current_server;
    LocationConfig current_location;

    while(std::getline(file, line))
    {
        line_number++;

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
                ss >> current_location.root;
            else if (key == "autoindex")
            {
                std::string val;
                ss >> val;
                current_location.autoindex = (val == "on");
            }
            // Vous pourrez ajouter allowed_methods, index, etc. ici
        }

        // Si on est a l'interieur du SERVEUR GLOBAL
        else if (in_server && !in_location) 
        {
            // Verifier si on ouvre un bloc location (ex: "location /upload {")
            if (line.rfind("location", 0) == 0)
            {
                in_location = true;
                current_location = LocationConfig(); // remise a 0 de la route

                // Optionnel : on peut extraire le chemin de la route ici si besoin
                // std::stringstream ss(line);
                // std::string dummy;
                // ss >> dummy >> current_location.path;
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
                    ss >> current_server.host;
                else if (key == "server_name")
                    ss >> current_server.server_name;
                else if (key == "client_max_body_size")
                    ss >> current_server.client_max_body_size;
            }
        }
    }
    file.close();
    return config;
}