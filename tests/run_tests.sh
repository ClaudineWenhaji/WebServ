#!/usr/bin/env bash
# Tests d'intégration de webserv, avec curl.
#
# C'est la suite de référence pour la correction finale : le projet doit
# passer TOUS les tests. Certaines sections (CGI, multipart, envois
# partiels...) échouent tant que la fonctionnalité n'est pas implémentée.
#
#   ./tests/run_tests.sh                    tous les tests
#   ONLY="cgi charge" ./tests/run_tests.sh  seulement ces sections
#   VALGRIND=1 ./tests/run_tests.sh         sous valgrind (fuites, erreurs)
#   VERBOSE=1 ./tests/run_tests.sh          headers + body des tests ratés
#   SLOW=1 ./tests/run_tests.sh             ajoute les tests longs (timeout client)
#
# Sections : statique chemins dossiers methodes redirections upload limites
#            vhosts ports erreurs connexion robustesse charge cgi
#
# Rappel : root se comporte comme dans le sujet, le préfixe de la location
# est retiré (/upload/f.txt avec root R -> R/f.txt).
#
# Le site et la config sont générés dans un dossier temporaire : le script
# ne touche pas au dépôt. Code de sortie : 0 si tout passe, 1 sinon.

cd "$(dirname "$0")/.." || exit 1

BIN=./webserv
P1=8180          # server principal
P2=8181          # deux virtual hosts sur le même port
P3=8182          # autre port, autre contenu, interface 127.0.0.1
TMP=$(mktemp -d)
H="$TMP/headers"
B="$TMP/body"
LOG="$TMP/webserv.log"
PY=$(command -v python3)
PASS=0
FAIL=0
PID=
SECTION=
SKIP=
SECTIONS=()
declare -A SEC_OK SEC_KO

cleanup() {
    exec 4>&- 2>/dev/null
    [ -n "$PID" ] && kill -INT "$PID" 2>/dev/null && wait "$PID" 2>/dev/null
    pkill -f "$TMP/cgi/" 2>/dev/null
    rm -rf "$TMP"
}
trap cleanup EXIT

if [ ! -x "$BIN" ]; then
    echo "$BIN introuvable : lance make d'abord." >&2
    exit 1
fi
if [ -z "$PY" ]; then
    echo "python3 introuvable : nécessaire pour les CGI de test." >&2
    exit 1
fi

# ---------------------------------------------------------------- site ------

W="$TMP/www"
C="$TMP/cgi"
mkdir -p "$W/sub" "$W/noindex" "$W/errors" "$W/private" "$TMP/up" \
         "$TMP/vhost_b" "$TMP/port3" "$C/sub"
echo "<p>index</p>"  > "$W/index.html"
echo "body{}"        > "$W/style.css"
echo "texte"         > "$W/sub/a.txt"
echo "<p>sub</p>"    > "$W/sub/index.html"
echo "rien"          > "$W/noindex/f.txt"
echo "PAGE404"       > "$W/errors/404.html"
echo "PAGE405"       > "$W/errors/405.html"
echo "secret"        > "$W/private/secret.txt"
chmod 000 "$W/private/secret.txt"
echo "<p>vhost B</p>" > "$TMP/vhost_b/index.html"
echo "<p>port 3</p>"  > "$TMP/port3/index.html"
head -c 2048 /dev/zero        > "$TMP/2k.bin"
head -c 200000 /dev/zero      > "$TMP/200k.bin"
head -c 5000000 /dev/urandom  > "$TMP/5m.bin"
cp "$TMP/5m.bin" "$W/big.bin"
printf 'ligne 1\nligne 2 \xff\x00 binaire\n' > "$TMP/photo.bin"

# --- scripts CGI (exécutés par python3, configuré via cgi_extension) ---

cat > "$C/hello.py" <<'EOF'
print("Content-Type: text/plain")
print()
print("hello cgi")
EOF

