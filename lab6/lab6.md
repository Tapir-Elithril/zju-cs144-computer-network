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
    报告日期:  2026年 12月 27日
  </font>
</center> 

<div STYLE="page-break-after: always;"></div>

# Lab6 基于 Socket 接口实现自定义协议通信

> 杨亿酬 人工智能（图灵班） 3230105697

## 实验目的

- 学习如何设计网络应用协议
- 掌握Socket编程接口编写基本的网络应用软件

## 实验内容

- 根据自定义的协议规范，使用Socket编程接口编写基本的网络应用软件。

- 掌握C语言形式的Socket编程接口用法，能够正确发送和接收网络数据包

- 开发一个客户端，实现人机交互界面和与服务器的通信

- 开发一个服务端，实现并发处理多个客户端的请求

- 程序界面不做要求，使用命令行或最简单的窗体即可

- 功能要求如下：

  1． 运输层协议采用TCP

  2． 客户端采用交互菜单形式，用户可以选择以下功能：

   a)    连接：请求连接到指定地址和端口的服务端

   b)    断开连接：断开与服务端的连接

   c)    获取时间: 请求服务端给出当前时间

   d)    获取名字：请求服务端给出其机器的名称

   e)    活动连接列表：请求服务端给出当前连接的所有客户端信息（编号、IP地址、端口等）

   f)    发消息：请求服务端把消息转发给对应编号的客户端，该客户端收到后显示在屏幕上

   g)    退出：断开连接并退出客户端程序

  3． 服务端接收到客户端请求后，根据客户端传过来的指令完成特定任务：

   a)    向客户端传送服务端所在机器的当前时间

   b)    向客户端传送服务端所在机器的名称

   c)    向客户端传送当前连接的所有客户端信息

   d)    将某客户端发送过来的内容转发给指定编号的其他客户端

   e)    采用异步多线程编程模式，正确处理多个客户端同时连接，同时发送消息的情况

- 根据上述功能要求，设计一个客户端和服务端之间的应用通信协议

## 主要仪器设备

- 联网的PC机
- Linux虚拟机 `ssh cs144-local`

<div STYLE="page-break-after: always;"></div>

## 操作方法与实验步骤
### 代码结构
```text
.
├── client
│   ├── client.cpp
│   ├── func.cpp
│   └── func.h
├── packet.h
└── server
    ├── server.cpp
    └── server.h
```
### packet
应用层报文使用固定 3 字节首部加可变长度负载。首部中的 `type` 占 1 字节，`length` 占 2 字节并以网络字节序表示负载长度；负载长度范围为 0～65535 字节。
`SendPacket` 检查负载不超过 65535 字节，将长度转换为网络字节序后依次发送首部和负载；`Receive` 读取首部、转换长度，再按长度读出负载。零长度负载表示该请求不携带额外数据。
### client
#### connect
客户端启动后打印命令菜单，输入命令由 `ParseCommand` 转换为相应操作。连接时输入 IPv4 地址和端口；程序创建 TCP socket 并调用 `connect`，随后发送空负载的 `CONNECT` 报文。收到服务端返回的 `CONNECT` 报文后，客户端验证负载为正整数形式的客户端编号，保存连接状态并启动接收线程。服务端监听本机回环地址 `127.0.0.1:5697`。
#### time,name,list&message
连接成功后可以输入 `time`、`name`、`list` 或 `message`。前三种请求均不带负载，客户端分别等待同类型响应：`TIME` 返回格式为 `YYYY-MM-DD HH:MM:SS` 的时间字符串，`NAME` 返回主机名，`LIST` 返回在线客户端信息。列表每行采用 `客户端编号$IPv4地址$端口\n` 的格式。

发送消息时按提示输入目标客户端编号和一行消息，客户端将两者以 `$` 分隔后作为 `MESSAGE` 负载发送。服务端向目标客户端发送 `SIGNAL` 报文，负载为 `发送者编号$消息内容`；发送成功后向发送方返回空负载的 `MESSAGE` 响应。接收线程持续监听服务端数据，收到 `SIGNAL` 后在客户端屏幕上显示消息。

#### disconnect&exit
输入 `disconnect` 会发送空负载的 `DISCONNECT` 请求，客户端随后关闭连接并清理接收线程；服务端结束该客户端的处理线程并从在线列表移除该客户端。输入 `exit` 时，若仍处于连接状态则先断开连接，再退出客户端程序。

### server
#### BuildServer
服务端入口创建监听端口为 5697、最大并发客户端数为 10 的 `Server`。`BuildServer` 创建 TCP socket，设置本地地址复用选项，将 socket 绑定到 `127.0.0.1:5697` 并调用 `listen`。

<div STYLE="page-break-after: always;"></div>

#### HandleRequest
工作线程首先要求客户端发送空负载 `CONNECT` 报文，服务端分配递增编号并以 `CONNECT` 响应返回编号，然后记录该连接的编号、IP 地址和端口。此后工作线程循环接收报文并交由 `HandleRequest` 按类型分发：`TIME`、`NAME` 和 `LIST` 分别由对应处理函数生成同类型响应；`MESSAGE` 解析目标编号并转发 `SIGNAL`；`DISCONNECT` 结束该客户端的处理；未知类型或参数格式错误时返回 `INVALID` 及错误说明。客户端断开或接收失败后，服务端关闭 socket 并移除在线客户端记录。

