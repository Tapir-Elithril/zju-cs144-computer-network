//编写客户端的 main，处理菜单、输入和命令分发
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <thread>
#include <mutex>
#include <cerrno>
#include <iostream>
#include "func.h"

using namespace std;

int main(){
    Client client;
    cout << "[SYS] Nice to meet you, dear client! (^_~)" << endl;
    cout << "[SYS] Welcome to use my communication service." << endl;
    cout << "[SYS] Please choose one from the following services:" << endl;
    cout << "[HELP]" << endl;
    cout << "connect  Try to connect to the server." << endl;
    cout << "time     Get the server time." << endl;
    cout << "name     Get the server host name." << endl;
    cout << "list     List connected clients." << endl;
    cout << "message  Send a message to another client." << endl;
    cout << "disconnect  Disconnect from the server." << endl;
    cout << "exit     Exit from this communication." << endl;
    while(true){
        cout << "[CLI] Your command: ";
        string cmd;
        cin >> cmd;
        switch(ParseCommand(cmd)){
            case Command::Connect: {
                cout << "[CONNECT]" << endl;
                cout << "[SYS] Please enter the IP address and port you want to connect to." << endl;
                cout << "[CLI] IP address: ";
                string ip;
                cin >> ip;
                int port;
                cout << "[CLI] Port number: ";
                cin >> port;
                cout << "[SYS] Connecting ..." << endl;
                if(!client.ServerConnect(ip, port)){
                    cout << "[SYS] Connection failed." << endl;
                    break;
                }
                cout << "[SYS] Connection successful." << endl;
                cout << "[SYS] Your client ID is " << client.GetId() << endl;
                break;
            }
            case Command::Time: {
                cout << "[TIME 100]" << endl;
                int count = 0;
                string time;
                while(count < 100){
                    count ++;
                    if(!client.GetTime(time)){
                    cout << "[SYS] Get time failed." << endl;
                    break;  
                    }
                    cout << "[SYS][count = " << count << "] Current Time is: " << time << endl;
                }
                // cout << "[TIME]" << endl;
                // string time;
                // if(!client.GetTime(time)){
                //     cout << "[SYS] Get time failed." << endl;
                //     break;
                // }
                // cout << "[SYS] Request Sending Success" << endl;
                // cout << "[SYS] Current Time is: " << time << endl;
                break;
            }
            case Command::Name: {
                cout << "[NAME]" << endl;
                string name;
                if(!client.GetName(name)){
                    cout << "[SYS] Get name failed." << endl;
                    break;
                }
                cout << "[SYS] Request Sending Success" << endl;
                cout << "[SYS] Server Name is: " << name << endl;
                break;
            }
            case Command::List: {
                cout << "[LIST]" << endl;
                string list;
                if(!client.ClientList(list)){
                    cout << "[SYS] Get list failed." << endl;
                    break;
                }
                cout << "[SYS] Request Sending Success" << endl;
                cout << "[SYS] Client List: " << endl << list; 
                break;
            }
            case Command::Message: {
                cout << "[MESSAGE]" << endl;
                string target;
                string msg;
                cout << "[SYS] Please Enter Other Clients' ID and the Message (only one line) " << endl;
                cout << "[CLI] Client ID:" ;
                cin >> target;
                cout << "[CLI] Message: " ;
                cin.ignore();
                getline(cin, msg);
                if(!client.SendMessage(target + "$" + msg)){
                    cout << endl << "[SYS] Message send failed." << endl;
                    break;
                }
                cout << "[SYS] Message Sending Success" << endl;
                break;    
            }
            case Command::Disconnect: {
                cout << "[DISCONNECT]" << endl;
                if(!client.ServerDisconnect()){
                    cout << "[SYS] Disconnect failed." << endl;
                    break;
                }
                cout << "[SYS] Disconnection Success" << endl; 
                break;
            }
            case Command::Exit: {
                if(!client.ExitComm()){
                    cout << "[SYS] Exit error" << endl;
                    break;
                }
                cout << "[SYS] Bye~" << endl;
                return 0;
            }
            case Command::Invalid:
            default:{
                cout << "[SYS] Invalid command." << endl;
                break;
            }
        }
    }
    return 0;
}