# Affiche les variables d'environnement CGI et le body reçu sur stdin.
cat > "$C/env.py" <<'EOF'
import os, sys
body = sys.stdin.read()
sys.stdout.write("Content-Type: text/plain\r\n\r\n")
for k in ("REQUEST_METHOD", "QUERY_STRING", "CONTENT_LENGTH", "CONTENT_TYPE",
          "SERVER_PROTOCOL", "GATEWAY_INTERFACE", "SERVER_PORT",
          "SCRIPT_NAME", "SCRIPT_FILENAME", "PATH_INFO", "HTTP_X_TEST",
          "HTTP_HOST", "REMOTE_ADDR"):
    sys.stdout.write("%s=%s\n" % (k, os.environ.get(k, "")))
sys.stdout.write("BODY=%s\n" % body)
EOF

# Renvoie le body tel quel (intégrité binaire, chunked).
cat > "$C/echo.py" <<'EOF'
import sys
data = sys.stdin.buffer.read()
sys.stdout.write("Content-Type: application/octet-stream\r\n\r\n")
sys.stdout.flush()
sys.stdout.buffer.write(data)
EOF

# Grosse sortie sans Content-Length : la fin est marquée par EOF.
cat > "$C/big.py" <<'EOF'
import sys
sys.stdout.write("Content-Type: text/plain\r\n\r\n")
sys.stdout.write("a" * 300000)
sys.stdout.write("FIN")
EOF

cat > "$C/status.py" <<'EOF'
import sys
sys.stdout.write("Status: 404 Not Found\r\nContent-Type: text/plain\r\n\r\nnope")
EOF

cat > "$C/cookie.py" <<'EOF'
import sys
sys.stdout.write("Content-Type: text/plain\r\nSet-Cookie: id=42\r\n\r\nok")
EOF

# Doit être lancé dans son dossier pour trouver data.txt.
cat > "$C/sub/cwd.py" <<'EOF'
import sys
sys.stdout.write("Content-Type: text/plain\r\n\r\n" + open("data.txt").read())
EOF
echo "donnees relatives" > "$C/sub/data.txt"

cat > "$C/loop.py" <<'EOF'
while True:
    pass
EOF

cat > "$C/crash.py" <<'EOF'
import sys
sys.exit(1)
EOF

echo "pas un cgi" > "$C/readme.txt"

# ---------------------------------------------------------------- config ----

cat > "$TMP/test.conf" <<EOF
server {
    listen $P1;
    server_name main.test;
    client_max_body_size 1K;
    error_page 404 /errors/404.html;
    error_page 405 /errors/405.html;

    location / {
        root $W;
        index index.html;
        allowed_methods GET;
    }
    location /noindex {
        root $W/noindex;
        autoindex on;
        allowed_methods GET;
    }
    location /post {
        root $W;
        allowed_methods GET POST;
    }
    location /upload {
        root $TMP/up;
        allowed_methods GET POST DELETE;
        upload $TMP/up;
    }
    location /form {
        root $TMP/up;
        allowed_methods POST;
        client_max_body_size 1M;
        upload $TMP/up;
    }
    location /grand {
        root $TMP/up;
        allowed_methods POST;
        client_max_body_size 1M;
        upload $TMP/up;
    }
    location /illimite {
        root $TMP/up;
        allowed_methods GET POST;
        client_max_body_size 0;
        upload $TMP/up;
    }
    location /ancien {
        return 301 /index.html;
    }
    location /temporaire {
        return 302 /index.html;
    }
    location /cgi {
        root $C;
        index hello.py;
        allowed_methods GET POST;
        client_max_body_size 10M;
        cgi_extension .py $PY;
    }
    location /cgi-petit {
        root $C;
        allowed_methods GET POST;
        client_max_body_size 100;
        cgi_extension .py $PY;
    }
    location /cgi-get {
        root $C;
        allowed_methods GET;
        cgi_extension .py $PY;
    }
    location /cgi-casse {
        root $C;
        allowed_methods GET;
        cgi_extension .py /chemin/inexistant/python;
    }
}

server {
    listen $P2;
    server_name a.test;
    location / { root $W; index index.html; allowed_methods GET; }
}

server {
    listen $P2;
    server_name b.test;
    location / { root $TMP/vhost_b; index index.html; allowed_methods GET; }
}

server {
    listen 127.0.0.1:$P3;
    location / { root $TMP/port3; index index.html; allowed_methods GET; }
}
EOF

# ---------------------------------------------------------- démarrage -------

