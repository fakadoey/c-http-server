#include <stdio.h>
#include <winsock2.h>
#include <ws2tcpip.h>

#define DEFAULT_PORT 3000
#define BUF_LEN 512

struct addrinfo *result = NULL, *ptr = NULL, hints;
WSADATA wsaData;
SOCKET ListenSocket = INVALID_SOCKET;
SOCKET ClientSocket = INVALID_SOCKET;

int main()
{
    int port = DEFAULT_PORT;
    int iResult;

    int wsaErr = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (wsaErr != 0)
    {
        printf("WSAStartup failed: %d\n", wsaErr);
        return 1;
    }

    printf("Please provide a port: ");
    scanf("%d", &port);

    if (port <= 0 || port > 65535)
    {
        printf("Non-optimal port number. Hosting at port %d. \n", DEFAULT_PORT);
        port = DEFAULT_PORT;
    }

    /*
    / This tells getaddrinfo() what kinda socket address we want back
    / so that it can generate a valid address for our socket() and bind()
    */

    ZeroMemory(&hints, sizeof(hints));
    hints.ai_family = AF_INET; // Basically just letting it know that we want IPV4. If we wanted IPV6 we can do AF_INET6 instead
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    hints.ai_flags = AI_PASSIVE;

    // Format port so it becomes a string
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
        printf("Could not create socket: %d", WSAGetLastError());
        freeaddrinfo(result);
        WSACleanup();
        return 1;
    }

    iResult = bind(ListenSocket, result->ai_addr, (int)result->ai_addrlen);
    if (iResult == SOCKET_ERROR)
    {
        printf("bind failed: %d\n", WSAGetLastError());
        closesocket(ListenSocket);
        freeaddrinfo(result);
        WSACleanup();
        return 1;
    }

    freeaddrinfo(result);
    iResult = listen(ListenSocket, SOMAXCONN);
    if (iResult == SOCKET_ERROR)
    {
          printf("Socket listen failed: %d\n", WSAGetLastError());
          closesocket(ListenSocket);
          WSACleanup();
          return 1;
    }

    printf("Listen on port %d\n", port);

    // Client shit
    ClientSocket = accept(ListenSocket, NULL, NULL);
    if(ClientSocket == INVALID_SOCKET){
        printf("Could not accept connection: %d\n", WSAGetLastError());
         closesocket(ListenSocket);
        WSACleanup();
        return 1;
    }

    printf("Client connected!\n");

    char recvbuf[BUF_LEN];
    int bytesReceived;
    while ((bytesReceived = recv(ClientSocket, recvbuf, BUF_LEN - 1, 0)) > 0)
    {
        recvbuf[bytesReceived] = '\0';
        printf("Received: %s", recvbuf);
        send(ClientSocket, recvbuf, bytesReceived, 0);
    }

    if (bytesReceived == SOCKET_ERROR)
    {
        printf("recv failed: %d\n", WSAGetLastError());
    }

    closesocket(ClientSocket);
    closesocket(ListenSocket);
    WSACleanup();
    
    return 0;
}