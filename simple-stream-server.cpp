#include <iostream>
#include <cstring>
#include <cerrno>
#include <cstdlib>

#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <netinet/in.h>

#include <sys/wait.h>
#include <signal.h>

static constexpr const char* MYPORT = "5000";
static constexpr int BACKLOG = 10;

static void sigchld_handler(int)
{
    int saved_errno = errno;
    while (waitpid(-1, nullptr, WNOHANG) > 0)
    {
        // reap all dead children
    }
    errno = saved_errno;
}

// get sockaddr, IPv4 or IPv6:
static void* get_in_addr(sockaddr *sa)
{
    if (sa->sa_family == AF_INET)
        return &(((sockaddr_in *)sa)->sin_addr);

    return &(((sockaddr_in6 *)sa)->sin6_addr);
}
static unsigned short get_in_port(sockaddr *sa)
{
    if (sa->sa_family == AF_INET)
        return ((sockaddr_in *)sa)->sin_port;

    return ((sockaddr_in6 *)sa)->sin6_port;
}

int main()
{
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;     // allow IPv4 or IPv6
    hints.ai_socktype = SOCK_STREAM; // TCP
    hints.ai_flags = AI_PASSIVE;     // bind to all local interfaces

    addrinfo *res = nullptr;
    int rv = getaddrinfo(nullptr, MYPORT, &hints, &res);
    if (rv != 0)
    {
        std::cerr << "getaddrinfo: " << gai_strerror(rv) << "\n";
        return 1;
    }

    int sockfd = -1;
    for (addrinfo *p = res; p != nullptr; p = p->ai_next)
    {
        sockfd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (sockfd == -1)
        {
            std::perror("server: socket");
            continue;
        }

        int yes = 1;
        if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) == -1)
        {
            std::perror("server: setsockopt");
            close(sockfd);
            sockfd = -1;
            continue;
        }

        if (bind(sockfd, p->ai_addr, p->ai_addrlen) == -1)
        {
            std::perror("server: bind");
            close(sockfd);
            sockfd = -1;
            continue;
        }
        // success
        break;
    }

    freeaddrinfo(res); // no use of res now

    if (sockfd == -1)
    {
        std::cerr << "Server failed to bind\n";
        return 2;
    }

    if (listen(sockfd, BACKLOG) == -1)
    {
        std::perror("server: listen");
        close(sockfd);
        return 3;
    }

    // Reap zombie children
    struct sigaction sa{};
    sa.sa_handler = sigchld_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    if (sigaction(SIGCHLD, &sa, nullptr) == -1)
    {
        std::perror("server: sigaction");
        close(sockfd);
        return 4;
    }

    std::cout << "server: waiting for connections on port " << MYPORT << "...\n";

    while (true)
    {
        sockaddr_storage their_addr{};
        socklen_t sin_size = sizeof(their_addr);

        int new_fd = accept(sockfd, (sockaddr *)&their_addr, &sin_size);
        if (new_fd == -1)
        {
            std::perror("server: accept");
            continue;
        }

        char ipstr[INET6_ADDRSTRLEN]{};
        unsigned short port = ntohs(get_in_port((sockaddr*)&their_addr));
        inet_ntop(
            their_addr.ss_family,
            get_in_addr((sockaddr *)&their_addr),
            ipstr,
            sizeof(ipstr));

        std::cout << "Got connection from " << ipstr << ":" << port << "\n";

        pid_t pid = fork();
        if (pid == -1) //If process creation fails:         
        {
            std::perror("server: fork"); // Print error
            close(new_fd); // Close the client socket
            continue; // Parent continues accepting others
        }
        if (pid == 0) // Child process, Handle Clients
        {

            close(sockfd); // Close listening socket in child. Child does not accept new connections, Only parent should call accept(), Prevents descriptor leaks
            // Child only needs new_fd.
            const char msg[] = "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: 12\r\n\r\nHello Marvel";
            ssize_t sent = send(new_fd, msg, sizeof(msg) - 1, 0);
            if (sent == -1)
            {
                std::perror("server: send");
            }

            close(new_fd);
            _exit(0); // important in child after fork
        }

        // Parent process, listents for new clients
        close(new_fd);
    }

    // unreachable, but if you ever change loop condition:
    // close(sockfd);
    return 0;
}
