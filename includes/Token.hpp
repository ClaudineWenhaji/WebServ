/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Token.hpp                                          :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: vnaoussi <vnaoussi@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/15 15:16:48 by vnaoussi          #+#    #+#             */
/*   Updated: 2026/11/15 20:08:16 by vnaoussi         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef TOKENIZER_HPP
# define TOKENIZER_HPP

#include <string>
#include <vector>

struct  Token {
    enum    TokenType {
        WORD,
        OPEN_BRACE,
        CLOSE_BRACE,
        SEMICOLON,
        TOKEN_EOF
    };

    static void                 printToken(std::vector<Token>& Tokens);
    static std::string          convertTokenTypeToStr(TokenType token);
    static std::vector<Token>   tokenize(const std::string& path);

    int         line;
    std::string value;
    TokenType   type;

    Token(int l, const std::string& v, TokenType t): line(l), value(v), type(t)
    {}

};

#endif
