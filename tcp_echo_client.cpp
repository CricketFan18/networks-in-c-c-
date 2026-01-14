#include <iostream>
#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include <cstring>
#include <string>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>

static constexpr int MAXDATASIZE = 100;

static bool recv_some(int sockfd, char* buf, int bufcap, int &out_n)
{
    out_n = recv(sockfd, buf, bufcap - 1, 0);
    if (out_n == -1) {
        std::perror("client: recv");
        return false;
    }
    if (out_n == 0) {
        std::cout << "Server closed the connection.\n";
        return false;
    }
    buf[out_n] = '\0';
    return true;
}

int main(int argc, char *argv[])
{
    if (argc != 2) {
        std::cerr << "usage: client [PORT]\n";
        return 1;
    }

    addrinfo hints{}, *res = nullptr;
    hints.ai_family   = AF_INET;       // or AF_UNSPEC if IPv6 too
    hints.ai_socktype = SOCK_STREAM;

    int rv = getaddrinfo("localhost", argv[1], &hints, &res);
    if (rv != 0) {
        std::cerr << "getaddrinfo: " << gai_strerror(rv) << "\n";
        return 2;
    }

    int sockfd = -1;

    for (addrinfo *p = res; p != nullptr; p = p->ai_next)
    {
        sockfd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (sockfd == -1) {
            std::perror("client: socket");
            continue;
        }

        if (connect(sockfd, p->ai_addr, p->ai_addrlen) == -1) {
            std::perror("client: connect");
            close(sockfd);
            sockfd = -1;
            continue;
        }

        break;
    }

    freeaddrinfo(res);

    if (sockfd == -1) {
        std::cerr << "Error: could not connect\n";
        return 3;
    }

    std::cout << "Connected to port: " << argv[1] << "\n";

    // Receive welcome once
    {
        char buf[MAXDATASIZE];
        int n = 0;
        if (!recv_some(sockfd, buf, MAXDATASIZE, n)) {
            close(sockfd);
            return 0;
        }
        std::cout << "Server: " << buf;
    }

    //Echo loop: getline -> send -> recv echo
    while (true)
    {
        std::string line;
        if (!std::getline(std::cin, line)) {
            std::cout << "Input closed.\n";
            break;
        }
        if (line == "exit") {
            std::cout << "Exiting.\n";
            break;
        }

        line.push_back('\n');

        // send all
        int total_sent = 0;
        while (total_sent < (int)line.size())
        {
            int n = send(sockfd, line.data() + total_sent, line.size() - total_sent, 0);
            if (n == -1) {
                std::perror("client: send");
                goto done;
            }
            total_sent += n;
        }

        // recv echo
        {
            char buf[MAXDATASIZE];
            int n = 0;
            if (!recv_some(sockfd, buf, MAXDATASIZE, n)) break;
            std::cout << "Echo: " << buf;
        }
    }

done:
    close(sockfd);
    return 0;
}
