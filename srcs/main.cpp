
#include "../includes/webserv.hpp"
#include "../includes/ConfigManager.hpp"
#include "../includes/Server.hpp"


int main(int argc, char **argv)
{
    if (argc != 2)
    {
        std::cerr << "Usage: ./webserv <config_file>" << std::endl;
        return 1;
    }
    try
    {
    	
    	ConfigParser parser(argv[1]); 
        Config config = parser.parse(); 
    	printConfig(config);

        // Recuperer le port depuis config/default.conf
        std::vector<int> ports;
        for (size_t i = 0; i < config.servers.size(); i++)
            ports.push_back(config.servers[i].port);
        if (ports.empty())
            throw std::runtime_error("Error: No server or port defined in configuration file");
        Server server(ports);
        //Server server(8080);
        server.runServer();
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}
