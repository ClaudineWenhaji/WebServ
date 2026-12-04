/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   utils.cpp                                          :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: vnaoussi <vnaoussi@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/16 02:17:31 by vnaoussi          #+#    #+#             */
/*   Updated: 2026/11/26 03:24:16 by vnaoussi         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include <stdexcept>
#include <cctype>
#include <limits>
#include "../includes/utils.hpp"

size_t  strToSizeT(const std::string& s) {
    if (s.empty())
        throw std::runtime_error("conversion failed: empty number");

    size_t  n = 0;
    for (std::string::size_type i = 0; i < s.size(); i++) {
        if (s[i] < '0' || s[i] > '9')
            throw std::runtime_error("conversion failed: '" + s
                    + "' is not a positive number");
        size_t  digit = s[i] - '0';
        if (n > (std::numeric_limits<size_t>::max() - digit) / 10)
            throw std::runtime_error("conversion failed: '" + s
                    + "' is too large");
        n = n * 10 + digit;
    }
    return (n);
}

int  strToInt(const std::string& s) {
    size_t  n = strToSizeT(s);

    if (n > static_cast<size_t>(std::numeric_limits<int>::max()))
        throw std::runtime_error("conversion failed: '" + s
                + "' is too large");
    return (static_cast<int>(n));
}

size_t  strToSize(const std::string& s) {
    if (s.empty())
        throw std::runtime_error("conversion failed: empty size");

    size_t  multiplier = 1;
    char    unit = s[s.size() - 1];
    if (unit == 'k' || unit == 'K')
        multiplier = 1024;
    else if (unit == 'm' || unit == 'M')
        multiplier = 1024 * 1024;
    else if (unit == 'g' || unit == 'G')
        multiplier = 1024 * 1024 * 1024;

    std::string digits = (multiplier == 1) ? s : s.substr(0, s.size() - 1);
    size_t      n = strToSizeT(digits);
    if (n > std::numeric_limits<size_t>::max() / multiplier)
        throw std::runtime_error("conversion failed: '" + s
                + "' is too large");
    return (n * multiplier);
}

std::string toLower(const std::string& str) {
    std::string result = "";
    size_t      i = 0;

    while (i < str.size()) {
        result += std::tolower(static_cast<unsigned char>(str[i]));
        i++;
    }
    return (result);
}
