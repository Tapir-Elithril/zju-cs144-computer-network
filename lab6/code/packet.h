#ifndef PACKET_H
#define PACKET_H
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <string>
#include <cerrno>
#include <cstdint>

using namespace std;

// 类型 1 字节，负载长度 2 字节（网络字节序），负载 0~65535 字节
enum PacketType : uint8_t {
    INVALID = 0,
    CONNECT = 1,
    SIGNAL = 2,
    TIME = 3,
    NAME = 4,
    LIST = 5,
    MESSAGE = 6,
    DISCONNECT = 7
};

#pragma pack(push, 1)
struct PacketHeader {
    uint8_t type;      // 1 字节
    uint16_t length;   // 2 字节，网络字节序
};
#pragma pack(pop)

// 循环调用socket::send，直到发送完所有数据
inline bool send_all(int fd, const char* data, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = send(fd, data + sent, len - sent, MSG_NOSIGNAL);
        if (n <= 0) {
            // n == 0 一般不会出现；n < 0 需处理 EINTR
            if (n < 0 && errno == EINTR) continue;
            return false;
        }
        sent += static_cast<size_t>(n);
    }
    return true;
}

inline bool recv_all(int fd, char* data, size_t len) {
    size_t got = 0;
    while (got < len) {
        ssize_t n = recv(fd, data + got, len - got, 0);
        if (n <= 0) {
            // n == 0 表示对端关闭；n < 0 可能是 EINTR
            if (n < 0 && errno == EINTR) continue;
            return false;
        }
        got += static_cast<size_t>(n);
    }
    return true;
}

inline bool SendPacket(int fd, uint8_t type, const string& payload) {
    if (payload.size() > 65535) return false;

    PacketHeader hdr;
    hdr.type = type;
    hdr.length = htons(static_cast<uint16_t>(payload.size()));

    if (!send_all(fd, reinterpret_cast<const char*>(&hdr), sizeof(hdr)))
        return false;

    if (!payload.empty() &&
        !send_all(fd, payload.data(), payload.size()))
        return false;

    return true;
}

inline bool Receive(int fd, uint8_t& type, string& payload) {
    PacketHeader hdr;
    if (!recv_all(fd, reinterpret_cast<char*>(&hdr), sizeof(hdr)))
        return false;

    type = hdr.type;
    uint16_t len = ntohs(hdr.length);

    payload.clear();
    if (len > 0) {
        payload.resize(len);
        if (!recv_all(fd, &payload[0], len))
            return false;
    }
    return true;
}

#endif