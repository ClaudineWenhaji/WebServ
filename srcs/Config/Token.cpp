/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Token.cpp                                          :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: vnaoussi <vnaoussi@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/15 15:26:03 by vnaoussi          #+#    #+#             */
/*   Updated: 2026/11/15 20:25:10 by vnaoussi         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include <cctype>
#include <map>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include "../../includes/Token.hpp"

void    Token::printToken(std::vector<Token>& Tokens) {
    for (std::vector<Token>::iterator it = Tokens.begin(); it != Tokens.end();
            ++it)
        std::cout << "[" << it->value << "] ";
    std::cout << "\n";
}

std::string    Token::convertTokenTypeToStr(Token::TokenType token) {
    std::map<TokenType, std::string>    names;

    names[OPEN_BRACE] = '{';
    names[CLOSE_BRACE] = '}';
    names[SEMICOLON] = ';';

    std::map<TokenType, std::string>::const_iterator it = names.find(token);
    if (it != names.end())
        return (it->second);
    return ("");
}

static void    getTokensStr(const std::string &str,
        std::vector<Token> &Tokens,
        int line) {
    size_t i = 0;
    while (i < str.size()) {
        std::string value = "";

        while (i < str.size() && str[i] != ';' && str[i] != '{' && str[i] != '}'
                && !std::isspace(static_cast<unsigned char>(str[i])))
            value += str[i++];
        if (!value.empty())
            Tokens.push_back(Token(line, value, Token::WORD));
        if (i >= str.size())
            break ;
        if (str[i] == ';')
            Tokens.push_back(Token(line, ";", Token::SEMICOLON));
        else if (str[i] == '{')
            Tokens.push_back(Token(line, "{", Token::OPEN_BRACE));
        else if (str[i] == '}')
            Tokens.push_back(Token(line, "}", Token::CLOSE_BRACE));
        i++;
    }
}

std::vector<Token>    Token::tokenize(const std::string& path) {
    const std::string   ext = ".conf";
    std::string::size_type  slash = path.find_last_of('/');
    std::string         name = (slash == std::string::npos)
                                ? path : path.substr(slash + 1);
    if (name.size() <= ext.size()
            || name.compare(name.size() - ext.size(), ext.size(), ext) != 0)
        throw std::runtime_error("File Error : .conf file is required");

    std::ifstream       file(path.c_str());
    std::vector<Token>  Tokens;

    if (file.is_open()) {
        std::string str;
        int         line;

        line = 1;
        while (std::getline(file, str)) {
            std::string::size_type  hash_ = str.find('#');
            if (hash_ != std::string::npos)
                str.erase(hash_);

            getTokensStr(str, Tokens, line);
            line++;
        }
        Tokens.push_back(Token(line > 1 ? line - 1 : 1, "", Token::TOKEN_EOF));
    } else {
        throw std::runtime_error("File Error : cannot open " + path);
    }
    return (Tokens);
}

