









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
    报告日期:  2026 年 10 月 2日
  </font>
</center> 



<div STYLE="page-break-after: always;"></div>



# Lab2 Webget 与字节流（ByteStream）

> 杨亿酬 人工智能（图灵班） 3230105697

## 实验目的

- 学习掌握Linux虚拟机的用法
- 学习掌握网页的抓取方法
- 学习掌握ByteStream的相关知识

## 实验内容

- 安装配置Linux虚拟机并在其上完成本次实验。

- 使用应用层程序访问网页。

- 编写小程序webget，通过网络获取web页面。

- 实现字节流ByteStream：

  - 字节流可以从写入端写入，并以相同的顺序，从读取端读取；

  - 字节流是有限的，写者可以终止写入。而读者可以在读取到字节流末尾时，产生EOF标志，不再读取；

  - 写入的字节流可能会很长，必须考虑到字节流大于缓冲区大小的情况。

## 主要仪器设备

- 联网的PC机
- Linux虚拟机

## 操作方法与实验步骤
### 环境配置
Virtual Box 无法正常运行，报错`Cannot run the machine because its platform architecture x86 is not supported on ARM.`  
使用UTM与ARM64镜像  

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab2/img/image.png" width="60%">  

在UTM设置中将网络模式调整为“模拟 VLAN”，手动添加端口转发规则，再通过`ssh -p 2222 cs144@localhost`连接  

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab2/img/image-1.png" width="80%">  

```bash
sudo apt update && sudo apt install git cmake gdb build-essential clang \
clang-tidy clang-format gcc-doc pkg-config glibc-doc tcpdump tshark libpcap-dev
```
安装所需软件包
### 使用网络
使用浏览器访问网页，出现`Hello,CS144!`  
使用telnet获取网页  
```bash
telnet cs144.keithw.org http [Enter] # 通过 HTTP 服务端口与 cs144.keithw.org 建立可靠的字节流连接
GET /hello HTTP/1.1 [Enter] # 指定请求的 URL 路径
Host: cs144.keithw.org [Enter] # 指定请求的主机
Connection: close [Enter] # 告知服务器在响应后关闭连接
[Enter] # 发送一个空行以结束请求头
# [Ctrl] ] close [Enter] # 退出连接
```
得到与浏览器显示内容相同的输出  

### Webget 
使用`cmake -DCMAKE_POLICY_VERSION_MINIMUM=3.5 ..`避免版本过高  
调用`class TCPSocket`接口实现`webget`，包含：  
- socket：创建套接字。  
- connect：向服务器的指定地址和端口发起连接。连接成功后，即可开始传输数据。  
- write/read：通过已经建立的连接向服务器发送数据，或读取服务器返回的数据。  
- read EOF：客户端读取到文件结束标志，表示服务器已经关闭连接或关闭写入方向。  
- close：关闭套接字，终止与服务器的连接  

```cpp
void get_URL(const string &host, const string &path) {
    TCPSocket tcp_socket; // socket
    Address address(host, "http"); // hostname, servicename
    tcp_socket.connect(address); // connect
    // send request to the server according to the HTTP protocol
    // host = "cs144.keithw.org"
    // path = "/hello"
    string request = "GET " + path + " HTTP/1.1\r\n" +
                     "Host: " + host + "\r\n" +
                     "Connection: close\r\n" +
                     "\r\n";
    tcp_socket.write(request); // write
    string response;
    while (tcp_socket.eof() != true) {
        response += tcp_socket.read(); // read
    }
    tcp_socket.close(); // close
    cout << response;
}
```
### 可靠的字节流ByteStream
#### write
```cpp
size_t ByteStream::write(const string &data) {
    if(_error || _input_ended) {
        return 0;
    }
    size_t i = 0;
    for(; i < data.size() && _buffer.size() < _capacity; i++) {
        _buffer += data[i];
        _bytes_written ++;
    }
    return i;
}
```
1. 检查是否error或input_ended  
2. 向buffer写数据直至数据写完或buffer填满  
3. 返回写入的数据量  
#### read
```cpp
string ByteStream::peek_output(const size_t len) const {
    const size_t peek_len = min(len, _buffer.size());
    string peek = _buffer.substr(0, peek_len);
    return peek;
}

void ByteStream::pop_output(const size_t len) { 
    const size_t pop_len = min(len, _buffer.size());
    _buffer.erase(0, pop_len); 
    _bytes_read += pop_len;
}

std::string ByteStream::read(const size_t len) {
    const string read = peek_output(len);
    pop_output(read.size());
    return read;
}
```
1. `peek()`读出buffer的len长数据或所有剩余数据  
2. `pop()`删去buffer的len长数据或所有剩余数据  
3. 返回`peek()`得到的数据  


<div STYLE="page-break-after: always;"></div>

## <span id='result'> 实验结果与分析 </span>
- 抓取网页（通过浏览器和telnet）的运行结果  

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab2/img/image-2.png" width="70%">  

- 使用webget抓取网页运行结果  
- 运行make check_webget的测试结果展示  

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab2/img/image-3.png" width="80%">  


<div STYLE="page-break-after: always;"></div>

- 运行make check_lab0测试结果。  

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab2/img/image-4.png" width="80%">  

### 思考题

- 完成webget程序编写后的测试结果和Fetch a Web page步骤的运行结果一致吗？如果不一致的话你认为问题出在哪里？请描述一下所写的webget程序抓取网页的流程。  

运行结果一致。  
webget的抓取过程是：  
1. 创建TCPSocket  
2. `connect()`连接服务器，地址由hostname和servername构造  
3. 按HTTP协议写请求，并向服务器`write()`  
4. 循环`read()`直到eof  
5. `close()`关闭套接字  

- 请描述ByteStream是如何实现流控制的？  

通过缓冲区_buffer实现流控制，用_bytes_read,_bytes_written维护，write写入时数据先进入缓冲区，如果缓冲区充满则截断，read从缓冲区读取长len或_buffer剩余的数据，并将缓冲区中读出的数据pop出。  

- 当遇到超出capacity范围的数据流的时候，该如何进行处理？如果不限制流的长度会怎么样？  

超出capacity时，只写入缓冲区还能放下的字节，多出来的部分不接收，并返回实际写入的字节数。  
如果不限制流的长度，写得比读得快时，缓冲区会一直增长。内存会被占满，无法实现流量控制。  

## 讨论、心得

不错的实验  