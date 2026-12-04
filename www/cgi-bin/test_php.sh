#!/usr/bin/env bash
set -u
BASE=${1:-http://127.0.0.1:8080}/cgi-bin
ok=0; fail=0
check() { local name=$1 expected=$2 result; shift 2; if result=$(curl -fsS --max-time 10 "$@") && grep -Fq "$expected" <<< "$result"; then echo "OK: $name"; ((ok+=1)); else echo "ECHEC: $name"; ((fail+=1)); fi; }
check hello 'PHP CGI OK' "$BASE/hello.php"
check get 'Nom=Webserv' "$BASE/get.php?nom=Webserv"
check post 'Body=Bonjour CGI' -H 'Content-Type: text/plain' --data 'Bonjour CGI' "$BASE/post.php"
check form 'Bonjour Webserv' --data 'nom=Webserv' "$BASE/form.php"
check env 'REQUEST_METHOD=GET' "$BASE/env.php"
check cookie 'Set-Cookie: webserv_demo=OK' -i "$BASE/cookie.php"
check status '201' -o /dev/null -w '%{http_code}' "$BASE/status.php"
echo "$ok OK / $fail ECHEC"
((fail == 0))
