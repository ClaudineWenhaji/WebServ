#!/usr/bin/env bash
set -u
base=${1:-http://127.0.0.1:8080}; base=${base%/}; limit=${CGI_TIMEOUT_TEST:-20}
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
ok=0; fail=0
check(){ if "$@"; then printf '\033[32mOK\033[0m\n'; ((ok+=1)); else printf '\033[31mECHEC\033[0m\n'; ((fail+=1)); fi; }
request(){ code=$(curl -sS --max-time "$limit" -D "$tmp/headers" -o "$tmp/body" -w '%{http_code}' "$@"); }
body(){ request "$1" && [[ $code == 200 ]] && grep -Fq "$2" "$tmp/body"; }
post(){ request -H 'Content-Type: text/plain' --data-binary 'Bonjour CGI' "$base/cgi-bin/post.py" && [[ $code == 200 ]] && grep -Fxq 'REQUEST_METHOD=POST' "$tmp/body" && grep -Fxq 'Octets=11' "$tmp/body" && grep -Fxq 'Body=Bonjour CGI' "$tmp/body"; }
dynamic(){ request "$base/cgi-bin/date.py" && [[ $code == 200 ]] && grep -q '^Date:' "$tmp/body" && cp "$tmp/body" "$tmp/first" && sleep 1 && request "$base/cgi-bin/date.py" && [[ $code == 200 ]] && grep -q '^Date:' "$tmp/body" && ! cmp -s "$tmp/first" "$tmp/body"; }
status(){ request "$base/cgi-bin/status.py" && [[ $code == 201 ]]; }
cookie(){ request "$base/cgi-bin/cookie.py" && [[ $code == 200 ]] && grep -iq '^Set-Cookie: webserv_demo=ok' "$tmp/headers"; }
error(){ request "$base/cgi-bin/error.py" && [[ $code == 500 ]]; }
concurrent(){ curl -fsS --max-time "$limit" "$base/cgi-bin/slow.py" > "$tmp/slow" & local pid=$!; sleep 0.3; local result=0; curl -fsS --max-time 2 "$base/cgi-bin/hello.py" | grep -Fxq 'CGI OK' || result=1; wait "$pid" || result=1; grep -Fxq 'CGI lent OK' "$tmp/slow" || result=1; return "$result"; }
timeout_test(){ request "$base/cgi-bin/infinite.py" && [[ $code == 504 || $code == 500 ]] && body "$base/cgi-bin/hello.py" 'CGI OK'; }
printf 'GET simple: '; check body "$base/cgi-bin/hello.py" 'CGI OK'
printf 'Contenu dynamique: '; check dynamic
printf 'QUERY_STRING: '; check body "$base/cgi-bin/get.py?nom=Webserv" 'QUERY_STRING=nom=Webserv'
printf 'POST: '; check post
printf 'Environnement: '; check body "$base/cgi-bin/env.py" 'REQUEST_METHOD=GET'
printf 'Cookie: '; check cookie
printf 'Status 201: '; check status
printf 'Erreur Python: '; check error
printf 'Repertoire de travail: '; check body "$base/cgi-bin/cwd.py" 'Fichier relatif=RELATIVE OK'
printf 'Concurrence: '; check concurrent
if [[ ${TEST_INFINITE:-0} == 1 ]]; then printf 'Timeout CGI: '; check timeout_test; else echo 'Timeout CGI: IGNORE (TEST_INFINITE=1 pour activer)'; fi
printf '\n%d OK / %d ECHEC\n' "$ok" "$fail"
((fail == 0))
