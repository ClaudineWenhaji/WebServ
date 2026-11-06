#include "../includes/webserv.hpp"

void printConfig(const Config& config)
{
    std::cout << std::endl;
    std::cout << CYAN << BOLD << "================ CONFIGURATION DU SERVEUR ================" << RESET << std::endl;
    std::cout << std::endl;

    std::cout << "Nombre de blocs server : " << YELLOW << config.servers.size() << RESET << std::endl;

    for (size_t i = 0; i < config.servers.size(); ++i)
    {
        const ServerConfig& s = config.servers[i];
        std::cout << "\n" << GREEN << BOLD << "------------------ Server #" << (i + 1) << " ------------------" << RESET << std::endl;
        std::cout << "  - Host               : " << YELLOW << s.host << RESET << std::endl;
        std::cout << "  - Port               : " << YELLOW << s.port << RESET << std::endl;
        std::cout << "  - Server Name        : " << YELLOW << s.server_name << RESET << std::endl;
        std::cout << "  - Client Max Body Sz : " << YELLOW << s.client_max_body_size << RESET << std::endl;

        // Affichage des pages d'erreur (std::map<int, std::string>)
        std::cout << "  - Pages d'erreur     :" << std::endl;
        std::map<int, std::string>::const_iterator it_err;
        for (it_err = s.error_pages.begin(); it_err != s.error_pages.end(); ++it_err)
        {
            std::cout << "      " << MAGENTA << it_err->first << RESET << " -> " << YELLOW << it_err->second << RESET << std::endl;
        }

	std::cout << std::endl;

        std::cout << "  - Nombre de routes (locations) : " << YELLOW << s.locations.size() << RESET << std::endl;

        for (size_t j = 0; j < s.locations.size(); ++j)
        {
            const LocationConfig& l = s.locations[j];
            std::cout << "\n      " << BLUE << BOLD << "[Location Route] : " << l.path << RESET << std::endl;
            std::cout << "        * Root      : " << YELLOW << l.root << RESET << std::endl;
            std::cout << "        * Autoindex : " << (l.autoindex ? GREEN : YELLOW) << (l.autoindex ? "on" : "off") << RESET << std::endl;

            // Affichage des méthodes autorisées (std::vector<std::string>)
            std::cout << "        * Methods   : ";
            for (size_t k = 0; k < l.allowed_methods.size(); ++k)
            {
                std::cout << GREEN << l.allowed_methods[k] << " " << RESET;
            }
            std::cout << std::endl;

            // Affichage des fichiers index (std::vector<std::string>)
            std::cout << "        * Index     : ";
            for (size_t k = 0; k < l.index_files.size(); ++k)
            {
                std::cout << YELLOW << l.index_files[k] << " " << RESET;
            }
            std::cout << std::endl;

            // Affichage des handlers CGI (std::map<std::string, std::string>)
            std::cout << "        * CGI       :" << std::endl;
            std::map<std::string, std::string>::const_iterator it_cgi;
            for (it_cgi = l.cgi_handlers.begin(); it_cgi != l.cgi_handlers.end(); ++it_cgi)
            {
                std::cout << "            " << MAGENTA << it_cgi->first << RESET << " => " << YELLOW << it_cgi->second << RESET << std::endl;
            }
        }
    }
    std::cout << CYAN << BOLD << "==========================================================" << RESET << std::endl;
}
