
#include "webserv.hpp"

int main(int argc, char **argv)
{
    if (argc != 2)
    {
        std::cerr << "Usage: ./webserv <config_file>" << std::endl;
        return 1;
    }

    // 1. Parsing du fichier de configuration
    Config config = ParseConfig(argv[1]);

    // 2. Affichage de contrôle pour le debug
    printConfig(config);

    // 3. Suite de ton programme (lancement des sockets, etc.)
    return 0;
}