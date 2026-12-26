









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
    报告日期: 2026 年 9 月 25 日
  </font>
</center> 



<div STYLE="page-break-after: always;"></div>



# Lab1 WireShark软件初探和常见网络命令的使用

> 杨亿酬 人工智能（图灵班） 3230105697

## 实验目的和要求

- 初步了解WireShark软件的界面和功能
- 熟悉各类常用网络命令的使用

## 实验内容和原理

- Wireshark是PC上使用最广泛的免费抓包工具，可以分析大多数常见的协议数据包。有Windows版本、Linux版本和Mac版本，可以免费从网上下载  
- 初步掌握网络协议分析软件Wireshark的使用，学会配置过滤器
- 根据要求配置Wireshark，捕获某一类协议的数据包
- 在PC机上熟悉常用网络命令的功能和用法: Ping.exe，Netstat.exe, Telnet.exe, Tracert.exe, Arp.exe, Ipconfig.exe, Net.exe, Route.exe, Nslookup.exe
- 利用WireShark软件捕捉上述部分命令产生的数据包

## 主要仪器设备

- 联网的PC机
- WireShark协议分析软件

## 操作方法与实验步骤

1. 安装网络包捕获软件Wireshark
2. 配置网络包捕获软件，捕获所有类型的数据包
3. 配置网络包捕获软件，只捕获特定类型的包
4. 在Windows命令行方式下，执行适当的命令，完成以下功能(请以管理员身份打开命令行)：
   - 测试到特定地址的联通性、数据包延迟时间
   - 显示本机的网卡物理地址、IP地址 	 	
   - 显示本机的默认网关地址、DNS服务器地址 	 	
   - 显示本机记录的局域网内其它机器IP地址与其物理地址的对照表
   - 显示从本机到达一个特定地址的路由 	 	
   - 显示某一个域名的IP地址
   - 显示已经与本机建立TCP连接的端口、IP地址、连接状态等信息
   - 显示本机的路由表信息，并手工添加一个路由
   - 显示本机的NetBIOS名称	 	
   - 显示局域网内某台机器的共享资源 	 	
   - 使用telnet连接WEB服务器的端口，输入（\<cr\>表示回车）获得该网站的主页内容：
     - GET / HTTP/1.1
     - Host:www.baidu.com

​	5. 利用WireShark实时观察在执行上述命令时，哪些命令会额外产生数据包，并记录这些数据包的种类。

## <span id='result'> 实验结果与分析 </span>

- 运行Wireshark软件，主界面是由哪几个部分构成？各有什么作用？

<img src="img/image.png" width="85%">  

主界面由工具栏、显示过滤器、端口列表、状态栏和信息栏构成  
1.工具栏：顶端工具栏包含开始停止重新捕获、设置、保存导入捕获capture文件、选择包、设置显示等  
2.显示过滤器：输入过滤表达式，筛选符合条件的数据包，例如输入`ip`只筛选ipv4相关包，输入`tcp`只筛选tcp协议包等  
3.端口列表：列出监视到的系统端口，选择端口就可以捕获该端口的数据包流量  
4.状态栏：底部提示当前状态，包括`Ready to load or capture`等  
5.信息栏：右侧会议信息，文档等  

<div STYLE="page-break-after: always;"></div>

- 开始捕获网络数据包，你看到了什么？有哪些协议？  

<img src="img/image-1.png" width="80%">  

数据包列表开始滚动捕获的数据包，每个数据包均包含编号、时间、source & destination、协议、长度和内容信息，左下角显示选中包的具体信息，包含字节数、src & dst 名称，IP协议，传输协议，右下角显示包内容的二进制信息  
协议有：TCP（传输控制协议）、TLSv1.2/3（传输层安全协议）、HTTP（超文本传输协议）、SSL（安全套接层）、DNS（域名系统）、ICMP（互联网控制消息协议）  

- 配置显示过滤器，让界面只显示某一协议类型的数据包。

<img src="img/image-2.png" width="80%">  

在数据包列表上方`Apply a display filter ...` 输入希望显示的协议类型并选择，即可只显示某一协议（图中为DNS）数据包。  

- 配置捕获过滤器，只捕获某类协议的数据包。  

<img src="img/image-3.png" style="width:80%;margin-left:0;">

暂停后在捕获选项，`Capture filter for selected interfaces` 输入希望捕获的协议类型，即可只捕获某一协议（图中为ICMP）数据包。

<img src="img/image-4.png" style="width:80%;margin-left:0;">

- 利用ping, ipconfig, arp, tracert, nslookup, nbtstat, route, netstat, NET SHARE, telnet命令完成在实验步骤4中列举的11个功能。  

