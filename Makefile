NAME		= webserv

CXX			= c++
CXXFLAGS	= -Wall -Wextra -Werror -std=c++98 -g

SRCS		= main.cpp \
		  			ConfigParser/ConfigParser.cpp \
		  			ConfigParser/print_config.cpp

OBJS		= $(SRCS:.cpp=.o)
INCLUDES	= ./Headers

all: $(NAME)

$(NAME): $(OBJS)
	$(CXX) $(CXXFLAGS) $(OBJS) -o $(NAME)
	@printf "\033[32m[OK] WebServ successfully compiled !!!\033[0m\n"

%.o: %.cpp 
	@printf "\033[36m[COMPILING] $<\033[0m\n"
	@$(CXX) $(CXXFLAGS) -I $(INCLUDES) -c $< -o $@

clean:
	rm -f $(OBJS)
	@printf "\033[33m[CLEAN] Object Files cancelled.\033[0m\n"

fclean: clean
	rm -f $(NAME)
	@printf "\033[31m[FCLEAN] Executable $(NAME) cancelled.\033[0m\n"

re: fclean all

.PHONY: all clean fclean re
