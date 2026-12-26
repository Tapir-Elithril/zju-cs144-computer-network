#include "tcp_sender.hh"

#include "tcp_config.hh"

#include <random>

#include <iostream>

// Dummy implementation of a TCP sender

// For Lab 3, please replace with a real implementation that passes the
// automated checks run by `make check_lab3`.

template <typename... Targs>
void DUMMY_CODE(Targs &&... /* unused */) {}

using namespace std;

//! \param[in] capacity the capacity of the outgoing byte stream
//! \param[in] retx_timeout the initial amount of time to wait before retransmitting the oldest outstanding segment
//! \param[in] fixed_isn the Initial Sequence Number to use, if set (otherwise uses a random ISN)
TCPSender::TCPSender(const size_t capacity, const uint16_t retx_timeout, const std::optional<WrappingInt32> fixed_isn)
    : _isn(fixed_isn.value_or(WrappingInt32{random_device()()}))
    , _initial_retransmission_timeout{retx_timeout}
    , _stream(capacity)
    , _retransmission_timeout{retx_timeout} {}

uint64_t TCPSender::bytes_in_flight() const { 
    return _next_seqno - _ack_absolute_seqno; 
}
// 返回尚未被 ACK 确认的序列号空间长度；SYN 和 FIN 各计 1。
// SYN 和 FIN 都包含在两个 seqno 中

void TCPSender::fill_window() {
// 尚未收到窗口通告时，远端窗口按 1 处理。
// 尽可能填满发送窗口。可用空间 = max(有效远端窗口 - bytes_in_flight(), 0)；
// 每段 payload 不得超过 TCPConfig::MAX_PAYLOAD_SIZE（1000 字节）。
// 报文段占用的序列号空间还包括 SYN 和 FIN（各占 1）。
// 若远端通告窗口为 0，按本实验要求将有效窗口暂时视为 1。
// 这条规则只用于填充窗口时的计算，不要把远端通告窗口永久改成 1。
// 有待发送数据时，可发送一个探测字节，以促使接收方反馈更新后的窗口。

// 具体思路：
    while(true) {
// 1. 尚未发送 SYN 时，将 SYN 置 1。
        TCPSegment seg;
        if(_next_seqno == 0) 
            seg.header().syn = true;
// 2. 按当前可用窗口和最大 payload 长度读取输入字节流，并设置 seqno 和 payload。
        uint16_t window = _window_size == 0 ? 1 : _window_size;
        int diff = static_cast<int>(window) - static_cast<int>(bytes_in_flight());
        size_t len = std::min({static_cast<size_t>(std::max(diff, 0)), TCPConfig::MAX_PAYLOAD_SIZE, _stream.buffer_size()});
        std::string stream = _stream.read(len);
        seg.header().seqno = wrap(_next_seqno, _isn);
        seg.payload() = Buffer(std::move(stream));
// 3. 取出 payload 后，若 stream_in().eof() 为 true、FIN 尚未发送，
//    且窗口仍有至少 1 个序列号位置，则设置 FIN。
//    eof() 表示输入已结束且待发送数据已全部取出。
        if(stream_in().eof() && !_fin_sent && 
        static_cast<int>(window) - static_cast<int>(bytes_in_flight()) >= static_cast<int>(len) + 1) { // 去掉正在传输的比特，接收方还有窗口(注意当前seg还未传输)
            _fin_sent = true;
            seg.header().fin = true;
        }
// 4. 若报文段没有 SYN、FIN 或 payload，则停止发送。
        if(!seg.header().syn && !seg.header().fin && len == 0)
            break;
// 5. 若本次发送前没有未确认数据，则启动重传计时器；若计时器已运行，不重启。
        if(_segments_sent.empty() && !_retransmission_timer_run) {
            _retransmission_timer_run = true;
            _time_elapsed = 0;
        }
// 6. 将占用序列号空间的报文段保存到未确认队列，并放入 segments_out()；
//    更新 next_seqno。零长度 ACK 不加入未确认队列。(通过send_empty_segment发出）
        _segments_out.push(seg);
        _segments_sent.push(seg);
        _next_seqno += seg.length_in_sequence_space();
        // cout << "len_in_seq = " << seg.length_in_sequence_space() << " , next_sequo = "<< _next_seqno << endl;
// 7. FIN 发送后停止继续填充窗口。
        if(_fin_sent) break;
    }
}