if [ -n "$VALGRIND" ]; then
    valgrind -q --leak-check=full --show-leak-kinds=definite,indirect \
        --error-exitcode=42 "$BIN" "$TMP/test.conf" > "$LOG" 2>&1 &
else
    "$BIN" "$TMP/test.conf" > "$LOG" 2>&1 &
fi
PID=$!

for _ in $(seq 1 100); do
    curl -s -o /dev/null "http://127.0.0.1:$P1/" && break
    if ! kill -0 "$PID" 2>/dev/null; then
        echo "webserv s'est arrêté au démarrage :" >&2
        cat "$LOG" >&2
        exit 1
    fi
    sleep 0.1
done

# ------------------------------------------------------------- helpers ------

# section NOM [DETAIL] : démarre une section (ignorée si absente de $ONLY).
section() {
    SECTION=$1
    SKIP=
    if [ -n "$ONLY" ] && [[ " $ONLY " != *" $1 "* ]]; then
        SKIP=1
        return
    fi
    SECTIONS+=("$1")
    SEC_OK[$1]=0
    SEC_KO[$1]=0
    echo "== $1${2:+ ($2)}"
}

ok() {
    PASS=$((PASS + 1)); SEC_OK[$SECTION]=$((SEC_OK[$SECTION] + 1))
    printf "  \033[32mOK\033[0m   %s\n" "$1"
}
ko() {
    FAIL=$((FAIL + 1)); SEC_KO[$SECTION]=$((SEC_KO[$SECTION] + 1))
    printf "  \033[31mKO\033[0m   %s : %s\n" "$1" "$2"
    if [ -n "$VERBOSE" ]; then
        [ -s "$H" ] && sed 's/^/         /' "$H"
        [ -s "$B" ] && head -c 300 "$B" | sed 's/^/         | /' && echo
    fi
}

# result NOM CONDITION MESSAGE_SI_KO : vérifie une condition shell.
result() {
    [ -n "$SKIP" ] && return
    if eval "$2"; then ok "$1"; else ko "$1" "$3"; fi
}

# check NOM CODE HEADER BODY -- args curl...
#   CODE   : code attendu, ou alternatives "500|502"
#   HEADER : regex (insensible à la casse) qu'un header doit vérifier, ou ""
#   BODY   : sous-chaîne que le body doit contenir, ou ""
check() {
    local name=$1 code=$2 header=$3 body=$4 got
    shift 4
    [ -n "$SKIP" ] && return
    : > "$H"; : > "$B"
    curl -s --max-time 5 -D "$H" -o "$B" "$@"
    # dernière ligne de statut (avec -L, curl écrit chaque réponse)
    got=$(grep -a "^HTTP/" "$H" | tail -1 | awk '{print $2}')
    if ! [[ "$got" =~ ^($code)$ ]]; then
        ko "$name" "attendu $code, reçu ${got:-rien}"
    elif [ -n "$header" ] && ! tr -d '\r' < "$H" | grep -qiE "$header"; then
        ko "$name" "header '$header' absent"
    elif [ -n "$body" ] && ! grep -qF -- "$body" "$B"; then
        ko "$name" "body sans '$body'"
    else
        ok "$name"
    fi
}

# raw NOM CODE REQUETE [PORT] : requête brute (format printf) via /dev/tcp,
# vérifie le code de la première ligne de réponse.
raw() {
    local name=$1 code=$2 req=$3 port=${4:-$P1} got
    [ -n "$SKIP" ] && return
    got=$(exec 3<>"/dev/tcp/127.0.0.1/$port" || exit
          printf "$req" >&3
          timeout 3 head -1 <&3 | awk '{print $2}')
    if [[ "$got" =~ ^($code)$ ]]; then ok "$name"
    else ko "$name" "attendu $code, reçu ${got:-rien}"; fi
}

alive() { check "serveur toujours vivant" 200 "" "" "$U/"; }

U="http://127.0.0.1:$P1"

# ============================================================== tests =======

