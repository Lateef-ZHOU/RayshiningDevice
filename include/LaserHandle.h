#pragma once
#include <string>
#include <memory>
#include <SerialHandle.h>
#include "Framer.h"

namespace Rayshining {
class LaserHandle : public SerialHandle<Framer>
{
    Q_OBJECT
public:
    ~LaserHandle() override = default;

    // 固定协议串口规格，调用者只提供端口；连接快照仍由 HandleBase 持有。
    [[nodiscard]] static SerialParams parameters(const SerialPortInfo &port)
    {
        SerialParams params;
        params.portInfo = port;
        params.baudRate = 115200;
        return params;
    }

Q_SIGNALS:
    void connectionChanged(HandleCore::ResourcePhase connected) override;
    void logMessage(const std::string &text) const final;

private:
    [[nodiscard]] RXRuling onRX(const QByteArray &body, RxTime at, std::shared_ptr<SerialConn<Framer>>) override
    {
        return {{reinterpret_cast<const unsigned char *>(body.constData()),
                 static_cast<std::size_t>(body.size())}, RXRuling::Decode, at}; // 已校验并去掉外层帧头尾；语义解析归官邸 onStream。
    }
    [[nodiscard]] TXRuling onTX(QByteArray &body, std::shared_ptr<SerialConn<Framer>>) const override
    {
        body = encode(body);
        if (body.isEmpty()) {
            Q_EMIT logMessage("激光器指令主体长度错误，未发送");
            return {};
        }
        return {{reinterpret_cast<const unsigned char *>(body.constData()),
                 static_cast<std::size_t>(body.size())}, TXRuling::Encode};
    }
};
}
