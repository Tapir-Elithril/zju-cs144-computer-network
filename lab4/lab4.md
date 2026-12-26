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
    报告日期:  2026年 11月 6日
  </font>
</center> 

<div STYLE="page-break-after: always;"></div>

# Lab4 TCP 接收方（Receiver）与发送方（Sender）

> 杨亿酬 人工智能（图灵班） 3230105697 

## 实验目的

- 学习掌握TCP的工作原理
- 学习掌握流重组器的工作原理
- 学习掌握TCP receiver和TCP sender的相关知识


## 实验内容

- 实现流重组器，一个将字节流的字串或小段按照正确顺序来拼接回连续字节流的模块。
- 实现TCPReceiver。
  - 接收TCPsegment；
  - 重新组装字节流；
  - 确定应该发回发送者的信号，以进行数据确认和流量控制。
- 实现TCPSender：
  - 将ByteStream中的数据以TCP报文形式持续发送给接收者；
  - 处理TCPReceiver传入的ackno和window size，以追踪接收者当前的接收状态，以及检测丢包的情况；
  - 若经过一个超时时间仍然没有接收到TCPReceiver发送的ack包，则重传。
  - 发送一个空段


## 主要仪器设备

- 联网的PC机
- Linux虚拟机

<div STYLE="page-break-after: always;"></div>

## 操作方法与实验步骤

### 流重组器和索引处理
#### stream_reassembler
用 `map<起始索引, 字符串>` 维护"乱序缓存"，保证缓存内各片段互不重叠  
逐个读入map项，每个读入片段比对已有片段，裁剪去重，加入`_unassemble_strs`  
再把与 `_next_assembled_idx` 连续的部分写进 `_output`，循环直到长度溢出或eof  
```cpp
// 前裁断
已有片段:   [110 ......... 117)
新片段:            [112 ............... 122)
                   ↑ 重叠部分裁掉
裁剪后:                     [117 ....... 122)
// 后裁断
新片段:     [120 ..................... 136)
后续片段:                    [125 ......... 137)
                             ↑ 截断到这里
裁剪后:     [120 ......... 125)
// 全覆盖裁断
新片段:     [120 ..................... 136)
后续片段:              [125 ... 128)
                       ↑ 完全被盖住 → 删除
```
#### wrapping_integers
##### wrap
将absolute sequo n转化为循环序列号，已知绝对序列号为0对应循环序列号isn，循环序列号相当于绝对序列号mod2^32，因此返回uint32_t(n + isn) 即可 
```cpp
WrappingInt32 wrap(uint64_t n, WrappingInt32 isn) {
    return WrappingInt32{static_cast<uint32_t>(n + isn.raw_value())};
}
```
#### unwrap
循环序列号 n、初始序列号 isn 和参考绝对序列号 checkpoint，计算最接近 checkpoint 的绝对序列号  
例子如下：  
```text
    isn = 0
    absolute seqno:   0        1        2      ...   2^32-1   2^32    2^32+1  ...
    seqno:            0        1        2      ...   2^32-1      0    1       ...
    isn = 1000
    absolute seqno:   0        1        2      ...   2^32-1001   2^32-1000    2^32-999  ...
    seqno:            1000     1001     1002   ...   2^32-1      0            1         ...
```
可知给定循环序列号n，初始序列号isn，有offset = n - isn，对应绝对序列号
$$
absolute\ seqno = offset + k * 2^{32},k\ge 0,k\in\mathbb{Z}
$$
$$
k = round(\frac{absolute\ seqno - offset}{2^{32}})
$$
由于double类型精度只有53位尾数，因此只能使用无符号整数的整除运算，并根据余数调整k，注意k>=0  
```cpp
uint64_t unwrap(WrappingInt32 n, WrappingInt32 isn, uint64_t checkpoint) {
    uint32_t offset = n.raw_value() - isn.raw_value();
    int64_t diff = static_cast<int64_t>(checkpoint) - static_cast<int64_t>(offset);
    // 计算整数k和余数
    int64_t k = diff / (1LL << 32);
    int64_t rem = diff % (1LL << 32);
    // 四舍五入
    if (rem > (1LL << 31)) {
        ++k;
    } else if (rem < -(1LL << 31)) {
        --k;
    }
    if(k == -1) k=0; // k >= 0 
    int64_t absolute_seqno = static_cast<int64_t>(offset) + k * (1LL << 32);
    return static_cast<uint64_t>(absolute_seqno);
}
```