section statique
check "GET /"                       200 "^content-type: text/html" "index" "$U/"
check "GET /style.css"              200 "^content-type: text/css"  "body{}" "$U/style.css"
check "GET /sub/a.txt"              200 "^content-type: text/plain" "texte" "$U/sub/a.txt"
check "Content-Length exact"        200 "^content-length: 13$" "" "$U/index.html"
check "query string ignorée"        200 "" "index" "$U/index.html?x=1"
check "fichier illisible"           403 "" "" "$U/private/secret.txt"
[ -z "$SKIP" ] && curl -s --max-time 20 -o "$TMP/dl.bin" "$U/big.bin"
result "gros fichier 5 Mo intact"   'cmp -s "$TMP/dl.bin" "$W/big.bin"' \
                                    "fichier reçu tronqué ou différent (send partiel ?)"

section chemins
check "décodage %XX"                200 "" "body{}" "$U/%73tyle.css"
check "/sub/../index.html"          200 "" "index" --path-as-is "$U/sub/../index.html"
check "sortie du root (..)"         400 "" "" --path-as-is "$U/../../etc/passwd"
check "%2e%2e encodé"               400 "" "" --path-as-is "$U/%2e%2e/%2e%2e/etc/passwd"

section dossiers
check "dossier sans / -> 301"       301 "^location: /sub/$" "" "$U/sub"
check "dossier avec index"          200 "" "sub" "$U/sub/"
check "autoindex"                   200 "" "f.txt" "$U/noindex/"
check "dossier sans index -> 403"   403 "" "" "$U/errors/"
check "inexistant -> page 404"      404 "" "PAGE404" "$U/nexiste"

section methodes
check "DELETE interdit -> 405"      405 "^allow: GET$" "PAGE405" -X DELETE "$U/"
check "POST sur GET seul -> 405"    405 "^allow: GET$" "" -X POST --data-binary "x" "$U/"
check "méthode inconnue -> 501"     501 "" "" -X PUT "$U/"
check "POST sans upload -> 403"     403 "" "" -X POST --data-binary "x" "$U/post/x"

section redirections
check "return 301"                  301 "^location: /index.html$" "" "$U/ancien"
check "return 302"                  302 "^location: /index.html$" "" "$U/temporaire"
check "suivre la redirection"       200 "" "index" -L "$U/ancien"

section upload
check "POST /upload/f.txt"          201 "" "" -X POST --data-binary "hello" "$U/upload/f.txt"
check "relire le fichier"           200 "" "hello" "$U/upload/f.txt"
check "POST doublon -> 409"         409 "" "" -X POST --data-binary "hello" "$U/upload/f.txt"
check "POST sur le dossier"         201 "" "" -X POST --data-binary "zz" "$U/upload/"
check "upload chunked"              201 "" "" -X POST -H "Transfer-Encoding: chunked" \
                                        --data-binary "chunk" "$U/upload/c.txt"
result "body chunked dé-chunké"     '[ "$(cat "$TMP/up/c.txt" 2>/dev/null)" = "chunk" ]' \
                                    "le fichier ne contient pas exactement le body"
check "DELETE -> 204"               204 "" "" -X DELETE "$U/upload/f.txt"
check "DELETE encore -> 404"        404 "" "" -X DELETE "$U/upload/f.txt"
check "upload 5 Mo"                 201 "" "" --max-time 20 -X POST \
                                        --data-binary @"$TMP/5m.bin" "$U/illimite/5m.bin"
result "upload 5 Mo intact"         'cmp -s "$TMP/5m.bin" "$TMP/up/5m.bin"' \
                                    "fichier écrit différent de l'original"
# Formulaire navigateur (multipart/form-data) : le fichier doit être stocké
# sous son filename=, sans les boundaries.
check "formulaire multipart"        201 "" "" -F "fichier=@$TMP/photo.bin;filename=photo.bin" "$U/form/"
result "multipart : fichier intact" 'cmp -s "$TMP/photo.bin" "$TMP/up/photo.bin"' \
                                    "absent, mal nommé ou contient les boundaries"

section limites
check "2K sur limite 1K -> 413"     413 "^connection: close" "" -X POST --data-binary @"$TMP/2k.bin" "$U/upload/big"
check "2K sur /grand (1M)"          201 "" "" -X POST --data-binary @"$TMP/2k.bin" "$U/grand/big_1m"
check "200K sur /illimite (0)"      201 "" "" -X POST --data-binary @"$TMP/200k.bin" "$U/illimite/big_0"
check "200K chunked sur 1K -> 413"  413 "" "" -X POST -H "Transfer-Encoding: chunked" \
                                        --data-binary @"$TMP/200k.bin" "$U/upload/big2"
