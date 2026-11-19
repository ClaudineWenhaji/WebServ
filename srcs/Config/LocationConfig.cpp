/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   LocationConfig.cpp                                 :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: vnaoussi <vnaoussi@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/15 20:13:54 by vnaoussi          #+#    #+#             */
/*   Updated: 2026/11/15 20:26:03 by vnaoussi         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include <map>
#include "../../includes/LocationConfig.hpp"

LocationConfig::Method  LocationConfig::convertStrToMethod(std::string str) {
    std::map<std::string, LocationConfig::Method>       methods;

    methods["GET"] = GET;
    methods["POST"] = POST;
    methods["DELETE"] = DELETE_;

    std::map<std::string, LocationConfig::Method>::const_iterator it = methods.find(str);
    if (it != methods.end())
        return it->second;
    return (LocationConfig::NONE);
}
