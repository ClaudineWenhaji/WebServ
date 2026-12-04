import os, sys
body = sys.stdin.buffer.read()
print("Status: 201 Created" if os.getenv("QUERY_STRING") == "status=201" else "Status: 200 OK")
print("Content-Type: text/plain; charset=utf-8\n")
print("LANG=Python")
for k in ("REQUEST_METHOD", "QUERY_STRING", "CONTENT_LENGTH"):
    print(k + "=" + os.getenv(k, ""))
print("PID=" + str(os.getpid()))
print("BODY=" + body.decode("utf-8", errors="replace"))
