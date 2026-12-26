//实现连接、消息收发和断开
#include "func.h"
#include <charconv>

Command ParseCommand(const string& cmd) {
    if (cmd == "connect")    return Command::Connect;
    if (cmd == "time")       return Command::Time;
    if (cmd == "name")       return Command::Name;
    if (cmd == "list")       return Command::List;
    if (cmd == "message")    return Command::Message;
    if (cmd == "disconnect") return Command::Disconnect;
    if (cmd == "exit")       return Command::Exit;
    return Command::Invalid;
}

bool Client::ServerConnect(const string& _ip, int _port){
    lock_guard<mutex> request_lock(request_mutex);
    {
        lock_guard<mutex> lock(state_mutex);
        if(connected) return true;
    }
    StopAndCleanup();

    if(_port <= 0 || _port > 65535) return false;

    // TCP
    sockaddr_in remote{};
    remote.sin_family = AF_INET;
    remote.sin_port = htons(static_cast<uint16_t>(_port));
    int converted = inet_pton(AF_INET, _ip.c_str(), &remote.sin_addr);
    // 只有 converted == 1 时，才使用该地址连接。
    if(converted != 1) {
        cerr << "[CLI] Invalid IPv4 address." << endl;
        return false;
    }

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if(sock == -1) {
        perror("socket");
        return false;
    }

    int tcp_result = connect(sock, reinterpret_cast<const sockaddr*>(&remote), sizeof(remote));
    if(tcp_result == -1){
        perror("connect");
        close(sock);
        return false;
    }
    // END TCP

    // send CONNECT packet
    if(!SendPacket(sock, CONNECT, "")){
        close(sock);
        return false;
    }

    uint8_t type;
    string payload;
    if(!Receive(sock, type, payload)){
        close(sock);
        return false;
    }

    if(type != CONNECT || payload.empty()){ // INVALID
        close(sock);
        return false;
    }

    for(char c : payload){
        if(c < '0' || c > '9') {
            close(sock);
            return false; // not decimal digit
        }
    }

    int id = 0;
    const char* first = payload.data();
    const char* last = first + payload.size();
    auto parsed = from_chars(first, last, id);
    if (parsed.ec != errc{} || parsed.ptr != last || id <= 0) {
        close(sock);
        return false;
    }

    {
        lock_guard<mutex> lock(state_mutex);
        ip = _ip;
        port = static_cast<uint16_t>(_port);
        fd = sock;
        client_id = id;
        connected = true;
    }

    exiting.store(false);
    receiver_running.store(true);
    // 接收线程，进入ReceiverLoop，阻塞在Receive
    recv_thread = thread(&Client::ReceiverLoop, this);
    return true;
}

void Client::ReceiverLoop() {
    while(!exiting.load()) {
        uint8_t type;
        string payload;

        int local_fd;
        {
            lock_guard<mutex> lock(state_mutex);
            local_fd = fd;
        }
        if(local_fd < 0) break;

        if(!Receive(local_fd, type, payload)) {
            RequestCleanup();
            break;
        }

        if (type == SIGNAL) {
            auto pos = payload.find('$');
            if (pos == string::npos || pos == 0) {
                cerr << "[SYS] Received malformed SIGNAL packet." << endl;
                continue;
            }
            string sender = payload.substr(0, pos);
            int sender_id = 0;
            auto parsed = from_chars(sender.data(), sender.data() + sender.size(), sender_id);
            if (parsed.ec != errc{} || parsed.ptr != sender.data() + sender.size() || sender_id <= 0) {
                cerr << "[SYS] Received malformed SIGNAL packet." << endl;
                continue;
            }
            string msg = payload.substr(pos + 1);
            {
                lock_guard<mutex> lock(print_mutex);
                cout << endl << "[Receive Message]" << endl;
                cout << "[SYS] Client " << sender << " Just Sent A Message to you:" << endl << msg << endl;
                cout << "[CLI] Your command:" << endl;
            }
            continue;
        } else if(type == MESSAGE) {
            {
                lock_guard<mutex> lock(recv_mutex);
                responses.push_back({type, payload});
            }
            recv_cv.notify_one();
            continue;
        }

        if(type == DISCONNECT) {
            RequestCleanup();
            break;
        }

        // TIME / NAME / LIST / INVALID 等请求响应
        {
            lock_guard<mutex> lock(recv_mutex);
            responses.push_back({type, payload});
        }
        recv_cv.notify_one();
    }

    receiver_running.store(false);
    recv_cv.notify_all();
}

