NAME		= webserv

CXX			= c++
CXXFLAGS	= -Wall -Wextra -Werror -std=c++98 -g

SRCS		= $(shell find ./srcs -name "*.cpp")
OBJS		= $(SRCS:.cpp=.o)
DEPS		= $(OBJS:.o=.d)
INCLUDES	= includes

all: $(NAME)

$(NAME): $(OBJS)
	@printf "\033[33m"[Linking] $(NAME)...\033[33m\n
	$(CXX) $(CXXFLAGS) $(OBJS) -o $(NAME)
	@printf "\033[32m[OK] WebServ successfully compiled !!!\033[0m\n"

%.o: %.cpp
	@printf "\033[36m[COMPILING] $<\033[0m\n"
	@$(CXX) $(CXXFLAGS) -MMD -MP -I $(INCLUDES) -c $< -o $@

clean:
	rm -f $(OBJS) $(DEPS)
	@printf "\033[33m[CLEAN] Object Files cancelled.\033[0m\n"

fclean: clean
	rm -f $(NAME)
	@printf "\033[31m[FCLEAN] Executable $(NAME) cancelled.\033[0m\n"

re: fclean all

-include $(DEPS)

.PHONY: all clean fclean re
