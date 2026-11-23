/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   banner.cpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rhorace <rhorace@student.42paris.fr>       +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/17 12:54:21 by rhorace           #+#    #+#             */
/*   Updated: 2026/11/17 16:13:32 by rhorace          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

# include <iostream>
#include "w_color.hpp"

void banner2()
{	std::cout << " __        __   _" << std::endl;
	std::cout << " \\ \\      / /__| |__  ___  ___ _ ____   __" << std::endl;
	std::cout << "  \\ \\ /\\ / / _ \\ '_ \\/ __|/ _ \\ '__\\ \\ / /" << std::endl;
	std::cout << "   \\ V  V /  __/ |_) \\__ \\  __/ |   \\ V /" << std::endl;
	std::cout << "    \\_/\\_/ \\___|_.__/|___/\\___|_|    \\_/" << std::endl;
	std::cout << "     by: "
          << BG_BLUE << WHITE << "clwenhaj" << RESET
          << BG_WHITE << BLACK << ", vnaoussi & "
          << BG_RED << WHITE << "rhorace." << RESET
          << std::endl << std::endl;
}

void banner3()
{	std::cout << BLINK ;
    std::cout << " __        __   _" << std::endl;
	std::cout << " \\ \\      / /__| |__  ___  ___ _ ____   __" << std::endl;
	std::cout << "  \\ \\ /\\ / / _ \\ '_ \\/ __|/ _ \\ '__\\ \\ / /" << std::endl;
	std::cout << "   \\ V  V /  __/ |_) \\__ \\  __/ |   \\ V /" << std::endl;
	std::cout << "    \\_/\\_/ \\___|_.__/|___/\\___|_|    \\_/" << std::endl;
	std::cout << RESET << std::endl << std::endl;
}
