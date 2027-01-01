#pragma once

namespace socket_utils {
    int send_fd(int sockfd, int fd);
    int recv_fd(int sockfd);
}
