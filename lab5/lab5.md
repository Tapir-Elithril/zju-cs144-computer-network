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
    报告日期: 2026年 12月 8日
  </font>
</center> 

<div STYLE="page-break-after: always;"></div>

# Lab5 综合实验：完整的 TCP 实现

> 杨亿酬 人工智能（图灵班） 3230105697

## 实验目的

- 学习掌握TCP的工作原理
- 学习掌握TCP connection的相关知识
- 学习掌握协议栈结构

## 实验内容

- 将TCPSender和TCPReceiver结合，实现一个TCP终端，同时收发数据。
- 实现TCP connection的状态管理，如连接和断开连接等。
- 整合网络接口、IP路由以及TCP并实现端到端的通信。


## 主要仪器设备

- 联网的PC机
- Linux虚拟机

## 操作方法与实验步骤

### 发送部分
发送的核心逻辑封装在`segment_move()`、`segment_move_all()`（分别用于转发一个或全部报文） 以及各个触发发送的函数中。整个发送流程是：

1. 生成报文：由 `_sender.fill_window()` 生成 TCP 段（包含 seq、SYN/FIN、payload），并压入 `_sender` 的待发队列。
2. 搬运与补全：`segment_move_all()` 循环取出待发段，在 `segment_move()` 中检查 `_receiver.ackno()` 是否存在（存在则加上 ACK 标志和确认号），并填入当前接收窗口大小（截断至 16 位上限）。
3. 交付外部：最终将补全后的段压入 TCPConnection 的 `_segments_out()` 队列，等待外部网络发送。
### 接收部分
接收的核心逻辑在 `segment_received()` 中：

1. 基本过滤与计时：若（!active()）直接忽略；否则清零接收计时。若报文带 RST，直接将两条流置为 error 状态并终止连接。
2. 交由 Receiver 处理：将段交给 `_receiver.segment_received(seg)` 处理入站数据、重组和更新 ackno。
3. 被动建连：若发现 receiver 刚进入 SYN_RECV 且 sender 还是 CLOSED，调用 `connect()` 协调发送 SYN+ACK 并返回。
4. 处理 ACK 与回复 ACK：若报文带 ACK，则交由 `_sender.ack_received()` 处理；若报文占用序列号空间（need_send_ack 为真），先 fill_window，没数据可搭时才生成空段，最后统一搬运发送。
5. 状态机判断：若双向 FIN 均完成则根据 linger 规则决定是否立即关闭；如果是 keep-alive 探测（无数据且 seqno == ackno - 1），则发送空 ACK 回复。

<div STYLE="page-break-after: always;"></div>

### 时间检测

时间检测的核心逻辑在 `tick()` 中（由外部定时器周期性调用）：

1. 累加与推进：累加全局的 _time_since_last_segment_received 计时，并把时间增量交给 `_sender.tick()` 去推进重传计时器。
2. 超时放弃：若连续重传次数超过阈值（MAX_RETX_ATTEMPTS），标记两条流错误，发送 RST，终止连接并返回。
3. 发送与关闭判定：`segment_move_all()` 搬运因超时重传产生的段。然后进行正常关闭检测：只有当“入站已收齐 FIN、出站已发 FIN、且无在途未确认数据”时，再根据 _linger_after_streams_finish 和 10 * rt_timeout 规则来决定是否真正关闭连接（_is_active = false）。

## <span id='result'> 实验结果与分析 </span>

- 实现TCPConnection的关键代码截图

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab5/img/image.png" width="80%">  

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab5/img/image-1.png" width="80%">  

- 运行make check命令的运行结果截图

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab5/img/image-2.png" width="80%">  

- 重新编写webget.cc的代码截图

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab5/img/image-3.png" width="80%">  

- 重新测试webget的测试结果展示

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab5/img/image-4.png" width="80%">  


<div STYLE="page-break-after: always;"></div>

- 最终测试中服务器和客户端的运行（连接、数据传输和结束）截图

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab5/img/image-6.png" width="80%">  

### 思考题

- ACK标志的目的是什么？ackno是经常存在的吗？

ACK标志用于确认收到，并通过ackno传递期望收到的下一个序列号，用于确认与重传。  
ackno是经常存在的，自连接建立后每个报文都会携带ACK，ackno  

- 请描述TCPConnection的代码中是如何整合TCPReceiver和TCPSender的。

TCPConnection一方面将TCPSender队列中的报文添加Receiver的信息转发出去，另一方面将TCPReceiver收到的ackno和window_size传回Sender控制发送。  
通过状态机触发Sender发送建联报文，关闭连接报文，通过Receiver收到的ackno触发重传等  

- 在最终测试中服务器和客户端能互连吗？如果不能，你分析是什么原因？

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab5/img/image-5.png" width="80%">  

不能，`./apps/webget cs144.keithw.org /hello`正确实现了三次握手四次挥手，但client持续发出SYN却没有被server接收  
使用python编写的UDP转发脚本即可。  

- 在关闭连接的时候是否两端都能正常关闭？如果不能，你分析是什么原因？

可以正常关闭。  

## 讨论、心得

Python 脚本在本地充当了一个UDP 虚拟交换机（中转站），用来替代官方在 Mac 系统下会丢包的服务器。它先通过接收两端的“空包”来动态记录 Server 和 Client 的实际 IP 与端口，之后一旦收到任意一方的非空真实数据，就通过本地回环（127.0.0.1）原样转发给另一方；配合修改 hosts 文件将官方域名劫持到本地，绕过外网干扰。