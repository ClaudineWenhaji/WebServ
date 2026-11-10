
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
        Server server(8080);
        server.run();
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}