## <span id='result'> 实验结果与分析 </span>
- 描述请求数据包的格式（画图说明），请求类型的定义
- 描述响应数据包的格式（画图说明），响应类型的定义

请求报文和响应报文共用相同的帧格式：1 字节类型、2 字节网络字节序负载长度和指定长度的负载。
```text
  0                 7 8                              23
 +-------------------+--------------------------------+
 |    type (1 B)     |       length (2 B, network)    |
 +-------------------+--------------------------------+
 |             payload (length bytes)                 |
 +----------------------------------------------------+
```

类型设置位于`packet.h`:`enum PacketType : uint8_t`

请求类型及负载定义如下：

| 请求类型 | payload | 含义 |
| --- | --- | --- |
| `CONNECT` (1) | 空 | 建立应用层连接 |
| `TIME` (3) | 空 | 请求服务器当前时间 |
| `NAME` (4) | 空 | 请求服务器主机名 |
| `LIST` (5) | 空 | 请求当前在线客户端列表 |
| `MESSAGE` (6) | `目标客户端编号$消息内容` | 请求服务端转发消息 |
| `DISCONNECT` (7) | 空 | 请求断开连接 |

响应报文定义如下：

| 响应类型 | payload | 含义 |
| --- | --- | --- |
| `INVALID` (0) | 错误说明字符串 | 请求类型、参数或处理过程出错 |
| `CONNECT` (1) | 十进制客户端编号 | 服务端确认连接并分配编号 |
| `SIGNAL` (2) | `发送者编号$消息内容` | 服务端向目标客户端异步推送消息 |
| `TIME` (3) | `YYYY-MM-DD HH:MM:SS` | 服务器当前本地时间 |
| `NAME` (4) | 主机名字符串 | 服务器所在主机名称 |
| `LIST` (5) | 每行 `编号$IPv4地址$端口\n` | 当前在线客户端列表；无客户端时负载为空 |
| `MESSAGE` (6) | 空 | 服务端确认消息已成功转发 |

除 `CONNECT` 外，服务端在处理 `DISCONNECT` 后关闭该连接，不另发断开响应。

- 客户端初始运行后显示的菜单选项
- 服务器初始运行后显示的界面

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab6/img/image-1.png" width="80%">  

- 客户端选择连接功能时，客户端和服务端显示内容截图  

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab6/img/image.png" width="80%">  
<div STYLE="page-break-after: always;"></div>

- 客户端选择获取时间功能时，客户端和服务端显示内容截图

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab6/img/image-2.png" width="50%">  

- 客户端选择获取名字功能时，客户端和服务端显示内容截图

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab6/img/image-3.png" width="50%">  

- 客户端选择获取客户端列表功能时，客户端和服务端显示内容截图

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab6/img/image-4.png" width="50%">  

<div STYLE="page-break-after: always;"></div>

- 客户端选择发送消息功能时，客户端和服务端显示内容截图
  - 发送消息的客户端
  - 服务器
  - 接收消息的客户端

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab6/img/image-5.png" width="80%">  

- 退出客户端程序。客户端和服务端显示内容截图

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab6/img/image-6.png" width="80%">  

<div STYLE="page-break-after: always;"></div>

- 修改获取时间功能，改为用户选择1次，程序内自动发送100次请求。服务器是否正常处理了100次请求，截取客户端收到的响应（通过程序计数一下是否有100个响应回来）

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab6/img/image-7.png" width="50%">  

- 多个客户端同时连接服务器，同时发送时间请求（程序内自动连续调用100次send），服务器和客户端的运行截图

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab6/img/image-8.png" width="80%">  

<div STYLE="page-break-after: always;"></div>

**思考题**

- 客户端是否需要调用bind操作？它的源端口是如何产生的？每一次调用connect时客户端的端口是否都保持不变？

客户端不需要调用bind操作，它的源端口是操作系统选择的临时源端口。
每次调用connect前都会释放先前的连接，操作系统根据端口占用情况重新分配，通常会改变。

- 假设在服务端调用listen和调用accept之间设了一个调试断点，暂停在此断点时，此时客户端调用connect后是否马上能连接成功？

可以连接成功，操作系统会将完成TCP握手的连接放入等待队列，服务器恢复运行后，accept会取出队列中的连接，完成应用层连接。

- 服务器在同一个端口接收多个客户端的数据，如何能区分数据包是属于哪个客户端的？

利用client_fd,服务器每次accept都会得到专属于连接的socket文件描述符fd，线程从fd接收对应客户端数据。

- 客户端主动断开连接后，当时的TCP连接状态是什么？这个状态保持了多久？（可以使用netstat -an查看）  

客户端主动断开连接先进入FIN_WAIT_1，收到对端对 FIN 的确认后进入FIN_WAIT_2；客户端收到对端 FIN 并确认后进入TIME_WAIT。可观察到的TCP连接状态为`TIME_WAIT`。该状态保持 `2MSL`，通过`netstat -an | grep ':5697'`查看如下：  

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab6/img/image-9.png" width="50%">  

- 客户端断网后异常退出，服务器的TCP连接状态有什么变化吗？服务器该如何检测连接是否继续有效？

客户端断网导致 FIN/RST 无法送达，服务端可能暂时仍显示连接处于 `ESTABLISHED`；且`recv`不能立即知道对端已失联。
服务端可启用keep-alive机制，定期发送探测报文，发送失败、收到 RST 或 TCP 重传超时，即可用于发现连接失效。

## 讨论、心得

工作量好大