//编写服务端的 main，处理监听、接入、请求响应及消息转发
#include "server.h"
#include <charconv>
#include <ctime>
#include <iostream>
#include <system_error>

using namespace std;

Server::Server(int port_, int backlog_) : port(port_), backlog(backlog_) {}

Server::~Server(){
    {
        lock_guard<mutex> lock(clients_mutex);
        for(auto& kv : clients) {
            auto& client = *kv.second;
            lock_guard<mutex> send_lock(client.send_mutex);
            if (!client.closed) {
                close(client.fd);
                client.closed = true;
            }
        }
        clients.clear();
    }
    if(listen_fd >= 0) close(listen_fd);
}

bool Server::BuildServer(){
    if (port <= 0 || port > 65535 || backlog <= 0) {
        cerr << "[SRV] Invalid port or backlog." << endl;
        return false;
    }
    // TCP
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = htons(port);  // port 为已校验的监听端口
    local.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if(listen_fd == -1) {
        perror("socket");
        return false;
    }
    // 复用本地地址
    int reuse_addr = 1;
    if (setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &reuse_addr, sizeof(reuse_addr)) == -1) {
        perror("setsockopt");
        close(listen_fd);
        listen_fd = -1;
        return false;
    }
    if(bind(listen_fd, reinterpret_cast<const sockaddr*>(&local), sizeof(local)) == -1) {
        perror("bind");
        close(listen_fd);
        listen_fd = -1;
        return false;
    }
    if(listen(listen_fd, backlog) == -1) {
        perror("listen");
        close(listen_fd);
        listen_fd = -1;
        return false;
    }
    return true;
}

void Server::Run(){
    cout << "[SRV] Server Build Successfully." << endl;
    cout << "[SRV] Waiting for packets." << endl;
    while(true){
        // TCP listening
        sockaddr_in peer{};
        socklen_t peer_len = sizeof(peer);
        // 主线程循环 accept
        int client_fd = accept(listen_fd, reinterpret_cast<sockaddr*>(&peer), &peer_len); 
        if (client_fd == -1) {
            if (errno == EINTR) continue;
            perror("accept");
            return;
        }
        if (active_threads.fetch_add(1) >= backlog) {
            cerr << "[SRV] Too many clients, reject." << endl;
            active_threads--;
            close(client_fd);
            continue;
        }

        try {
            thread([this, client_fd, peer]() {
                WorkerThread(client_fd, peer);
                active_threads--;
            }).detach();
        } catch (const system_error& error) {
            active_threads--;
            close(client_fd);
            cerr << "[SRV] Failed to start client worker: " << error.what() << endl;
        }
    }
}

//! 启动线程，分配id，建立应用层连接
void Server::WorkerThread(int client_fd, sockaddr_in peer){
    int id = ServerConnect(client_fd);
    if(id < 0){
        close(client_fd);
        return;
    }

    char ip_buf[INET_ADDRSTRLEN]{};
    inet_ntop(AF_INET, &peer.sin_addr, ip_buf, sizeof(ip_buf));

    // 注册
    auto info = make_shared<ClientInfo>();
    info->fd = client_fd;
    info->id = id;
    info->ip = ip_buf;
    info->port = ntohs(peer.sin_port);

    {
        lock_guard<mutex> lock(clients_mutex);
        clients[id] = info;
    }

    cout << "[SRV] Client " << id << " connect successfully!" << endl;
    cout << "[SRV] Client ID returned." << endl;

    // 循环接收packet
    while(true){
        uint8_t type;
        string payload;
        if(!Receive(client_fd, type, payload)){
            break;
        }
        if(!HandleRequest(info, type, payload)){
            break;
        }
    }

    RemoveClient(info);
}

//! Receive CONNECT packet and return id
int Server::ServerConnect(int client_fd){
    uint8_t type;
    string payload;

    if(!Receive(client_fd, type, payload)) {
        return -1;
    }

    if(type != CONNECT || !payload.empty()) {
        SendPacket(client_fd, INVALID, "expected CONNECT with empty payload");
        return -1;
    }
    int id;
    {
        lock_guard<mutex> lock(clients_mutex);
        id = next_client_id++;
    }

    if(!SendPacket(client_fd, CONNECT, to_string(id))) {
        return -1;
    }

    return id;
}

