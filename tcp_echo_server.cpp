#include <iostream>
#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include <cstring>
#include <string>
#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <netinet/in.h>

static constexpr const char *MYPORT = "8080";
static constexpr int BACKLOG = 20;
static constexpr int MAXDATASIZE = 100;

static void sigchld_handler(int) noexcept
{
    int saved_errno = errno;
    while (waitpid(-1, nullptr, WNOHANG) > 0) {
        // reap all dead children
    }
    errno = saved_errno;
}

static void install_sigchld()
{
    struct sigaction sa{};
    sa.sa_handler = sigchld_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;

    if (sigaction(SIGCHLD, &sa, nullptr) == -1) {
        std::perror("server: sigaction");
        std::exit(4);
    }
}

static const void *get_in_addr(const sockaddr *addr)
{
    if (addr->sa_family == AF_INET)
        return &reinterpret_cast<const sockaddr_in*>(addr)->sin_addr;
    return &reinterpret_cast<const sockaddr_in6*>(addr)->sin6_addr;
}

static uint16_t get_in_port(const sockaddr *addr)
{
    if (addr->sa_family == AF_INET)
        return reinterpret_cast<const sockaddr_in*>(addr)->sin_port;
    return reinterpret_cast<const sockaddr_in6*>(addr)->sin6_port;
}

static std::string addr_to_string(const sockaddr *addr)
{
    char ipstr[INET6_ADDRSTRLEN] = {};
    const uint16_t port_host = ntohs(get_in_port(addr));

    if (!inet_ntop(addr->sa_family, get_in_addr(addr), ipstr, sizeof(ipstr))) {
        return "<invalid address>";
    }

    if (addr->sa_family == AF_INET6)
        return std::string("[") + ipstr + "]:" + std::to_string(port_host);

    return std::string(ipstr) + ":" + std::to_string(port_host);
}

static int get_listener()
{
    addrinfo hints{};
    hints.ai_family   = AF_UNSPEC;
    hints.ai_flags    = AI_PASSIVE;
    hints.ai_socktype = SOCK_STREAM;

    addrinfo *servinfo = nullptr;
    int rv = getaddrinfo(nullptr, MYPORT, &hints, &servinfo);
    if (rv != 0) {
        std::cerr << "getaddrinfo: " << gai_strerror(rv) << "\n";
        std::exit(1);
    }

    int sockfd = -1;

    for (addrinfo *p = servinfo; p != nullptr; p = p->ai_next)
    {
        sockfd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (sockfd == -1) {
            std::perror("server: socket");
            continue;
        }

        int yes = 1;
        if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) == -1) {
            std::perror("server: setsockopt");
            close(sockfd);
            sockfd = -1;
            continue;
        }

        if (bind(sockfd, p->ai_addr, p->ai_addrlen) == -1) {
            std::perror("server: bind");
            close(sockfd);
            sockfd = -1;
            continue;
        }

        if (listen(sockfd, BACKLOG) == -1) {
            std::perror("server: listen");
            close(sockfd);
            sockfd = -1;
            continue;
        }

        std::cout << "Echo server started on " << addr_to_string(p->ai_addr) << "\n";
        break;
    }

    freeaddrinfo(servinfo);

    if (sockfd == -1) {
        std::cerr << "Server failed to bind/listen\n";
        std::exit(2);
    }

    return sockfd;
}

static int accept_client(int listener, sockaddr_storage &their_addr)
{
    socklen_t sin_size = sizeof(their_addr);
    int client_fd = accept(listener, reinterpret_cast<sockaddr*>(&their_addr), &sin_size);
    if (client_fd == -1) {
        std::perror("server: accept");
        return -1;
    }
    return client_fd;
}

static void handle_client(int client_fd)
{
    const char welcome[] = "Welcome to Echo Server on C++\n";
    if (send(client_fd, welcome, sizeof(welcome) - 1, 0) == -1) {
        std::perror("server: send welcome");
    }
    char buf[MAXDATASIZE];
    while (true)
    {
        const int bytes_recv = recv(client_fd, buf, MAXDATASIZE, 0);
        if (bytes_recv == -1) {
            std::perror("server: recv");
            break;
        }
        if (bytes_recv == 0) {
            break;
        }
        std::cout << "Server got: " << buf;

        // Echo back exactly what we received
        int total_sent = 0;
        while (total_sent < bytes_recv)
        {
            const int n = send(client_fd, buf + total_sent, bytes_recv - total_sent, 0);
            if (n == -1) {
                std::perror("server: send");
                return;
            }
            total_sent += n;
        }
    }
}

int main()
{
    install_sigchld();
    int listener = get_listener();

    while (true)
    {
        sockaddr_storage their_addr{};
        int client_fd = accept_client(listener, their_addr);
        if (client_fd == -1) continue;

        std::cout << "Got connection from " << addr_to_string(reinterpret_cast<sockaddr*>(&their_addr)) << "\n";

        pid_t pid = fork();
        if (pid == -1) {
            std::perror("server: fork");
            close(client_fd);
            continue;
        }

        if (pid == 0) {
            // child
            close(listener);
            handle_client(client_fd);
            close(client_fd);
            _exit(0);
        }

        // parent
        close(client_fd);
    }
}
