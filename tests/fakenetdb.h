#ifndef FAKENETDB_H
#define FAKENETDB_H

// Names resolve by FakeEsp::hosts, never in the network
#include <netdb.h>
#include <sys/socket.h>

int fakeGetAddress(const char *host, const char *service, const addrinfo *hints, addrinfo **address);
void fakeFreeAddress(addrinfo *address);

#define getaddrinfo fakeGetAddress
#define freeaddrinfo fakeFreeAddress

#endif // FAKENETDB_H
