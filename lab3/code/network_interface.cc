#include "network_interface.hh"

#include "arp_message.hh"
#include "ethernet_frame.hh"

#include <iostream>

// Dummy implementation of a network interface
// Translates from {IP datagram, next hop address} to link-layer frame, and from link-layer frame to IP datagram

// For Lab 5, please replace with a real implementation that passes the
// automated checks run by `make check_lab5`.

// You will need to add private members to the class declaration in `network_interface.hh`

template <typename... Targs>
void DUMMY_CODE(Targs &&... /* unused */) {}

using namespace std;

//! \param[in] ethernet_address Ethernet (what ARP calls "hardware") address of the interface
//! \param[in] ip_address IP (what ARP calls "protocol") address of the interface
NetworkInterface::NetworkInterface(const EthernetAddress &ethernet_address, const Address &ip_address)
    : _ethernet_address(ethernet_address), _ip_address(ip_address), arp_cache(), arp_request_waiting() {
    cerr << "DEBUG: Network interface has Ethernet address " << to_string(_ethernet_address) << " and IP address "
         << ip_address.ip() << "\n";
}

//! \param[in] dgram the IPv4 datagram to be sent
//! \param[in] next_hop the IP address of the interface to send it to (typically a router or default gateway, but may also be another host if directly connected to the same network as the destination)
//! (Note: the Address type can be converted to a uint32_t (raw 32-bit IP address) with the Address::ipv4_numeric() method.)
void NetworkInterface::send_datagram(const InternetDatagram &dgram, const Address &next_hop) {
    // convert IP address of next hop to raw 32-bit representation (used in ARP header)
    const uint32_t next_hop_ip = next_hop.ipv4_numeric();
    // 如果 ARP 缓存表中已有下一跳的以太网地址，则创建一个类型为 EthernetHeader::TYPE_IPv4 的以太网帧，以序列化后的数据报为负载，设置源和目的以太网地址后立即发送。
    // 如果下一跳的以太网地址未知，则缓存数据报。若最近 5 秒内没有为同一个下一跳 IP 地址发送过 ARP 请求，则广播一个 ARP 请求；否则只需等待已有请求的应答。
    auto it = arp_cache.find(next_hop_ip);
    if (it != arp_cache.end()) {  // ARP 缓存表中已有下一跳的以太网地址
        EthernetFrame frame;
        frame.header().type = EthernetHeader::TYPE_IPv4;
        frame.header().src = _ethernet_address;
        frame.header().dst = it->second.ethernet_address;
        frame.payload() = dgram.serialize();
        frames_out().push(frame);  // push 到队列表示立即发送
    } else {  // 下一跳的以太网地址未知
        auto &waiting = arp_request_waiting[next_hop_ip]; // 如果不存在表项，则自动插入
        waiting.arp_request_queue.push(dgram); // 缓存数据报
        // timestamp 为SIZE_MAX表示新表项，等待超过5秒表示超时
        if(waiting.timestamp == SIZE_MAX || _ms_since_start - waiting.timestamp >= 5000) { 
            waiting.timestamp = _ms_since_start; // 新表项，初始化时间戳；超时表项，更新时间戳(重新开始计时5秒)
            // 创建一个 ARP 请求
            ARPMessage arp_request;
            arp_request.opcode = ARPMessage::OPCODE_REQUEST;
            arp_request.sender_ethernet_address = _ethernet_address;
            arp_request.sender_ip_address = _ip_address.ipv4_numeric();
            arp_request.target_ethernet_address = {}; // 目标MAC地址，未知，待后续填充
            arp_request.target_ip_address = next_hop_ip;

            // 广播 ARP 请求
            EthernetFrame arp_request_frame;
            arp_request_frame.header().type = EthernetHeader::TYPE_ARP;
            arp_request_frame.header().src = _ethernet_address;
            arp_request_frame.header().dst = ETHERNET_BROADCAST;
            arp_request_frame.payload() = arp_request.serialize();
            frames_out().push(arp_request_frame);
        }
        // 等待已有的应答
    }
}