### TCP
#### receiver
##### segment_received
接收报文，更新：  
（1） 首次收到SYN是记录ISN  
（2） 调用`unwarp`计算绝对序列号  
（3） 计算流索引，取出SYN  
（4） 将收到的字符串推入reassembler重组
##### ackno
计算需要返回的确认号：绝对序列号为SYN + 写入字节数，调用wrap转化为32位确认号  
#### sender
##### 新建变量
_ack_absolute_seqno：已确认序列号  
_segments_sent：未确认队列  
_retransmission_cnt/timeout/timer_run：重传计数/重传超时时限/计时器是否启动  
_time_elapsed：tick中增加的时间  
_window_size：receiver给出的窗口大小  
_fin_sent：是否接收到了fin
##### fill_window
发送报文：  
（1） 对首个报文设置SYN  
（2） 设置报文的seqno与payload  
（3） 读到eof则设置FIN  
（4） 启动超时重传计时器  
（5） 将报文推入_segments_out，待上游tcp_connection取走，计算期待ack返回的_next_seqno
##### ack_received
接收receiver返回的ack报文，还原ack，移除待确认段，更新/停止计时器  
##### tick
更新时间，检测到超时则重传最小序列号的未确认报文，重启计时器，重传计数加1，重传超时时限翻倍（二进制指数退避）  
注意零窗口探测用于确认连接，诱使对方回复ACK，不属于重传  
##### send_empty_segment
发送空报文确认receiver存活  
接收对方的ack序号和最新的window_size  

## <span id='result'> 实验结果与分析 </span>

- 运行 ctest -R wrap 命令的测试结果展示

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab4/img/image.png" width="80%">  

- 运行 make check_lab2 命令的测试结果展示

<img src="/Users/tapir-elithril/Desktop/workplace/netlab/lab4/img/image-1.png" width="80%">  

<div STYLE="page-break-after: always;"></div>

### 思考题

- 通过代码，请描述TCPSender是如何发送出一个segment的？

TCP发送一个segment主要涉及填充报文头部、报文内容字节流，推入发送队列等部分，具体步骤为：  
1. 设置第一条报文为SYN  
2. 设置报文头部的序列号，从stream中读出payload填入报文  
3. 如果读到eof，设置FIN  
4. 将完成的segment填入_segments_out队列，供上层TCPConnection取走  
5. FIN发送后停止填充  

- 请用自己的理解描述一下TCPSender超时重传的整个流程。

超时重传机制在`tick()`中实现，在`ack_received()`中更新：
TCPSender发出第一条报文后启动计时器，设置默认超时重传时限（1000ms），将未被确认的报文都存在一个segment_sent队列；  
对receiver返回的累计确认ack，从队列中pop出序列号小于ack的报文，并重启计时器  
若达到超时时限仍没有接收到有效ack，则将序列号最小（第一个没有接收到ack的报文）重新推入segment_out发送队列，采用二进制指数退避，将超时重传时限翻倍并重新计时  
segment_sent()队列中的报文全都被确认（全部pop出，队列为空），停止计时器  

- 请描述一下你为了重传未被确认的段建立的数据结构？为什么？

所有超传未被确认的段都推入了一个_segment_sent队列，采用先进先出的方式，序列号越小的段应先推入队列，收到ack则从小到大依次pop出序列号小于等于ack的段  
重传发生时，取未确认队列的队首段（序列号最小的段），重新推入segment_out，实现按序重传  

- 请思考为什么TCPSender实现中有一个发送空段的方法，能描述一下你是怎么理解的吗？

`send_empty_segment()`实现了一个空段发送供上游TCPConnection调用，在Sender没有数据需要发送时，确认Receiver存活（keep-alive），并诱导对方返回ack序号和window_size  

## 讨论、心得

对类型，边界处理之类的细节还是挺多的