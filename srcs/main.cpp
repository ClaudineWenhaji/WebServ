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
#include "../includes/w_color.hpp"

#include <csignal>

volatile sig_atomic_t g_running = 1;

extern "C" void handleSignal(int signal)
{
    (void)signal;
    g_running = 0;
}

void banner()
{	std::cout << BLINK << GREEN;
    std::cout << " __        __   _" << std::endl;
	std::cout << " \\ \\      / /__| |__  ___  ___ _ ____   __" << std::endl;
	std::cout << "  \\ \\ /\\ / / _ \\ '_ \\/ __|/ _ \\ '__\\ \\ / /" << std::endl;
	std::cout << "   \\ V  V /  __/ |_) \\__ \\  __/ |   \\ V /" << std::endl;
	std::cout << "    \\_/\\_/ \\___|_.__/|___/\\___|_|    \\_/" << std::endl;
	std::cout << RESET << std::endl << std::endl;
}

int main(int argc, char **argv)
{
    if (argc != 2)
    {
        std::cerr << "Usage: ./webserv <config_file>" << std::endl;
        return 1;
    }
    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);
    std::signal(SIGPIPE, SIG_IGN);

    try
    {
    	ConfigParser parser(argv[1]);
        std::vector<ServerConfig> configs = parser.parse();

         banner();

        std::cout << "Number of block server found : " 
                  << configs.size() << std::endl;

        Server server(configs);
        server.runServer();
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << std::endl;
        return 1;
    }

    return 0;
}
