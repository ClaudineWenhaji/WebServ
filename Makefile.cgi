CC = cc
CXX = c++
RUSTC = rustc
.PHONY: all clean
all: www/cgi-bin/demo_c.cgi www/cgi-bin/demo_cpp.cgi www/cgi-bin/demo_rust.cgi
www/cgi-bin/demo_c.cgi: Divers/cgi_sources/c/demo.c
	$(CC) -Wall -Wextra -Werror $< -o $@
www/cgi-bin/demo_cpp.cgi: Divers/cgi_sources/cpp/demo.cpp
	$(CXX) -Wall -Wextra -Werror -std=c++98 $< -o $@
www/cgi-bin/demo_rust.cgi: Divers/cgi_sources/rust/demo.rs
	$(RUSTC) $< -o $@
clean:
	rm -f www/cgi-bin/demo_c.cgi www/cgi-bin/demo_cpp.cgi www/cgi-bin/demo_rust.cgi
