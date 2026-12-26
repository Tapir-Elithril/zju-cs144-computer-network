#include "tcp_receiver.hh"

// Dummy implementation of a TCP receiver

// For Lab 2, please replace with a real implementation that passes the
// automated checks run by `make check_lab2`.

template <typename... Targs>
void DUMMY_CODE(Targs &&... /* unused */) {}

using namespace std;

void TCPReceiver::segment_received(const TCPSegment &seg) {
// 尚未收到 SYN 时，丢弃不带 SYN 的报文段；首次收到 SYN 时记录 ISN，之后不覆盖。
    if(!_isn.has_value()){
        if(!seg.header().syn)
            return ;
        else
            _isn = seg.header().seqno;
    }
// 以 1 + stream_out().bytes_written() 作为 unwrap 的 checkpoint，
    uint64_t checkpoint = 1 + stream_out().bytes_written();
// 调用 unwrap(seg.header().seqno, isn, checkpoint) 得到 absolute_seqno。
    uint64_t absolute_seqno = unwrap(seg.header().seqno, *_isn, checkpoint);
// payload 的 stream_index = absolute_seqno（本段含 SYN），
// 否则为 absolute_seqno - 1。
// 若含 SYN，absolute_seqno 一定 >= 1
    uint64_t stream_index = seg.header().syn ? absolute_seqno : absolute_seqno - 1; 
// 调用 _reassembler.push_substring(seg.payload().copy(), stream_index, seg.header().fin)。
    _reassembler.push_substring(seg.payload().copy(), stream_index, seg.header().fin);
// 注意：收到 SYN 的同一报文段也可能携带 payload 和/或 FIN，均须处理。
}

optional<WrappingInt32> TCPReceiver::ackno() const { 
    if(!_isn.has_value())
        return {}; 
    // expect next byte no.
    uint64_t absolute_ackno = 1 + stream_out().bytes_written(); //累计确认
    if(stream_out().input_ended()) // fin is given to push_substring as eof
        absolute_ackno += 1;
    return wrap(absolute_ackno, *_isn);
}
// 尚未收到 SYN 时返回空。否则计算：
// absolute_ackno = 1（SYN） + stream_out().bytes_written()
// 如果 FIN 已按序到达且 stream_out().input_ended()，再加 1（FIN）。
// 最后用 wrap(absolute_ackno, isn) 转换为 32 位确认号。

size_t TCPReceiver::window_size() const { return _capacity - _reassembler.stream_out().buffer_size(); }
// 返回 _capacity - _reassembler.stream_out().buffer_size()，
// 即接收方当前可通告的窗口大小。