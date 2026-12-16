// Minimal <netdb.h> for the Windows simulator build: the socket stubs live in
// sys/socket.h, which already defines struct addrinfo and getaddrinfo().
#pragma once
#include <sys/socket.h>