//! \param[in] frame the incoming Ethernet frame
optional<InternetDatagram> NetworkInterface::recv_frame(const EthernetFrame &frame) {
    // 首先，检查目标 MAC 地址。如果它既不是本接口的地址，也不是广播地址，则直接丢弃该帧。
    // 如果以太网帧的类型为 IPv4，则调用 parse() 将有效负载解析为 InternetDatagram。若解析成功，即 parse() 返回 ParseResult::NoError，则将结果返回给调用者。
    // 如果入站帧的类型为 ARP，则将负载解析为 ARPMessage。解析成功后，记录发送者的 IP 地址到以太网地址的映射并保留 30 秒，随后发送等待该映射的缓存数据报。
    // 如果收到的是针对本接口 IP 地址的 ARP 请求，则发送适当的 ARP 应答。
    if(frame.header().dst != _ethernet_address && frame.header().dst != ETHERNET_BROADCAST) {
        return {};
    }
    if(frame.header().type == EthernetHeader::TYPE_IPv4) {
        InternetDatagram dgram;
        if(dgram.parse(frame.payload()) == ParseResult::NoError) {
            return dgram;
        }
    } else if(frame.header().type == EthernetHeader::TYPE_ARP) {
        ARPMessage arp_message;
        if(arp_message.parse(frame.payload()) == ParseResult::NoError) {
            // 1. arp_cache
            uint32_t sender_ip = arp_message.sender_ip_address;
            const EthernetAddress sender_mac = arp_message.sender_ethernet_address;
            arp_cache[sender_ip] = {sender_mac , _ms_since_start};
            // 2. 将arp_request_waiting中所有等待对方mac的缓存数据报发送出去
            auto it = arp_request_waiting.find(sender_ip);
            if(it != arp_request_waiting.end()){
                auto &waiting_queue = it->second.arp_request_queue;
                while(!waiting_queue.empty()){
                    InternetDatagram dgram = waiting_queue.front();
                    waiting_queue.pop();
                    EthernetFrame waiting_frame;
                    waiting_frame.header().type = EthernetHeader::TYPE_IPv4;
                    waiting_frame.header().src = _ethernet_address; 
                    waiting_frame.header().dst = sender_mac; // 知道了对方的mac地址
                    waiting_frame.payload() = dgram.serialize();
                    frames_out().push(waiting_frame); 
                }
                arp_request_waiting.erase(it); // 清除表项
            }
            // 3. arp response
            if(arp_message.opcode == ARPMessage::OPCODE_REQUEST && arp_message.target_ip_address == _ip_address.ipv4_numeric()) {
                ARPMessage arp_reply;
                arp_reply.opcode = ARPMessage::OPCODE_REPLY;
                arp_reply.sender_ethernet_address = _ethernet_address;  // 发送自己的mac地址
                arp_reply.sender_ip_address = _ip_address.ipv4_numeric(); 
                arp_reply.target_ethernet_address = sender_mac; 
                arp_reply.target_ip_address = sender_ip;
                EthernetFrame arp_reply_frame;
                arp_reply_frame.header().type = EthernetHeader::TYPE_ARP;
                arp_reply_frame.header().src = _ethernet_address;
                arp_reply_frame.header().dst = sender_mac;
                arp_reply_frame.payload() = arp_reply.serialize();
                frames_out().push(arp_reply_frame);
            }

        }
    }
    return {};
}

//! \param[in] ms_since_last_tick the number of milliseconds since the last call to this method
void NetworkInterface::tick(const size_t ms_since_last_tick) {
    // 周期性更新时间，清理缓存
    _ms_since_start += ms_since_last_tick;
    // 删除 ARP 缓存表中已过期的映射，并根据 ms_since_last_tick 更新其余表项的剩余有效时间。
    for (auto it = arp_cache.begin(); it != arp_cache.end(); ) {
        if (_ms_since_start - it->second.timestamp >= 30000) {
            it = arp_cache.erase(it); // erase 会返回下一个有效的迭代器
        } else {
            ++it; 
        }
    }
    // ARP 请求记录保留 5 秒。删除已过期的记录，使后续的 send_datagram 调用可以再次发送请求，并根据 ms_since_last_tick 更新其余记录的剩余有效时间。
    // for(auto it = arp_request_waiting.begin(); it != arp_request_waiting.end(); ) {
    //     if(_ms_since_start - it->second.timestamp >= 5000) {
    //         arp_request_waiting.erase(it);
    //     } else {
    //         ++ it;
    //     }
    // }
    // ！不需要，会在send_datagram中更新
}