//! \param ackno The remote receiver's ackno (acknowledgment number)
//! \param window_size The remote receiver's advertised window size
void TCPSender::ack_received(const WrappingInt32 ackno, const uint16_t window_size) { 
// 使用 unwrap(ackno, isn, next_seqno_absolute()) 还原 ACK；
    uint64_t ack = unwrap(ackno, _isn, _next_seqno);
    _window_size = window_size;
// 若其大于 next_seqno_absolute()，忽略该 ACK 并返回。
    if(ack > _next_seqno || ack <= _ack_absolute_seqno)
        return ;
    _ack_absolute_seqno = ack;
// 移除已被完整确认的报文段，并更新有效 ACK 携带的远端窗口。
    while(!_segments_sent.empty()) {
        const TCPSegment &seg = _segments_sent.front();
        if(ack >= unwrap(seg.header().seqno, _isn, _next_seqno) + seg.length_in_sequence_space()) 
            _segments_sent.pop();
        else 
            break;
    }
// 只有 ACK 前进并确认了新的序列号空间时，才清零连续重传次数并恢复初始 RTO；
    _retransmission_cnt = 0;
    _retransmission_timeout = _initial_retransmission_timeout;
// 若仍有未确认数据，则重启计时器，否则停止计时器。最后调用 fill_window()。
    if(!_segments_sent.empty()) _retransmission_timer_run = true;
    else _retransmission_timer_run = false;
    _time_elapsed = 0;
    fill_window();
}


//! \param[in] ms_since_last_tick the number of milliseconds since the last call to this method
void TCPSender::tick(const size_t ms_since_last_tick) { 
// tick 使用传入的时间增量推进重传计时器，不调用系统时钟。
    if(!_retransmission_timer_run) return ;
    _time_elapsed += ms_since_last_tick;
// 若计时器超时且有未确认数据，重传序列号最小的未确认报文段，并重启计时器。
    if(_time_elapsed >= _retransmission_timeout) {
        if(!_segments_sent.empty()){ // 计时器启动时，sent队列一定不空
            // cout << "Retransmit" << endl;
            _segments_out.push(_segments_sent.front()); // 重新放进待发队列，TCPConnection取走再发一次
            _time_elapsed = 0;
// 若当前通告窗口非零，则将连续重传次数加 1 并将 RTO 加倍；窗口为零时两者均不变。
            if(_segments_sent.front().header().syn || _window_size != 0) { // 发送 SYN，还没有收到 ACK（此时 window_size = 0)，也要重传 SYN
                _retransmission_cnt += 1;
                _retransmission_timeout *= 2;
            }
            // _window_size == 0时为零窗口探测，诱使对方回复ACK，不属于重传
        }
        else { // something wrong, set timer_run false
            _retransmission_timer_run = false;
            _time_elapsed = 0;
        }
    }
}

unsigned int TCPSender::consecutive_retransmissions() const { return _retransmission_cnt; }
// 返回当前连续重传次数。

// 供 TCPConnection 调用的 keep-alive segment
// Sender 没有信息要发送，用空 segment 确认 Receiver 存活
void TCPSender::send_empty_segment() {
// 生成一个 payload 长度为零、SYN 和 FIN 均未设置的 TCPSegment，
    TCPSegment seg;
// seqno 设为当前 next_seqno 后放入 segments_out()；该段不占序列号空间，
    seg.header().seqno = wrap(_next_seqno, _isn);
    // syn = false, fin = false, payload = {} (default)
    segments_out().push(seg);
// 也不加入未确认队列。
}
