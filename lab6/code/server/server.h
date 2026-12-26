#ifndef SERVER_H
#define SERVER_H

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <atomic>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <string>
#include <memory>
#include "../packet.h"

using namespace std;

class Server {
    public:
        Server(int port, int backlog = 10);
        ~Server();
    
        Server(const Server&) = delete;
        Server& operator=(const Server&) = delete;
    
        bool BuildServer();   // socket/bind/listen
        void Run();           // while(): accept
    
    private:
        struct ClientInfo {
            int fd;
            int id;
            string ip;
            uint16_t port;
            mutex send_mutex;
            bool closed = false;
        };
    
        int listen_fd = -1;
        int port;
        int backlog;
        int next_client_id = 1;
        atomic<int> active_threads{0};
    
        unordered_map<int, shared_ptr<ClientInfo>> clients; // id -> info
        mutex clients_mutex;
    
        void WorkerThread(int client_fd, sockaddr_in peer);
        int ServerConnect(int client_fd);
        bool HandleRequest(const shared_ptr<ClientInfo>& client, uint8_t type, const string& payload);
        bool SendToClient(const shared_ptr<ClientInfo>& client, uint8_t type, const string& payload);
        bool HandleTime(const shared_ptr<ClientInfo>& client);
        bool HandleName(const shared_ptr<ClientInfo>& client);
        bool HandleList(const shared_ptr<ClientInfo>& client);
        bool HandleMessage(const shared_ptr<ClientInfo>& client, const string& payload);
        void RemoveClient(const shared_ptr<ClientInfo>& client);
    };

#endif