check "gros body + 405 anticipé"    405 "^connection: close" "" -X DELETE --data-binary @"$TMP/200k.bin" "$U/"

section vhosts "port $P2"
check "Host a.test"                 200 "" "index" -H "Host: a.test" "http://127.0.0.1:$P2/"
check "Host b.test"                 200 "" "vhost B" -H "Host: b.test" "http://127.0.0.1:$P2/"
check "Host inconnu -> 1er server"  200 "" "index" -H "Host: zzz" "http://127.0.0.1:$P2/"

section ports "plusieurs ports, contenus différents"
check "port $P3 : autre contenu"    200 "" "port 3" "http://127.0.0.1:$P3/"
check "port $P1 inchangé"           200 "" "index" "$U/"

section erreurs "pages par défaut"
check "404 sans error_page"         404 "^content-type: text/html" "404" "http://127.0.0.1:$P3/nexiste"
check "405 sans error_page"         405 "^allow: GET$" "405" -X DELETE "http://127.0.0.1:$P3/"
check "body d'erreur non vide"      404 "^content-length: [1-9]" "" "http://127.0.0.1:$P3/nexiste"

section connexion
[ -z "$SKIP" ] && reuse=$(curl -s -o /dev/null -o /dev/null -w "%{num_connects} " "$U/" "$U/style.css")
result "keep-alive (connexion réutilisée)" '[ "$reuse" = "1 0 " ]' "num_connects = $reuse"
if [ -z "$SKIP" ]; then
    # le serveur doit fermer lui-même la connexion (sinon cat attend 3 s)
    (exec 3<>"/dev/tcp/127.0.0.1/$P1"
     printf 'GET / HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n' >&3
     timeout 3 cat <&3 > /dev/null)
    closed=$?
fi
result "Connection: close -> fermeture" '[ "$closed" = "0" ]' "connexion laissée ouverte"
raw "HTTP/1.0 sans Host"            200 'GET / HTTP/1.0\r\n\r\n'
raw "requête mal formée -> 400"     400 'GARBAGE\r\n\r\n'
raw "HTTP/1.1 sans Host -> 400"     400 'GET / HTTP/1.1\r\n\r\n'
raw "version inconnue -> 505"       505 'GET / HTTP/9.9\r\nHost: x\r\n\r\n'
raw "Content-Length invalide -> 400" 400 'POST /upload/x HTTP/1.1\r\nHost: x\r\nContent-Length: abc\r\n\r\n'
raw "header énorme -> 400|413|431"  '400|413|431' "GET / HTTP/1.1\r\nHost: x\r\nX-Big: $(head -c 20000 /dev/zero | tr '\0' a)\r\n\r\n"
raw "URI énorme -> 400|414"         '400|414' "GET /$(head -c 20000 /dev/zero | tr '\0' a) HTTP/1.1\r\nHost: x\r\n\r\n"
if [ -z "$SKIP" ]; then
    # deux requêtes envoyées d'un coup sur la même connexion
    n=$(exec 3<>"/dev/tcp/127.0.0.1/$P1"
        printf 'GET / HTTP/1.1\r\nHost: x\r\n\r\nGET /style.css HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n' >&3
        timeout 3 cat <&3 | grep -c "^HTTP/1.1 200")
fi
result "requêtes enchaînées (pipelining)" '[ "$n" = "2" ]' "$n réponse(s) 200 au lieu de 2"

section robustesse "non bloquant, déconnexions"
if [ -z "$SKIP" ]; then
    # un client lent ne doit pas bloquer les autres
    exec 4<>"/dev/tcp/127.0.0.1/$P1"
    printf 'GET / HTTP/1.1\r\nHo' >&4
fi
check "servi malgré un client à moitié envoyé" 200 "" "index" --max-time 3 "$U/"
if [ -z "$SKIP" ]; then
    printf 'st: x\r\nConnection: close\r\n\r\n' >&4
    got=$(timeout 3 head -1 <&4 | awk '{print $2}')
    exec 4>&-
