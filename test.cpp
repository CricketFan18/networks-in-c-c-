#include <iostream>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
using namespace std;

int main(int argc, char* argv[])
{
    if(argc != 2){
        cerr << "usage: hostname" << endl;
        return 1;
    }
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo *res = nullptr;
    char ipstr[INET6_ADDRSTRLEN];

    int rv = getaddrinfo(argv[1],nullptr,&hints,&res);
    if(rv!=0){
        cerr << "getaddrinfo: " << gai_strerror(rv) << "\n";
        return 2;
    }

    cout << "IP addressed for " << argv[1] << endl;
    for(addrinfo *p = res; p != nullptr; p = p->ai_next)
    {
        void* addr;
        const char* ipver;
        sockaddr_in *ipv4;
        sockaddr_in6 *ipv6;

        if(p->ai_family == AF_INET)
        {
            ipver = "IPv4";
            ipv4 = (sockaddr_in*)p->ai_addr;
            addr = &(ipv4->sin_addr);
        } 
        else if(p->ai_family == AF_INET6)
        {
            ipver = "IPv6";
            ipv6 = (sockaddr_in6*)p->ai_addr;
            addr = &(ipv6->sin6_addr);
        }

        inet_ntop(p->ai_family,addr,ipstr,sizeof(ipstr));
        printf("%s : %s\n",ipver,ipstr);
    }
    freeaddrinfo(res); // free the linked list
    return 0;
}