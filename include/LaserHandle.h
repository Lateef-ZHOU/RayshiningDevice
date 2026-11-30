#pragma once
#include <type_traits>
#include <vector>
#include <string>
#include <memory>
#include <SerialHandle.h>
#include <algorithm>
#include <boost/circular_buffer.hpp>
#include "LaserProtocol.h"

namespace Rayshining {
class LaserHandle : public SerialHandle<MinFrameSize / 2>
{
    Q_OBJECT
public:
    using SerialHandle::SerialHandle;

    // 固定协议串口规格，调用者只提供端口；连接快照仍由 HandleBase 持有。
    [[nodiscard]] static SerialParams parameters(const std::string &portName)
    {
        SerialParams params;
        params.portName = portName;
        params.baudRate = 115200;
        return params;
    }

Q_SIGNALS:
    void connectionChanged(HandleCore::ResourcePhase connected) override;
    void logMessage(const std::string &text) const final;

protected:
    ~LaserHandle() override = default;

    // 每块最多半个最小帧，至多返回一帧；长坏帧重同步后的积压等下一块非空输入。
    [[nodiscard]] RXRuling onRX(std::span<const unsigned char> view, RxTime at, std::shared_ptr<SerialConn>) override
    {
        for (const auto byte : view)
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
                bytes_.pop_front(); // 只破坏当前候选头，保留后续可能有效的帧头。
                continue;
            }
            const auto bodySize = total - FrameHeadSize - FrameTailSize;
            body_.resize(static_cast<qsizetype>(bodySize));
            std::copy_n(bytes_.begin() + FrameHeadSize, bodySize, body_.data());
            bytes_.erase_begin(total);
            return {{reinterpret_cast<const unsigned char *>(body_.constData()), bodySize}, RXRuling::Decode, at};
        }
        return {};
    }

private:
    std::shared_ptr<SerialConn> connOpen(const SerialParams &params) final
    {
        bytes_.clear();
        return SerialHandle::connOpen(params);
    }

    [[nodiscard]] bool validCrc(std::size_t total) const noexcept
    {
        std::uint16_t crc = 0xffff;
        for (std::size_t i = 4; i < total - 3; ++i)
            crc = crcStep(crc, static_cast<unsigned char>(bytes_[i]));
        return crc == readBe16(bytes_[total - 3], bytes_[total - 2]);
    }

    // 仅收包线程使用；body_ 每次交付前按本帧长度完整覆盖，并保活同步上传的连续字节。
    // 先追加整块再解析；为最大候选的最后一块多留上限减一，避免覆盖未校验的帧头。
    boost::circular_buffer<char> bytes_{MaxFrameSize + MinFrameSize / 2 - 1};
    QByteArray body_;

    [[nodiscard]] TXRuling onTX(const std::vector<unsigned char> &payload, std::shared_ptr<SerialConn>) const override
    {
        const auto body = encode(QByteArray::fromRawData(reinterpret_cast<const char *>(payload.data()),
                                                       static_cast<qsizetype>(payload.size())));
        if (body.isEmpty()) {
            Q_EMIT logMessage("激光器指令主体长度错误，未发送");
            return {};
        }
        return {{reinterpret_cast<const unsigned char *>(body.constData()),
                 reinterpret_cast<const unsigned char *>(body.constData()) + body.size()}, TXRuling::Encode};
    }
};
}

static_assert(!std::is_destructible_v<Rayshining::LaserHandle>);
