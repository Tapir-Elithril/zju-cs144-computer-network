#include "tcp_connection.hh"

#include <iostream>

// Dummy implementation of a TCP connection

// For Lab 4, please replace with a real implementation that passes the
// automated checks run by `make check`.

template <typename... Targs>
void DUMMY_CODE(Targs &&... /* unused */) {}

using namespace std;

// remaining capacity in bytes for sender
size_t TCPConnection::remaining_outbound_capacity() const { return _sender.stream_in().remaining_capacity(); }

size_t TCPConnection::bytes_in_flight() const { return _sender.bytes_in_flight(); }

size_t TCPConnection::unassembled_bytes() const { return _receiver.unassembled_bytes(); }

size_t TCPConnection::time_since_last_segment_received() const { return _time_since_last_segment_received; }

// TCPConnection 通过以下过程发送 TCPSegment：
// 1. TCPSender 生成报文段，设置 seqno、SYN、FIN 和 payload，并加入待发送队列。
// 2. TCPConnection 取出待发送段；如果 TCPReceiver 已有 ackno，则写入该确认号
//    并设置 ACK 标志。尚无 ackno 时，不应伪造有效 ACK。
// 3. 写入当前接收窗口，窗口值不得超过 TCP 首部 win 字段的 16 位上限。
// 4. 将补充后的段放入 TCPConnection 的 segments_out() 队列，供调用方发送。
//
// connect()、write()、end_input_stream()、接收报文和计时等事件都可能触发发送。

//! move one seg from sender 
void TCPConnection::segment_move(TCPSegment &seg){
    // segment_received, connect, write等功能都有可能触发的公共功能
    // 每次只处理一段(来自_sender.segments.out().front())，循环由外部负责
    // TCPConnection 取出待发送段；如果 TCPReceiver 已有 ackno，则写入该确认号
    //    并设置 ACK 标志。尚无 ackno 时，不应伪造有效 ACK。
    if(_receiver.ackno().has_value()){
        seg.header().ack = true;
        seg.header().ackno = *_receiver.ackno(); // WrappingInt32
    } // else ack flag == false,no valid ack
    // 写入当前接收窗口，窗口值不得超过 TCP 首部 win 字段的 16 位上限。
    seg.header().win = min(static_cast<size_t>(0xFFFF), _receiver.window_size());
    // 将补充后的段放入 TCPConnection 的 segments_out() 队列，供调用方发送。
    _segments_out.push(seg);
}

//! move segments from sender till empty
void TCPConnection::segment_move_all(){
    while(!_sender.segments_out().empty()){ // move from sender to connection
        TCPSegment seg = _sender.segments_out().front();
        _sender.segments_out().pop();
        segment_move(seg);
    }
}

//! generate a segment with rst and send to peer
void TCPConnection::send_rst(){
    TCPSegment seg;
    seg.header().rst = true;
    seg.header().seqno = _sender.next_seqno();
    segment_move(seg);
}

void TCPConnection::segment_received(const TCPSegment &seg) { 
// 本机收到来自外部其他sender发出的包
    bool need_send_ack = seg.length_in_sequence_space();
    // false if no payload,syn or fin
// TCPConnection 通过以下过程接收 TCPSegment：
// 1. 如果连接已经终止，则不再处理新段；否则更新距最近一次接收段的计时。
    if(!active()) return;
    _time_since_last_segment_received = 0;
// 2. 如果设置了 RST 标志，将入站流和出站流都设置为错误状态，并终止连接。
    if(seg.header().rst) {
        _sender.stream_in().set_error();
        _receiver.stream_out().set_error();
        _is_active = false;    
        return; // 直接退出，终止连接  
    }
// 3. 将其他报文段交给 TCPReceiver，处理 seqno、SYN、payload 和 FIN。
    _receiver.segment_received(seg);
    //状态变化(按照个人的情况可进行修改)
    // 如果是 LISTEN 到了 SYN
    if (TCPState::state_summary(_receiver) == TCPReceiverStateSummary::SYN_RECV &&
        TCPState::state_summary(_sender) == TCPSenderStateSummary::CLOSED) {
        // 此时肯定是第一次调用 fill_window，因此会发送 SYN + ACK
        connect();
        return;
    }
// 4. 如果设置了 ACK 标志，将 ackno 和窗口大小交给 TCPSender，并尝试填充发送窗口。
    if(seg.header().ack)
        _sender.ack_received(seg.header().ackno, seg.header().win);
        // include fill_window()
// 5. 本端已有 ackno 时，对占用序列号空间的段发送 ACK。可以将确认信息
//    搭载在待发送数据段中；没有其他段可发时，再生成空 ACK。
    if(need_send_ack){
        if(_sender.segments_out().empty()){
            _sender.send_empty_segment();
        }
            segment_move_all();
    }
    // 判断 TCP 断开连接时是否需要等待
    // CLOSE_WAIT
    if (TCPState::state_summary(_receiver) == TCPReceiverStateSummary::FIN_RECV &&
        TCPState::state_summary(_sender) == TCPSenderStateSummary::SYN_ACKED)
        _linger_after_streams_finish = false;

    // 如果到了准备断开连接的时候。服务器端先断
    // CLOSED
    if (TCPState::state_summary(_receiver) == TCPReceiverStateSummary::FIN_RECV &&
        TCPState::state_summary(_sender) == TCPSenderStateSummary::FIN_ACKED && !_linger_after_streams_finish) {
        _is_active = false;
        return;
    }
// 6. 对 keep-alive 空探测段回复当前 ACK：本端 ackno 已存在、
//    length_in_sequence_space() == 0，且 seg.header().seqno == ackno - 1。
//    序列号比较使用 WrappingInt32 的循环语义。
//
    if(seg.length_in_sequence_space() == 0 && _receiver.ackno().has_value() && seg.header().seqno == _receiver.ackno().value() - 1){
        _sender.send_empty_segment();
        segment_move_all();
    }
// 注意：
// - Keep-alive 不等同于所有序列号不可接受的段。
// - 不要无条件对普通纯 ACK 再发 ACK，也不要对收到的 RST 循环应答。
// - 被动建立连接时，需要协调 Sender 发出 SYN，再补充 Receiver 的 ACK，
//   形成 SYN+ACK。
    //你需要考虑到ACK包、RST包等多种情况
}

