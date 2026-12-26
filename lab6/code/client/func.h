//菜单代码需要调用的函数声明
#include <sys/time.h>
#include <cerrno>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <deque>
#include <atomic>
#include <string>
#include <cstdint>
#include <iostream>

using namespace std;

#include "../packet.h"

enum class Command {
    Connect,
    Time,
    Name,
    List,
    Message,
    Disconnect,
    Exit,
    Invalid
};

Command ParseCommand(const string& cmd);

class Client {
    public:
        Client() = default;
        ~Client();
    
        // copy construct is not allowed
        Client(const Client&) = delete;
        Client& operator=(const Client&) = delete;
    
        bool ServerConnect(const string& ip, int port);
        bool ServerDisconnect();
        bool ExitComm();
        bool GetTime(string& out);
        bool GetName(string& out);
        bool ClientList(string& out);
        bool SendMessage(const string& target_and_msg);
    
        bool IsConnected() const {
            lock_guard<mutex> lock(state_mutex);
            return connected;
        }
        int GetId() const {
            lock_guard<mutex> lock(state_mutex);
            return client_id;
        }
        int GetFd() const {
            lock_guard<mutex> lock(state_mutex);
            return fd;
        }
        bool IsExiting() const { return exiting.load(); }
    
    private:
        bool connected = false;
        int client_id = -1;
        int fd = -1;
    
        string ip;
        uint16_t port = 0;
    
        mutable mutex state_mutex;
        mutex request_mutex;
        mutex send_mutex;
        mutex recv_mutex;
        mutex print_mutex;

        thread recv_thread;
        atomic<bool> receiver_running{false};
        atomic<bool> exiting{false};

        struct Response {
            uint8_t type;
            string payload;
        };
        deque<Response> responses;
        condition_variable recv_cv;
    
        void CloseFd();
        void ReceiverLoop();
        void RequestCleanup();
        void StopAndCleanup();
        bool WaitResponse(uint8_t expect_type, string& out);
    };