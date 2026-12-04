fichier    : bloc_server*  TOKEN_EOF
bloc_server: "server" "{"  (directive | bloc_location)*  "}"
bloc_location: "location" CHEMIN "{"  directive*  "}"
directive  : NOM  VALEUR*  ";"