fi
result "client lent terminé ensuite" '[ "$got" = "200" ]' "reçu ${got:-rien}"
if [ -z "$SKIP" ]; then
    # client qui part au milieu du body
    exec 4<>"/dev/tcp/127.0.0.1/$P1"
    printf 'POST /grand/coupe HTTP/1.1\r\nHost: x\r\nContent-Length: 100000\r\n\r\n0123456789' >&4
    exec 4>&-
    # client qui part avant de lire une grosse réponse
    exec 4<>"/dev/tcp/127.0.0.1/$P1"
    printf 'GET /big.bin HTTP/1.1\r\nHost: x\r\n\r\n' >&4
    exec 4>&-
    sleep 0.3
fi
alive
result "body coupé non enregistré"  '[ ! -e "$TMP/up/coupe" ]' "fichier partiel créé"
if [ -n "$SLOW" ] && [ -z "$SKIP" ]; then
    # une requête ne doit jamais rester bloquée indéfiniment
    start=$(date +%s)
    (exec 3<>"/dev/tcp/127.0.0.1/$P1"
     printf 'GET / HTTP/1.1\r\nHost: x\r\n' >&3
     timeout 90 cat <&3 > /dev/null)
    t=$(( $(date +%s) - start ))
    result "client inactif fermé par le serveur" '[ "$t" -lt 90 ]' \
        "connexion toujours ouverte après 90 s"
fi

section charge
[ -z "$SKIP" ] && codes=$(seq 200 | xargs -P 50 -I{} curl -s --max-time 10 -o /dev/null \
    -w "%{http_code}\n" "$U/" | grep -c "^200$")
result "200 requêtes, 50 en parallèle" '[ "$codes" = "200" ]' "$codes/200 réussies"
[ -z "$SKIP" ] && codes=$(seq 20 | xargs -P 20 -I{} curl -s --max-time 20 -o /dev/null \
    -w "%{http_code} %{size_download}\n" "$U/big.bin" | grep -c "^200 5000000$")
result "20 téléchargements de 5 Mo en parallèle" '[ "$codes" = "20" ]' "$codes/20 complets"
alive

section cgi "python3"
check "GET script"                  200 "^content-type: text/plain" "hello cgi" "$U/cgi/hello.py"
check "index CGI"                   200 "" "hello cgi" "$U/cgi/"
check "REQUEST_METHOD"              200 "" "REQUEST_METHOD=GET" "$U/cgi/env.py?a=1&b=2"
check "QUERY_STRING"                200 "" "QUERY_STRING=a=1&b=2" "$U/cgi/env.py?a=1&b=2"
check "SERVER_PROTOCOL"             200 "" "SERVER_PROTOCOL=HTTP/1.1" "$U/cgi/env.py"
check "GATEWAY_INTERFACE"           200 "" "GATEWAY_INTERFACE=CGI/1.1" "$U/cgi/env.py"
check "SERVER_PORT"                 200 "" "SERVER_PORT=$P1" "$U/cgi/env.py"
check "SCRIPT_NAME"                 200 "" "SCRIPT_NAME=/cgi/env.py" "$U/cgi/env.py"
check "headers -> HTTP_*"           200 "" "HTTP_X_TEST=abc" -H "X-Test: abc" "$U/cgi/env.py"
check "PATH_INFO"                   200 "" "PATH_INFO=/extra/chemin" "$U/cgi/env.py/extra/chemin"
check "POST : CONTENT_LENGTH"       200 "" "CONTENT_LENGTH=5" -X POST --data-binary "a=b&c" "$U/cgi/env.py"
check "POST : CONTENT_TYPE"         200 "" "CONTENT_TYPE=application/x-www-form-urlencoded" \
                                        -X POST --data "a=b" "$U/cgi/env.py"
check "POST : body sur stdin"       200 "" "BODY=a=b&c" -X POST --data-binary "a=b&c" "$U/cgi/env.py"
check "POST chunked -> dé-chunké"   200 "" "BODY=morceau" -X POST -H "Transfer-Encoding: chunked" \
                                        --data-binary "morceau" "$U/cgi/env.py"
