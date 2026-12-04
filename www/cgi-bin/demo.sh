#!/bin/bash
if [[ "$QUERY_STRING" == status=201 ]]; then printf 'Status: 201 Created\r\n'; fi
printf 'Content-Type: text/plain; charset=utf-8\r\n\r\n'
printf 'LANG=Bash\nREQUEST_METHOD=%s\nQUERY_STRING=%s\nCONTENT_LENGTH=%s\nPID=%s\nBODY=' "$REQUEST_METHOD" "$QUERY_STRING" "$CONTENT_LENGTH" "$$"
/bin/cat
printf '\n'
