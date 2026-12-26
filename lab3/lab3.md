<center>
  <font face="黑体" size = 100>
    《计算机网络》实验报告
  </font>
</center> 
<center><font face="黑体" size = 4>
    姓名：杨亿酬
  </font>
</center> 
<center><font face="黑体" size = 4>
    学院：计算机科学与技术学院
  </font> 
</center> 
<center><font face="黑体" size = 4>
    系：计算机系
  </font> 
</center> 
<center><font face="黑体" size = 4>
    专业：人工智能（图灵班）
  </font>
</center> 
<center><font face="黑体" size = 4>
    学号：3230105697
  </font>
</center> 
<center><font face="黑体" size = 4>
    指导教师：韩劲松
  </font>
</center> 







<center><font face="黑体" size = 5>
    报告日期:  2026年 10月 23日
  </font>
</center> 


<div STYLE="page-break-after: always;"></div>

# Lab3 网络接口与 IP 路由器

> 杨亿酬 人工智能（图灵班） 3230105697

## 实验目的

- 学习掌握网络接口的工作原理
- 学习掌握ARP地址解析协议相关知识
- 学习掌握IP路由的工作原理

## 实验内容

- 实现network interface，为每个下一跳地址查找（和缓存）以太网地址，即实现地址解析协议ARP。
- 实现简易路由器，对于给定的数据包，确认发送接口以及下一跳的IP地址。

## 主要仪器设备

- 联网的PC机
- Linux虚拟机

## 操作方法与实验步骤
### 网络通信
#### 同局域网
1. 主机A通过查路由表（子网掩码AND运算）：发现目标IP与自身同属一个局域网  
2.1. 主机A查ARP缓存表，如有IP-MAC记录，直接使用  
2.2. 如果没有，则向局域网广播ARP请求包，请求MAC地址  
3. 主机B收到广播，回复A其自身的MAC地址  
4. 主机A打包数据：目标MAC + 目标IP  
5. 通过交换机转发  
#### 跨网络通信
假设主机 A (192.168.1.10) 要访问服务器 C (8.8.8.8)：

1. 主机A查路由表：A 发现 C 的 IP 不在自己网段，必须交给默认网关（路由器）处理。  
2. 找网关的 MAC 地址：A 发现目标不在本地，于是用 ARP 找到路由器（网关，假设 IP 是 192.168.1.1）的 MAC 地址。  
3. 主机A封装发送：  
目标 IP = 8.8.8.8  
目标 MAC = 路由器的 MAC  
4. 路由器转发：路由器收到帧，目标 IP 是 8.8.8.8。路由器查自己的路由表，决定下一步发给下一个路由器。  
5. 最后一跳：目标主机同局域网的路由器通过 ARP 找到服务器 C 的真实 MAC 地址，把数据送进去。

<div STYLE="page-break-after: always;"></div>

### 网络接口
```bash
EthernetFrame
├── EthernetHeader   dst, src, type
└── payload          ← 整份 IPv4 数据报的字节
      IPv4Datagram
      ├── IPv4Header   src, dst, proto, len, ...
      └── payload      ← TCP 段等上层数据
```
#### network_interface.hh
创建`arp_cache`,`arp_request_waiting`两个map，分别用于存储ip到{mac, timestrap}和{request_queue, timestrap}两张表。  
```cpp
    //! Ethernet object(addr + timestamp)
    typedef struct EthernetObject {
        EthernetAddress ethernet_address{};
        size_t timestamp = 0;
    } EthernetObject;
    //! ARP cache mapping IP addresses to Ethernet objects
    std::unordered_map<uint32_t, EthernetObject> arp_cache;
    
    //! Time since start of the program(global time)
    size_t _ms_since_start = 0; 

    typedef struct ARPRequestObject {
        std::queue<InternetDatagram> arp_request_queue{};
        size_t timestamp = SIZE_MAX;
    } ARPRequestObject;
    //! ARP request timestamp mapping IP addresses to ARP request objects
    std::unordered_map<uint32_t, ARPRequestObject> arp_request_waiting;
```
#### send_datagram
`send_datagram()`实现如下流程：  
1. 查找arp缓存表，如有对应表现，直接发送IPv4以太网帧  
2. 否则在`arp_request_queue`中缓存数据报  
3. 如目标表项为新建，或存在超过5秒，创建arp请求并广播发送  
#### recv_frame
`recv_frame()`实现如下流程：  
1. 检查接收帧的mac地址，如果既非本接口又非广播则丢弃    
2. 对IPv4帧，解析并返回  
3. 对arp帧，  
无论是请求还是应答，执行：  
3.1 为arp_cache添加表项  
3.2 发送所有在queue中等待对方mac地址的缓存数据报并清空队列  
如果类型为请求，执行：  
3.3 应答自身的mac地址  

<div STYLE="page-break-after: always;"></div>

#### tick
`tick()`实现：  
1. 周期性更新时间`_ms_since_start`  
2. 删除arp_cache中存在超过30s的条目  
注：ARP请求的5秒管理在`send_datagram()`中进行，超时重发arp请求  

### 简易路由器
#### router.hh
创建路由表的数据结构，为`std::vector<RouteEntry> _route_table{};`，每项包含一个RouteEntry结构体  
#### add_route
用`push_back()`方法向路由表中添加一个表项  
#### route_one_datagram
`route_one_datagram()`实现如下流程：  
1. TTL自减  
2. Longest prefix match，遍历路由表  
2.1 利用`route.prefix_length`创建掩码mask  
2.2 比较掩码后的路由表项和目标ip项，如一致且掩码前缀更长，更新匹配项  
3. 转发路由，如果next_hop是否有值，则设置为下一跳目标；否则直接跳到数据报的ip地址  

<div STYLE="page-break-after: always;"></div>

## <span id='result'> 实验结果与分析 </span>

- 测试ARP协议的运行截图  

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab3/img/image.png" width="80%">  

- 运行make check_lab1命令的测试结果展示  

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab3/img/image-1.png" width="80%">  

<div STYLE="page-break-after: always;"></div>

### 思考题

- 通过代码，请描述network interface是如何发送一个以太网帧的？

1. 查缓存表，如果有对应MAC地址则直接封装推入发送队列  
2. 缓存未命中，则将数据报缓存到waiting queue，对新请求或超时请求发送ARP广播  
3. 收到应答，解析出目标mac地址，将waiting queue中等待的数据报发送出去  

- 虽然在此次实验不需要考虑这种情况，但是当network interface发送一个ARP请求后如果没收到一个应答该怎么解决？请思考。

1. 超时重传：通常会设置一个重传次数上限  
2. 丢弃缓存并报错：如果长时间多次重传都没有收到应答，则认为目标主机异常或不存在，丢弃对应队列中的数据报，并向上层发送错误报告  
3. 覆盖：队列buffer充满时，丢弃最老的数据报，保留新数据报    

- 请描述一下你为了记录路由表所建立的数据结构？为什么？

​	采用了`vector`而非`unordered_map`，是因为最长前缀匹配需要遍历路由表，`unordered_map`只适合快速查找，不适合逐项匹配，实现简单的遍历与逐项匹配`vector`就已经足够。  

## 讨论、心得

时间戳管理有点混乱。  