void Client::RequestCleanup() {
    // 接收线程发现对端关闭/出错：置标志并 shutdown
    exiting.store(true);

    int local_fd = -1;
    {
        lock_guard<mutex> lock(state_mutex);
        local_fd = fd;
        connected = false;
    }
    if (local_fd >= 0) {
        shutdown(local_fd, SHUT_RDWR);
    }
    recv_cv.notify_all();
}

void Client::StopAndCleanup() {
    exiting.store(true);

    int local_fd = -1;
    {
        lock_guard<mutex> lock(state_mutex);
        local_fd = fd;
    }
    if (local_fd >= 0) {
        shutdown(local_fd, SHUT_RDWR);   // 唤醒接收线程的 recv
    }
    recv_cv.notify_all();

    // 不要持有 state_mutex/recv_mutex 去 join
    if (recv_thread.joinable() &&
        recv_thread.get_id() != this_thread::get_id()) {
        recv_thread.join();
    }

    {
        lock_guard<mutex> lock(state_mutex);
        if (fd >= 0) {
            close(fd);
            fd = -1;
        }
        connected = false;
        client_id = -1;
        ip.clear();
        port = 0;
    }

    {
        lock_guard<mutex> lock(recv_mutex);
        responses.clear();
    }

    receiver_running.store(false);
}

bool Client::WaitResponse(uint8_t expect_type, string& out) {
    unique_lock<mutex> lock(recv_mutex);

    recv_cv.wait(lock, [&] {
        return exiting.load() || !responses.empty() || !receiver_running.load();
    });

    if(responses.empty()) return false;

    Response r = responses.front();
    responses.pop_front();

    if(r.type != expect_type) {
        // 例如服务端回 INVALID，或连接已断
        return false;
    }

    out = r.payload;
    return true;
}

bool Client::GetTime(string& out){
    lock_guard<mutex> request_lock(request_mutex);
    int local_fd;
    {
        lock_guard<mutex> lock(state_mutex);
        if(!connected) return false;
        local_fd = fd;
    }
    {
        lock_guard<mutex> lock(send_mutex);
        if(!SendPacket(local_fd, TIME, "")) return false;
    }
    if(!WaitResponse(TIME, out)){
        return false;
    }
    return !out.empty();
}

bool Client::GetName(string& out){
    lock_guard<mutex> request_lock(request_mutex);
    int local_fd;
    {
        lock_guard<mutex> lock(state_mutex);
        if(!connected) return false;
        local_fd = fd;
    }
    {
        lock_guard<mutex> lock(send_mutex);
        if(!SendPacket(local_fd, NAME, "")) return false;
    }
    if(!WaitResponse(NAME, out)){
        return false;
    }
    return !out.empty();
}

bool Client::ClientList(string& out){
    lock_guard<mutex> request_lock(request_mutex);
    int local_fd;
    {
        lock_guard<mutex> lock(state_mutex);
        if(!connected) return false;
        local_fd = fd;
    }
    {
        lock_guard<mutex> lock(send_mutex);
        if(!SendPacket(local_fd, LIST, "")) return false;
    }
    // LIST 允许空负载（没有在线客户端）
    return WaitResponse(LIST, out);
}

bool Client::ServerDisconnect(){
    lock_guard<mutex> request_lock(request_mutex);
    int local_fd;
    {
        lock_guard<mutex> lock(state_mutex);
        if(!connected) return false;
        local_fd = fd;
    }

    {
        lock_guard<mutex> lock(send_mutex);
        if(!SendPacket(local_fd, DISCONNECT, "")){
            StopAndCleanup();
            return false;
        }
    }

    StopAndCleanup();
    return true;
}

bool Client::ExitComm(){
    bool was_connected;
    {
        lock_guard<mutex> lock(state_mutex);
        was_connected = connected;
    }

    if(was_connected){
        ServerDisconnect();
    } else {
        StopAndCleanup();
    }
    return true;
}

bool Client::SendMessage(const string& target_and_msg){
    lock_guard<mutex> request_lock(request_mutex);
    int local_fd;
    {
        lock_guard<mutex> lock(state_mutex);
        if(!connected) return false;
        local_fd = fd;
    }
    {
        lock_guard<mutex> lock(send_mutex);
        if(!SendPacket(local_fd, MESSAGE, target_and_msg)) return false;
    }

    // 服务端成功转发后回 MESSAGE 空负载；目标不存在回 INVALID
    string ack;
    return WaitResponse(MESSAGE, ack) && ack.empty();
}

Client::~Client(){
    StopAndCleanup();
}

void Client::CloseFd() {
    lock_guard<mutex> lock(state_mutex);
    if (fd >= 0) {
        close(fd);
        fd = -1;
    }
    connected = false;
    client_id = -1;
}