以下基于mac操作环境，部分命令可能有变化。  
1.ping:测试连通性  
使用方法：`ping` + 网址  

<img src="img/image-5.png" style="width:80%;margin-left:0;">

2.ipconfig:查看本机物理地址、IP地址、默认网关、DNS服务器地址  
使用方法：mac上无法使用`ipconfig /all`，使用`ifconfig`可以列出所有网卡详细信息，其中`en0`为Wi-fi网卡，`networksetup -getinfo "Wi-Fi"`可以显示IP地址、子网掩码、默认网关，`ifconfig en0 | grep ether`可以获取Wi-Fi的物理地址，`networksetup -getdnsservers "Wi-Fi"`获取DNS服务器地址  

<img src="img/image-6.png" width="80%">  

3.arp:显示最近与本机通信的局域网内其它机器IP地址与其物理地址的对照表  
使用方法：`arp -a`  

![](img/image-7.png)  

`192.168.1.1`：对应IP地址，`14:75:90:f1:bd:84`：物理地址，`on en0`：通过的网卡接口，`ifscope`：接口作用域，`permanent`：静态/永久，`[ethernet]`：链路层类型  

4.tracert:显示本机到特定地址的路由过程  
使用方法（macOS）：`traceroute` + 网址  

<img src="img/image-8.png" width="80%">  

5.nslookup:显示某一域名的IP地址  
使用方法：`nslookup` + 网址

![](img/image-9.png)  

6.nbtstat:显示本机NetBIOS名称表  
使用方法：macOS没有nbtstat对应的命令，在系统设置中可以查看本机wifi的NetBIOS名称  

<img src="img/image-10.png" width="80%">  

7.route  
(1) `route print`:显示本机路由表  
macOS没有`route`命令，使用`netstat -nr`显示完整路由表  

<img src="img/image-11.png" width="80%">  

(2) `route add xxx mask mmm yyy`:手工添加路由，`xxx`表示某个域名/IP地址，`mmm`表示子网掩码，`yyy`表示网关  
macOS格式为`route -n add xxx/m yyy`

<img src="img/image-12.png" width="80%">  

8.netstat:显示已经与本机建立TCP连接的端口、IP地址、连接状态等信息  
使用方法：`netstat -n`  

<img src="img/image-13.png" width="80%">  

9.NET SHARE:显示本机的共享资源  
macOS指令为`sharing -l`  

<img src="img/image-14.png" width="80%">  

10.telnet:连接WEB服务器的端口获得该网站的主页内容  
使用方法：`telnet xxx yy`,`GET / HTTP/1.1`,`HOST:xxx`  
macOS指令为`nc xxx yy`,`GET / HTTP/1.1`,`HOST:xxx`，`<ENTER>`  

<img src="img/image-15.png" width="80%">  

- 观察使用ping命令时在WireShark中出现的数据包并捕获。这是什么协议？

<img src="img/image-16.png" width="80%">  

ping命令使用ICMP协议  

- 观察使用tracert命令时在WireShark中出现的数据包并捕获。这是什么协议？

<img src="img/image-17.png" width="80%">  

traceroute命令使用UDP协议  

- 观察使用nslookup命令时在WireShark中出现的数据包并捕获。这是什么协议？

![](img/image-18.png)  

nslookup命令使用DNS协议  

- 观察使用telnet命令时在WireShark中出现的数据包并捕获。这是什么协议？

<img src="img/image-19.png" width="80%">  

注意到，182.61.200.110是`nslookup www.baidu.com`的结果  
telnet命令使用TCP协议
### 思考题
- WireShark的两种过滤器有什么不同？

1.显示过滤器：对已经捕获的包进行筛选，只显示筛选的协议，隐藏其他协议的数据包，删除过滤后，其他协议的数据包正常显示  
2.捕获过滤器：只捕获（保存）筛选的协议，其他协议的数据包则被忽略丢弃，被丢弃的数据包永久丢失  

- 哪些网络命令会在WireShark中产生数据包，为什么？

ping,tracert,nslookup,nbtstat,NET SHARE,telnet会产生数据包，因为这些命令需要向其他设备获取信息，而ipconfig,arp -a,netstat,route是需要读取或处理本机信息即可  

- ping发送的是什么类型的协议数据包？什么时候会出现ARP消息？ping一个域名和ping一个IP地址出现的数据包有什么不同？

ping发送的是ICMP类型协议数据包，ARP会出现在需要将IP地址转化为物理地址时，除非ping的目标在ARP缓存中存在（必定是同一局域网IP），否则就会触发ARP  
ping域名时一定会触发DNS查询，之后ICMP过程完全相同

## 讨论、心得

macOS和windows执行相关命令真的还是挺不同的  