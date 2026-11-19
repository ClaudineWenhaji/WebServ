/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   LocationConfig.hpp                                 :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: vnaoussi <vnaoussi@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/15 18:18:07 by vnaoussi          #+#    #+#             */
/*   Updated: 2026/11/16 04:12:58 by vnaoussi         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef LOCATIONCONFIG_HPP
#define LOCATIONCONFIG_HPP

#include <string>
#include <vector>
#include <utility>
#include <map>

struct  LocationConfig {
    enum Method {
        POST,
        GET,
        DELETE_,
        NONE
    };

    static Method  convertStrToMethod(std::string str);

    std::string                         path;
    std::vector<Method>                 allowMethods;
    std::string                         root;
    bool                                rootSet;
    std::vector<std::string>            index;
    bool                                indexSet;
    bool                                autoIndex;
    bool                                autoIndexSet;
    size_t                              maxBodySize;
    bool                                maxBodySizeSet;
    std::pair<int, std::string>         redirect;
    std::map<std::string, std::string>  cgis;
    std::string                         uploadDir;

    LocationConfig(): rootSet(false), indexSet(false), autoIndex(false),
    autoIndexSet(false), maxBodySize(1024 * 1024), maxBodySizeSet(false) {}
};

#endif
