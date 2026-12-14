#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winsock2.h>
#include <ws2tcpip.h>


#define DEFAULT_PORT 3000
#define BUF_LEN 4096

struct addrinfo *result = NULL, *ptr = NULL, hints;
WSADATA wsaData;
SOCKET ListenSocket = INVALID_SOCKET;
SOCKET ClientSocket = INVALID_SOCKET;

static void clear_stdin(void); // Clean our input stream so we get the proper shit we need
static int send_all(SOCKET sock, const char *data, int len); // Prevent cutoff midway (send() <- alone isn't enough) We want to make sure we send everything
static void send_http_response(SOCKET client, const char *status, const char *content, const char *body); 
static void handle_client(SOCKET client, int port); 

int main(void)
{
    int port = DEFAULT_PORT;
    int iResult;

    int wsaErr = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (wsaErr != 0)
    {
        printf("WSAStartup failed: %d\n", wsaErr);
        return 1;
    }

    printf("Please provide a port (default %d): ", DEFAULT_PORT);
    if (scanf("%d", &port) != 1 || port <= 0 || port > 65535)
    {
        clear_stdin();
        printf("Non-optimal or invalid port. Hosting at port %d.\n", DEFAULT_PORT);
        port = DEFAULT_PORT;
    }

    /*
    / This tells getaddrinfo() what kind of socket address we want back
    / so that it can generate a valid address for our socket() and bind()
    */
    ZeroMemory(&hints, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    hints.ai_flags = AI_PASSIVE;

    char port_str[6];
    snprintf(port_str, sizeof(port_str), "%d", port);

    iResult = getaddrinfo(NULL, port_str, &hints, &result);
    if (iResult != 0)
    {
        printf("Could not run getaddrinfo(): %d\n", iResult);
        WSACleanup();
        return 1;
    }

    ListenSocket = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
    if (ListenSocket == INVALID_SOCKET)
    {
        printf("Could not create socket: %d\n", WSAGetLastError());
        freeaddrinfo(result);
        WSACleanup();
        return 1;
    }

    BOOL reuse = TRUE;
    setsockopt(ListenSocket, SOL_SOCKET, SO_REUSEADDR, (const char *)&reuse, sizeof(reuse));

    iResult = bind(ListenSocket, result->ai_addr, (int)result->ai_addrlen);
    freeaddrinfo(result);
    if (iResult == SOCKET_ERROR)
    {
        printf("bind failed: %d\n", WSAGetLastError());
        closesocket(ListenSocket);
        WSACleanup();
        return 1;
    }

    iResult = listen(ListenSocket, SOMAXCONN);
    if (iResult == SOCKET_ERROR)
    {
        printf("Socket listen failed: %d\n", WSAGetLastError());
        closesocket(ListenSocket);
        WSACleanup();
        return 1;
    }

    printf("HTTP server listening at http://localhost:%d/\n", port);

    for (;;)
    {
        ClientSocket = accept(ListenSocket, NULL, NULL);
        if (ClientSocket == INVALID_SOCKET)
        {
            printf("Could not accept connection: %d\n", WSAGetLastError());
            break;
        }

        handle_client(ClientSocket, port);
        shutdown(ClientSocket, SD_SEND);
        closesocket(ClientSocket);
        ClientSocket = INVALID_SOCKET;
    }

    closesocket(ListenSocket);
    WSACleanup();
    return 0;
}

static void clear_stdin(void){
    int ch;
    while ((ch = getchar()) != '\n' && ch != EOF) {}
}

static int send_all(SOCKET sock, const char *data, int len){
    int total = 0;
    while (total < len)
    {
        int sent = send(sock, data + total, len - total, 0);
        if (sent == SOCKET_ERROR)
        {
            return SOCKET_ERROR;
        }
        total += sent;
    }
    return total;
}

static void send_http_response(SOCKET client, const char *status, const char *content_type, const char *body)
{
    char header[512];
    int body_len = (int)strlen(body);

    int header_len = snprintf(
        header,
        sizeof(header),
        "HTTP/1.1 %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n"
        "\r\n",
        status,
        content_type,
        body_len
    );

    if (header_len > 0 && header_len < (int)sizeof(header))
    {
        send_all(client, header, header_len);
        send_all(client, body, body_len);
    }
}

static void handle_client(SOCKET client, int port)
{
    char buf[BUF_LEN];
    int used = 0;

    /* Read until end of HTTP headers (\r\n\r\n) or buffer fills */
    while (used < BUF_LEN - 1)
    {
        int n = recv(client, buf + used, BUF_LEN - 1 - used, 0);
        if (n <= 0)
        {
            break;
        }
        used += n;
        buf[used] = '\0';

        if (strstr(buf, "\r\n\r\n") != NULL)
        {
            break;
        }
    }

    if (used <= 0)
    {
        return;
    }

    char method[16] = {0};
    char path[256] = {0};
    char version[16] = {0};

    if (sscanf(buf, "%15s %255s %15s", method, path, version) != 3)
    {
        send_http_response(client, "400 Bad Request", "text/plain; charset=utf-8", "Bad Request\n");
        return;
    }

    printf("%s %s (%s)\n", method, path, version);

    if (strcmp(method, "GET") != 0 && strcmp(method, "HEAD") != 0)
    {
        send_http_response(client, "405 Method Not Allowed", "text/plain; charset=utf-8", "Method Not Allowed\n");
        return;
    }

    if (strcmp(path, "/") == 0)
    {
        char html[512];
        snprintf(
            html,
            sizeof(html),
            "<!DOCTYPE html><html><body><h1>C HTTP Server</h1><p>Running on port %d</p></body></html>",
            port
        );
        send_http_response(client, "200 OK", "text/html; charset=utf-8", html);
    }
    else
    {
        send_http_response(
            client,
            "404 Not Found",
            "text/html; charset=utf-8",
            "<!DOCTYPE html><html><body><h1>404 you're lost bro</h1></body></html>"
        );
    }
}