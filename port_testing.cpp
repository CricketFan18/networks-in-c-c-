#include <iostream>
#include <cstdio>
#include <cstring>
#include <netdb.h>
#include <arpa/inet.h>
#include <netinet/in.h>
using namespace std;


int main() {
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    // AI_PASSIVE FOR 0.0.0.0

    addrinfo* res = nullptr;
    int rv = getaddrinfo(nullptr, "5000", &hints, &res);
    if (rv != 0) {
        cerr << "getaddrinfo: " << gai_strerror(rv) << "\n";
        return 2;
    }

    char ipstr[INET_ADDRSTRLEN];

    for (addrinfo* p = res; p; p = p->ai_next) {
        auto* ipv4 = (sockaddr_in*)p->ai_addr;
        void* addr = &(ipv4->sin_addr);
        unsigned short port = ntohs(ipv4->sin_port);
        inet_ntop(AF_INET, addr, ipstr, sizeof(ipstr));
        printf("IPv4 - %s:%hu\n", ipstr, port);
    }

    freeaddrinfo(res);
    return 0;
}
