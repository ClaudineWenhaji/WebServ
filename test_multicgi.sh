#!/bin/bash
base=${1:-http://127.0.0.1:8080}
tmp=$(mktemp) || exit 1
trap 'rm -f "$tmp"' EXIT
ok=0; fail=0
check() {
  local label=$1 expected=$2 code; shift 2
  code=$(curl -sS --max-time 10 -o "$tmp" -w '%{http_code}' "$@") || code=error
  if [[ "$code" == "$expected" ]] && grep -Fxq "LANG=$lang" "$tmp" && grep -Fxq "REQUEST_METHOD=$method" "$tmp" && grep -Fxq "QUERY_STRING=$query" "$tmp" && grep -Fxq "CONTENT_LENGTH=$length" "$tmp" && grep -Eq '^PID=[0-9]+$' "$tmp" && grep -Fxq "BODY=$body" "$tmp"; then
    printf 'OK    %s %s\n' "$lang" "$label"; ((ok+=1))
  else
    printf 'ECHEC %s %s (HTTP %s)\n' "$lang" "$label" "$code"; ((fail+=1))
  fi
}
for pair in 'Python:demo.py' 'PHP:demo.php' 'Rust:demo_rust.cgi' 'C:demo_c.cgi' 'C++:demo_cpp.cgi' 'Bash:demo.sh'; do
  lang=${pair%%:*}; url="$base/cgi-bin/${pair#*:}"
  method=GET; query='nom=Webserv'; length=0; body=''
  check GET 200 "$url?$query"
  method=POST; query='nom=Webserv'; body='Bonjour CGI'; length=11
  check POST 200 -H 'Content-Type: text/plain' --data-binary "$body" "$url?$query"
  method=GET; query=status=201; length=0; body=''
  check STATUS 201 "$url?$query"
done
printf '\nTOTAL: %s OK / %s ECHEC\n' "$ok" "$fail"
[[ $fail == 0 ]]
