#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static const char *env(const char *k) { const char *v = getenv(k); return v ? v : ""; }
int main(void) {
    int c;
    if (!strcmp(env("QUERY_STRING"), "status=201")) printf("Status: 201 Created\r\n");
    printf("Content-Type: text/plain; charset=utf-8\r\n\r\nLANG=C\n");
    printf("REQUEST_METHOD=%s\nQUERY_STRING=%s\nCONTENT_LENGTH=%s\nPID=%ld\nBODY=", env("REQUEST_METHOD"), env("QUERY_STRING"), env("CONTENT_LENGTH"), (long)getpid());
    while ((c = getchar()) != EOF) putchar(c);
    putchar('\n');
    return 0;
}