[ -z "$SKIP" ] && curl -s --max-time 20 -o "$TMP/echo.bin" -X POST \
    --data-binary @"$TMP/5m.bin" "$U/cgi/echo.py"
result "POST 5 Mo -> CGI -> réponse intacte" 'cmp -s "$TMP/echo.bin" "$TMP/5m.bin"' \
                                    "sortie du CGI différente du body envoyé"
check "sortie sans Content-Length (EOF)" 200 "" "FIN" "$U/cgi/big.py"
result "sortie complète (300003 octets)" '[ "$(wc -c < "$B")" = "300003" ]' \
                                    "$(wc -c < "$B" 2>/dev/null) octets reçus"
check "header Status: du CGI"       404 "" "nope" "$U/cgi/status.py"
check "headers du CGI transmis"     200 "^set-cookie: id=42" "ok" "$U/cgi/cookie.py"
check "exécuté dans son dossier"    200 "" "donnees relatives" "$U/cgi/sub/cwd.py"
check "fichier non CGI servi tel quel" 200 "" "pas un cgi" "$U/cgi/readme.txt"
check "script inexistant -> 404"    404 "" "" "$U/cgi/nexiste.py"
check "méthode interdite -> 405"    405 "^allow: GET$" "" -X POST --data-binary "x" "$U/cgi-get/hello.py"
check "body trop gros -> 413"       413 "" "" -X POST --data-binary @"$TMP/2k.bin" "$U/cgi-petit/env.py"
check "interpréteur absent -> 500"  500 "" "" "$U/cgi-casse/hello.py"
check "CGI qui plante -> 500|502"   '500|502' "" "" "$U/cgi/crash.py"
if [ -z "$SKIP" ]; then
    # CGI infini : le serveur doit continuer à servir, puis couper le CGI.
    start=$(date +%s)
    ( curl -s --max-time 60 -o /dev/null -w "%{http_code}" "$U/cgi/loop.py" > "$TMP/loop.code" ) &
    LOOP=$!
    sleep 0.5
fi
check "serveur libre pendant un CGI infini" 200 "" "index" --max-time 3 "$U/"
if [ -z "$SKIP" ]; then
    wait "$LOOP"
    t=$(( $(date +%s) - start ))
    got=$(cat "$TMP/loop.code")
fi
result "CGI infini coupé (504|500|502)" '[[ "$got" =~ ^(504|500|502)$ ]] && [ "$t" -lt 60 ]' \
                                    "reçu ${got:-rien} après ${t}s"
result "processus CGI tué"          '! pgrep -f "$C/loop.py" > /dev/null' \
                                    "loop.py tourne encore"
[ -z "$SKIP" ] && codes=$(seq 20 | xargs -P 20 -I{} curl -s --max-time 10 -o /dev/null \
    -w "%{http_code}\n" "$U/cgi/hello.py" | grep -c "^200$")
result "20 CGI en parallèle"        '[ "$codes" = "20" ]' "$codes/20 réussis"
result "pas de processus zombie"    '! ps -o stat= --ppid "$PID" 2>/dev/null | grep -q Z' \
                                    "zombies : waitpid manquant"
alive

# ---------------------------------------------------------------- bilan -----

kill -INT "$PID" 2>/dev/null
wait "$PID"
STATUS=$?
PID=

if [ -n "$VALGRIND" ]; then
    section valgrind
    result "0 erreur, 0 fuite" \
        '[ "$STATUS" != "42" ] && ! grep -qE "definitely lost|Invalid|uninitialised" "$LOG"' \
        "voir ci-dessous"
    [ "$STATUS" = "42" ] && grep -E "^==" "$LOG" | head -30
fi

echo
echo "Bilan par section :"
for s in "${SECTIONS[@]}"; do
    total=$((SEC_OK[$s] + SEC_KO[$s]))
    if [ "${SEC_KO[$s]}" -eq 0 ]; then color=32; else color=31; fi
    printf "  \033[%sm%-12s %3d/%-3d\033[0m\n" "$color" "$s" "${SEC_OK[$s]}" "$total"
done
echo
echo "Résultat : $PASS OK, $FAIL KO"
[ "$FAIL" -eq 0 ]