bool TCPConnection::active() const { return _is_active; }

size_t TCPConnection::write(const string &data) {
    size_t data_written = _sender.stream_in().write(data);
    _sender.fill_window();
    segment_move_all();
    return data_written;
}

//! \param[in] ms_since_last_tick number of milliseconds since the last call to this method
void TCPConnection::tick(const size_t ms_since_last_tick) {
    // 1. 推进本端接收计时，并将时间增量交给 TCPSender。
    _time_since_last_segment_received += ms_since_last_tick;
    _sender.tick(ms_since_last_tick);
    // 2. 如果 _sender.consecutive_retransmissions() > TCPConfig::MAX_RETX_ATTEMPTS，
    //    将两条流标记为错误，发送 RST 段并终止连接。
    if(_sender.consecutive_retransmissions() > TCPConfig::MAX_RETX_ATTEMPTS) {
        _sender.stream_in().set_error();
        _receiver.stream_out().set_error();
        send_rst();
        _is_active = false;
        return ;
    }
    // 3. 转移 Sender 因超时产生的待发送段，并检查连接是否满足正常关闭条件。
    segment_move_all();
    // 正常关闭：需要同时满足以下三个条件：

    // 入站流已按序接收全部数据和 FIN，即 inbound_stream().input_ended() 为真；不要求应用已读空接收缓冲区。
    // 出站字节流已到达 EOF，且 FIN 已发送。
    // 本端发送的全部序列号空间（包括 FIN）已被确认，没有未确认数据。
    // 满足上述条件后，还需要根据 _linger_after_streams_finish 判断是否等待：
    
    // 该变量初始为 true。若入站流先结束，而 Sender 尚未结束出站流，则将其设为 false。
    // 为 false 时，可以立即关闭连接。
    // 为 true 时，需要满足 time_since_last_segment_received() >= 10 * _cfg.rt_timeout 才能关闭。
    // 每次收到新的入站段都要更新接收计时。在 linger 期间收到重传 FIN 时，应再次回复 ACK，并重新计算等待时间。
    // stream_out指数据来自外部，被接收，入站流
    if(_receiver.stream_out().input_ended() && _sender.stream_in().eof() && _sender.fin_sent() && _sender.bytes_in_flight() == 0) {
        if(!_linger_after_streams_finish || _time_since_last_segment_received >= 10 * _cfg.rt_timeout)
            _is_active = false;
    }
}

void TCPConnection::end_input_stream() {
    _sender.stream_in().end_input();// no more write
    _sender.fill_window();
    segment_move_all();
} 
// fin after _sender.stream_in().eof()

void TCPConnection::connect() {
    _sender.fill_window(); // generate a segment, the first seg will get a SYN
    segment_move_all();
}

TCPConnection::~TCPConnection() {
    try {
        if (active()) {
            cerr << "Warning: Unclean shutdown of TCPConnection\n";

            // Your code here: need to send a RST segment to the peer
            send_rst();
        }
    } catch (const exception &e) {
        std::cerr << "Exception destructing TCP FSM: " << e.what() << std::endl;
    }
}
