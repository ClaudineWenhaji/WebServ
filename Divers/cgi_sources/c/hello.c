#include <stdio.h>
#include <unistd.h>

int main(void)
{
    printf("Content-Type: text/plain; charset=utf-8\r\n");
    printf("\r\n");

    printf("C CGI OK\n");
    printf("Bonjour depuis Webserv !\n");
    printf("PID: %d\n", (int)getpid());

    return (0);
}
