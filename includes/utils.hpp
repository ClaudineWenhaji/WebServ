/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   utils.hpp                                          :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: vnaoussi <vnaoussi@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/16 02:14:34 by vnaoussi          #+#    #+#             */
/*   Updated: 2026/11/26 03:26:35 by vnaoussi         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef UTILS_HPP
#define UTILS_HPP

#include <string>

size_t      strToSizeT(const std::string& s);
int         strToInt(const std::string& s);
size_t      strToSize(const std::string& s);
std::string toLower(const std::string& str);

#endif
