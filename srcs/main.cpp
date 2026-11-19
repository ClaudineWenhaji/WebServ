/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   main.cpp                                           :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: vnaoussi <vnaoussi@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/16 04:26:17 by vnaoussi          #+#    #+#             */
/*   Updated: 2026/11/16 04:37:01 by vnaoussi         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include <iostream>
#include "../includes/ConfigParser.hpp"
#include "../includes/ServerConfig.hpp"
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
        std::vector<ServerConfig> configs = parser.parse(); 

        std::cout << "Number of block server found : " << configs.size() << std::endl;

        // Recuperer le port depuis config/default.conf
        std::vector<int> ports;
        for (size_t i = 0; i < configs.size(); i++)
        {
            for (size_t j = 0; j < configs[i].listens.size(); j++)
            {
                ports.push_back(configs[i].listens[j].second);
            }
        }
        if (ports.empty())
            throw std::runtime_error("Error: No server or port defined in configuration file");
        
        Server server(ports);
        server.runServer();
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << std::endl;
        return 1;
    }
    return 0;
}
