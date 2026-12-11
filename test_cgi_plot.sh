#!/usr/bin/env bash
set -euo pipefail

CGI_SCRIPT="./www/cgi-bin/plot.py"
URL="http://127.0.0.1:8080/cgi-bin/plot.py?freq=3&amp=4"
LOCAL_BIN="/tmp/local_plot.bin"
LOCAL_PNG="/tmp/local_plot.png"
SERVER_OUT="/tmp/webserv_plot.out"

if [[ ! -x "$CGI_SCRIPT" ]]; then
    echo "Erreur : '$CGI_SCRIPT' n'existe pas ou n'est pas exécutable (chmod +x)."
    exit 1
fi

echo "=== 1. Test local avec variables d'environnement CGI ==="
REQUEST_METHOD=GET QUERY_STRING="freq=3&amp=4" CONTENT_LENGTH=0 "$CGI_SCRIPT" > "$LOCAL_BIN"

python3 - "$LOCAL_BIN" "$LOCAL_PNG" << 'EOF'
import sys

src, dst = sys.argv[1], sys.argv[2]
with open(src, "rb") as f:
    raw = f.read()

sep = b"\r\n\r\n" if b"\r\n\r\n" in raw else b"\n\n"
if sep not in raw:
    sys.stderr.write("Erreur : séparateur d'en-têtes CGI introuvable.\n")
    sys.exit(1)

headers, body = raw.split(sep, 1)
print("En-têtes CGI locaux :")
print(headers.decode("latin-1", errors="replace"))

with open(dst, "wb") as f:
    f.write(body)
EOF

echo "Type du fichier PNG local :"
file "$LOCAL_PNG"

echo ""
echo "=== 2. Test via Webserv avec curl ==="
HTTP_CODE=$(curl -sS -w "%{http_code}" -o "$SERVER_OUT" "$URL")
echo "Code HTTP reçu : $HTTP_CODE"
echo "Type du fichier reçu depuis Webserv :"
file "$SERVER_OUT"

if [[ "$HTTP_CODE" != "200" ]] || ! file "$SERVER_OUT" | grep -q "PNG image data"; then
    echo ""
    echo "Aperçu de la réponse reçue depuis Webserv :"
    head -c 300 "$SERVER_OUT"
    echo ""
    exit 1
fi

echo "Succès : Webserv a bien renvoyé une image PNG valide."