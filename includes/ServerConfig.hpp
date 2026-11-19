/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   ServerConfig.hpp                                   :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: vnaoussi <vnaoussi@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/15 18:00:27 by vnaoussi          #+#    #+#             */
/*   Updated: 2026/11/15 18:43:37 by vnaoussi         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef SERVERCONFIG_HPP
#define SERVERCONFIG_HPP

#include <string>
#include <vector>
#include <utility>
#include <map>
#include "LocationConfig.hpp"

struct ServerConfig {
    std::string                                 root;
    std::vector<std::string>                    index;
    bool                                        autoIndex;
    std::vector<std::pair<std::string, int> >   listens;
    std::vector<std::string>                    serverNames;
    size_t                                      maxBodySize;
    std::map<int, std::string>                  errorPages;
    std::vector<LocationConfig>                 locations;
    ServerConfig(): autoIndex(false), maxBodySize(1024 * 1024) {}
};

#endif