void Server::RemoveClient(const shared_ptr<ClientInfo>& client){
    {
        lock_guard<mutex> lock(clients_mutex);
        auto it = clients.find(client->id);
        if (it != clients.end() && it->second == client) {
            clients.erase(it);
        }
    }
    {
        lock_guard<mutex> lock(client->send_mutex);
        if (!client->closed) {
            close(client->fd);
            client->closed = true;
        }
    }
    cout << "[SRV] Client " << client->id << " Disconnect Successfully." << endl;
}

bool Server::SendToClient(const shared_ptr<ClientInfo>& client, uint8_t type, const string& payload) {
    lock_guard<mutex> lock(client->send_mutex);
    return !client->closed && SendPacket(client->fd, type, payload);
}

bool Server::HandleRequest(const shared_ptr<ClientInfo>& client, uint8_t type, const string& payload) {
switch(type){
    case TIME:
        if (!payload.empty()) return SendToClient(client, INVALID, "TIME requires an empty payload");
        cout << "[SRV] Receive a TIME request from client " << client->id << endl;
        return HandleTime(client);

    case NAME:
        if (!payload.empty()) return SendToClient(client, INVALID, "NAME requires an empty payload");
        cout << "[SRV] Receive a NAME request from client " << client->id << endl;
        return HandleName(client);

    case LIST:
        if (!payload.empty()) return SendToClient(client, INVALID, "LIST requires an empty payload");
        cout << "[SRV] Receive a LIST request from client " << client->id << endl;
        return HandleList(client);

    case MESSAGE:
        cout << "[SRV] Receive a MESSAGE request from client " << client->id << endl;
        return HandleMessage(client, payload);

    case DISCONNECT:
        if (!payload.empty()) return SendToClient(client, INVALID, "DISCONNECT requires an empty payload");
        cout << "[SRV] Client " << client->id << " requested disconnect." << endl;
        return false;

    default:
        return SendToClient(client, INVALID, "unknown request");
    }
}

bool Server::HandleTime(const shared_ptr<ClientInfo>& client) {
    time_t now = time(nullptr);
    tm time_info{};
    if (localtime_r(&now, &time_info) == nullptr) {
        return SendToClient(client, INVALID, "time conversion failed");
    }
    char buf[64]{};
    if (strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &time_info) == 0) {
        return SendToClient(client, INVALID, "time formatting failed");
    }
    return SendToClient(client, TIME, buf);
}

bool Server::HandleName(const shared_ptr<ClientInfo>& client) {
    char host[256]{};
    if(gethostname(host, sizeof(host) - 1) == -1) {
        return SendToClient(client, INVALID, "gethostname failed");
    }
    return SendToClient(client, NAME, host);
}

bool Server::HandleList(const shared_ptr<ClientInfo>& client) {
    string out;
    {
        lock_guard<mutex> lock(clients_mutex);
        for(auto& kv : clients) {
            const ClientInfo& c = *kv.second;
            string entry = to_string(c.id) + "$" + c.ip + "$" + to_string(c.port) + "\n";
            if (entry.size() > 65535 - out.size()) {
                return SendToClient(client, INVALID, "client list is too large");
            }
            out += entry;
        }
    }
    return SendToClient(client, LIST, out);
}

bool Server::HandleMessage(const shared_ptr<ClientInfo>& sender, const string& payload) {
    auto pos = payload.find('$');
    if (pos == string::npos || pos == 0) {
        return SendToClient(sender, INVALID, "bad message format");
    }

    int target_id = 0;
    const char* first = payload.data();
    const char* last = first + pos;
    auto parsed = from_chars(first, last, target_id);
    if (parsed.ec != errc{} || parsed.ptr != last || target_id <= 0) {
        return SendToClient(sender, INVALID, "invalid target ID");
    }
    string msg = payload.substr(pos + 1);

    shared_ptr<ClientInfo> target;
    {
        lock_guard<mutex> lock(clients_mutex);
        auto it = clients.find(target_id);
        if(it != clients.end()) {
            target = it->second;
        }
    }

    if (!target) {
        return SendToClient(sender, INVALID, "target not online");
    }

    string forward = to_string(sender->id) + "$" + msg;
    if (forward.size() > 65535) {
        return SendToClient(sender, INVALID, "forwarded message is too large");
    }
    if (!SendToClient(target, SIGNAL, forward)) {
        return SendToClient(sender, INVALID, "forward failed");
    }
    return SendToClient(sender, MESSAGE, "");
}

int main(){
    cout << "[SRV] Server Building" << endl;
    Server server(5697, 10); // port, backend
    if(!server.BuildServer()){
        cerr << "[SRV] Server Build Failed." << endl;
        return 1;
    }

    server.Run();
    return 0;
}