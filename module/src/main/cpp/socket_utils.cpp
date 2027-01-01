#include <stddef.h>
#include <sys/socket.h>
#include <unistd.h>
#include <string.h>

#include "socket_utils.h"

namespace socket_utils {
    static int send_fds(int sockfd, void *cmsgbuf, size_t bufsz, const int *fds, int cnt) {
        iovec iov = {
                .iov_base = &cnt,
                .iov_len  = sizeof(cnt),
        };
        msghdr msg{};
        msg.msg_iov = &iov;
        msg.msg_iovlen = 1;

        if (cnt) {
            msg.msg_control    = cmsgbuf;
            msg.msg_controllen = bufsz;
            cmsghdr *cmsg    = CMSG_FIRSTHDR(&msg);
            cmsg->cmsg_len   = CMSG_LEN(sizeof(int) * cnt);
            cmsg->cmsg_level = SOL_SOCKET;
            cmsg->cmsg_type  = SCM_RIGHTS;

            memcpy(CMSG_DATA(cmsg), fds, sizeof(int) * cnt);
        }

        return sendmsg(sockfd, &msg, 0);
    }

    int send_fd(int sockfd, int fd) {
        if (fd < 0) {
            return send_fds(sockfd, nullptr, 0, nullptr, 0);
        }
        char cmsgbuf[CMSG_SPACE(sizeof(int))];
        return send_fds(sockfd, cmsgbuf, sizeof(cmsgbuf), &fd, 1);
    }

    static void *recv_fds(int sockfd, char *cmsgbuf, size_t bufsz, int cnt) {
        iovec iov = {
                .iov_base = &cnt,
                .iov_len  = sizeof(cnt),
        };
        msghdr msg{};
        msg.msg_iov = &iov;
        msg.msg_iovlen = 1;
        msg.msg_control = cmsgbuf;
        msg.msg_controllen = bufsz;

        recvmsg(sockfd, &msg, MSG_WAITALL);
        if (msg.msg_controllen != bufsz) {
            return nullptr;
        }

        cmsghdr *cmsg = CMSG_FIRSTHDR(&msg);
        if (cmsg == nullptr) {
            return nullptr;
        }
        if (cmsg->cmsg_len != CMSG_LEN(sizeof(int) * cnt)) {
            return nullptr;
        }
        if (cmsg->cmsg_level != SOL_SOCKET) {
            return nullptr;
        }
        if (cmsg->cmsg_type != SCM_RIGHTS) {
            return nullptr;
        }

        return CMSG_DATA(cmsg);
    }

    int recv_fd(int sockfd) {
        // Peek fd count
        int cnt;
        recv(sockfd, &cnt, sizeof(cnt), MSG_PEEK);
        if (cnt == 0) {
            // Consume data
            recv(sockfd, &cnt, sizeof(cnt), MSG_WAITALL);
            return -1;
        }

        char cmsgbuf[CMSG_SPACE(sizeof(int))];

        void *data = recv_fds(sockfd, cmsgbuf, sizeof(cmsgbuf), 1);
        if (data == nullptr)
            return -1;

        int result;
        memcpy(&result, data, sizeof(int));
        return result;
    }
}
