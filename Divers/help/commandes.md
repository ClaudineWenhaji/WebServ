Python :
curl -i http://127.0.0.1:8080/cgi-bin/hello.py

PHP :
curl -i http://127.0.0.1:8080/cgi-bin/hello.php

Compiler notre CGI
rustc Divers/cgi_sources/rust/hello.rs -o www/cgi-bin/hello_rust.cgi

Rust :
curl -i http://127.0.0.1:8080/cgi-bin/hello_rust.cgi

C :
curl -i http://127.0.0.1:8080/cgi-bin/hello_c.cgi

C++ :
curl -i http://127.0.0.1:8080/cgi-bin/hello_cpp.cgi

Bash :
curl -i http://127.0.0.1:8080/cgi-bin/hello.sh

Compiler les CGI
Après avoir placé les fichiers dans ton projet :
	make -f Makefile.cgi
Cette commande va générer automatiquement :
	www/cgi-bin/demo_c.cgi
	www/cgi-bin/demo_cpp.cgi
	www/cgi-bin/demo_rust.cgi
Pour supprimer uniquement ces trois binaires :
	make -f Makefile.cgi clean

curl -i -d "Bonjour CGI" "http://127.0.0.1:8080/cgi-bin/demo_rust.cgi?nom=Webserv"

Lancer les tests automatisés
	bash test_multicgi.sh

Tester un erreur :
curl -i http://127.0.0.1:8080/cgi-bin/error_rust.cgi

Tester le non-blocage :
	time curl --max-time 60 -i http://127.0.0.1:8080/cgi-bin/infinite_rust.cgi
Pendant son exécution, dans un second terminal :
	curl -i http://127.0.0.1:8080/cgi-bin/hello.py

CGI inexistant :
curl -i http://127.0.0.1:8080/cgi-bin/inexistant.cgi

CGI sans permission d'exécution
Créons une copie de notre programme Rust :
	cp www/cgi-bin/hello_rust.cgi www/cgi-bin/forbidden.cgi
	chmod 644 www/cgi-bin/forbidden.cgi
Puis :
	curl -i http://127.0.0.1:8080/cgi-bin/forbidden.cgi	


Lancer Webserv avec Valgrind :
valgrind --leak-check=full --show-leak-kinds=all --track-fds=yes --trace-children=no ./webserv config/rodrigue.conf


