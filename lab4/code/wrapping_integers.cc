#include "wrapping_integers.hh"
#include <cmath>
#include <iostream>

// Dummy implementation of a 32-bit wrapping integer

// For Lab 2, please replace with a real implementation that passes the
// automated checks run by `make check_lab2`.

template <typename... Targs>
void DUMMY_CODE(Targs &&... /* unused */) {}

using namespace std;

//! Transform an "absolute" 64-bit sequence number (zero-indexed) into a WrappingInt32
//! \param n The input absolute 64-bit sequence number
//! \param isn The initial sequence number
WrappingInt32 wrap(uint64_t n, WrappingInt32 isn) {
    // 根据绝对序列号 n 和初始序列号 isn，计算对应的 32 位循环序列号
    //n: absolute seqno(0~2^64-1,no loop back)
    //isn: initial sequence number
    //return: seqno(0～2^32-1,loop back to 0,start from isn)
    //absolute sequo = 0 -> isn
    return WrappingInt32{static_cast<uint32_t>(n + isn.raw_value())};
}

//! Transform a WrappingInt32 into an "absolute" 64-bit sequence number (zero-indexed)
//! \param n The relative sequence number
//! \param isn The initial sequence number
//! \param checkpoint A recent absolute 64-bit sequence number
//! \returns the 64-bit sequence number that wraps to `n` and is closest to `checkpoint`
//!
//! \note Each of the two streams of the TCP connection has its own ISN. One stream
//! runs from the local TCPSender to the remote TCPReceiver and has one ISN,
//! and the other stream runs from the remote TCPSender to the local TCPReceiver and
//! has a different ISN.
uint64_t unwrap(WrappingInt32 n, WrappingInt32 isn, uint64_t checkpoint) {
    // 根据 32 位循环序列号 n、初始序列号 isn 和参考绝对序列号 checkpoint，
    // 计算最接近 checkpoint 的绝对序列号
    /*
    isn = 0
    absolute seqno:   0        1        2      ...   2^32-1   2^32    2^32+1  ...
    seqno:            0        1        2      ...   2^32-1      0    1       ...
    isn = 1000
    absolute seqno:   0        1        2      ...   2^32-1001   2^32-1000    2^32-999  ...
    seqno:            1000     1001     1002   ...   2^32-1      0            1         ...
    */
    uint32_t offset = n.raw_value() - isn.raw_value();
    // offset + k * 2^32
    // k = round{(checkpoint - offset) / 2^32}
    int64_t diff = static_cast<int64_t>(checkpoint) - static_cast<int64_t>(offset);
    // 不能使用double，因为其只有53位尾数精确度
    // int64_t k = static_cast<int64_t>(std::round(static_cast<double>(diff) / (1LL << 32)));
    // 计算整数k和余数
    int64_t k = diff / (1LL << 32);
    int64_t rem = diff % (1LL << 32);
    // 四舍五入
    if (rem > (1LL << 31)) {
        ++k;
    } else if (rem < -(1LL << 31)) {
        --k;
    }
    // k>=0恒成立，因此对k=-1的情形，将k置0，对应例子：offset = 2^32 - 1，checkpoint = 0
    if(k == -1) k=0;
    int64_t absolute_seqno = static_cast<int64_t>(offset) + k * (1LL << 32);
    // std::cout << "n=" << n.raw_value() << ", isn=" << isn.raw_value() << ", checkpoint=" << checkpoint 
    //           << ", offset=" << offset << ", diff=" << diff << ", k=" << k << ", res=" << absolute_seqno << std::endl;
    return static_cast<uint64_t>(absolute_seqno);
}

