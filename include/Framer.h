#pragma once
#include <functional>
#include <span>
#include <algorithm>
#include <boost/circular_buffer.hpp>
#include <HandleBase.h>
#include "LaserProtocol.h"

namespace Rayshining {
// 每个 SerialConn 独持；仅收包线程使用。RxTime 为补齐整帧的读取块时刻。
class Framer
{
public:
    void feed(std::span<const unsigned char> chunk, const RxTime at, const std::function<void(std::span<const unsigned char>, RxTime)> &deliver)
    {
        for (const unsigned char byte : chunk) {
            bytes_.push_back(static_cast<char>(byte));
            while (bytes_.size() >= HeaderSize) {
                if (bytes_[0] != 'W' || bytes_[1] != 'H' || bytes_[2] != 'L' || bytes_[3] != 'S') {
                    bytes_.pop_front();
                    continue;
                }
                const std::size_t total = readBe16(bytes_[8], bytes_[9]) + MinFrameSize;
                if (bytes_.size() < total)
                    break;
                if (bytes_[total - 1] != '\x55' || !validCrc(total)) {
                    bytes_.pop_front(); // 坏帧只破坏一个字节，保留其内部可能存在的完整帧。
                    continue;
                }
                const auto bodySize = total - FrameHeadSize - FrameTailSize;
                QByteArray body(static_cast<qsizetype>(bodySize), Qt::Uninitialized);
                std::copy_n(bytes_.begin() + FrameHeadSize, bodySize, body.data());
                bytes_.erase_begin(total);
                // 只复制地址至数据末尾；回调同步借用本次自有连续缓冲，不借出环形数组。
                deliver({reinterpret_cast<const unsigned char *>(body.constData()),
                         static_cast<std::size_t>(body.size())}, at);
            }
        }
    }

private:
    [[nodiscard]] bool validCrc(std::size_t total) const noexcept
    {
        std::uint16_t crc = 0xffff;
        for (std::size_t i = 4; i < total - 3; ++i)
            crc = crcStep(crc, static_cast<unsigned char>(bytes_[i]));
        return crc == readBe16(bytes_[total - 3], bytes_[total - 2]);
    }
    // 预留上限但初始为空；未满追加、满后覆盖最旧元素，由容器维护长度和回绕。
    boost::circular_buffer<char> bytes_{MaxFrameSize};
};
}
