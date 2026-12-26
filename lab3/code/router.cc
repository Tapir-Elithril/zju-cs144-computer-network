#include "router.hh"

#include <iostream>

using namespace std;

// Dummy implementation of an IP router

// Given an incoming Internet datagram, the router decides
// (1) which interface to send it out on, and
// (2) what next hop address to send it to.

// For Lab 6, please replace with a real implementation that passes the
// automated checks run by `make check_lab6`.

// You will need to add private members to the class declaration in `router.hh`

template <typename... Targs>
void DUMMY_CODE(Targs &&... /* unused */) {}

//! \param[in] route_prefix The "up-to-32-bit" IPv4 address prefix to match the datagram's destination address against
//! \param[in] prefix_length For this route to be applicable, how many high-order (most-significant) bits of the route_prefix will need to match the corresponding bits of the datagram's destination address?
//! \param[in] next_hop The IP address of the next hop. Will be empty if the network is directly attached to the router (in which case, the next hop address should be the datagram's final destination).
//! \param[in] interface_num The index of the interface to send the datagram out on.
void Router::add_route(const uint32_t route_prefix,
                       const uint8_t prefix_length,
                       const optional<Address> next_hop,
                       const size_t interface_num) {
    cerr << "DEBUG: adding route " << Address::from_ipv4_numeric(route_prefix).ip() << "/" << int(prefix_length)
         << " => " << (next_hop.has_value() ? next_hop->ip() : "(direct)") << " on interface " << interface_num << "\n";

    // 此方法用于添加路由条目。请在 Router 类中添加保存路由表的私有成员，并在此方法中存储 route_prefix、prefix_length、next_hop 和 interface_num。
    RouteEntry route = {route_prefix, prefix_length, next_hop, interface_num};
    _route_table.push_back(route);
}

//! \param[in] dgram The datagram to be routed
void Router::route_one_datagram(InternetDatagram &dgram) {
    // 此方法需要根据“最长前缀匹配”规则，选择适当的输出接口和下一跳来转发数据报。
    // 如果数据报的 ttl 小于或等于 1，则直接丢弃；否则将 ttl 减 1。数据报后续序列化时会重新计算 IPv4 首部校验和。
    // 对于一条路由，如果目的 IP 地址与 route_prefix 的高 prefix_length 位相同，则该路由匹配。在所有匹配项中选择 prefix_length 最大的路由；如果没有匹配项，则丢弃数据报。
    // 如果所选路由的 next_hop 有值，则将其作为下一跳；如果 next_hop 为空，则将数据报的目的 IP 地址作为下一跳。最后，通过 interface_num 指定的接口发送数据报。
    // 1. TTL
    if(dgram.header().ttl <= 1){
        return ;
    }
    dgram.header().ttl --;
    // 2. Longest prefix match
    const RouteEntry* best_route = nullptr;
    uint8_t max_prefix = 0;
    uint32_t dst_ip = dgram.header().dst;
    for(const auto &route: _route_table) { // 遍历路由表，查询最长匹配
        // 根据route.prefix_length设置掩码mask，再与mask后的dst_ip比较
        uint32_t mask = (route.prefix_length == 0) ? 0 : (0xFFFFFFFF << (32 - route.prefix_length));
        if((dst_ip & mask) == (route.route_prefix & mask) && route.prefix_length >= max_prefix) {
            best_route = &route;
            max_prefix = route.prefix_length;
        } 
    }
    // 3. 转发路由
    if(best_route != nullptr) {
        Address next_hop_ip = best_route->next_hop.has_value() ? 
            best_route->next_hop.value() : Address::from_ipv4_numeric(dst_ip);
        _interfaces[best_route->interface_num].send_datagram(dgram, next_hop_ip);
    } else {
        // 没找到匹配的路由，丢包
    }
}

void Router::route() {
    // Go through all the interfaces, and route every incoming datagram to its proper outgoing interface.
    for (auto &interface : _interfaces) {
        auto &queue = interface.datagrams_out();
        while (not queue.empty()) {
            route_one_datagram(queue.front());
            queue.pop();
        }
    }
}
