#include "CallbackHandle.h"
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <vector>
#include <QCoreApplication>
#include <QThread>
#include <LaserHandle.h>
#include "FakeSerialPort.h"


// 将既有 Qt 测试命令转换为自有字节。
static std::vector<unsigned char> sendBytes(const QByteArray &bytes)
{
    return {reinterpret_cast<const unsigned char *>(bytes.constData()),
            reinterpret_cast<const unsigned char *>(bytes.constData()) + bytes.size()};
}

namespace {
int checks = 0;
void require(bool ok, const char *message)
{
    ++checks;
    if (!ok) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
template <typename Predicate> bool until(Predicate ready)
{
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (!ready() && std::chrono::steady_clock::now() < end) {
        QCoreApplication::processEvents();
        QThread::msleep(1);
    }
    return ready();
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    FakeSerialPort::reset();
    std::mutex gate;
    std::vector<QByteArray> received;
    std::atomic<bool> worker{true}, typedTime{true};
    const auto ack = QByteArray::fromHex("57484c530000b7000000af2755");
    const auto data = QByteArray("WHLS\x55", 5);
    const auto reply = Rayshining::encode(Rayshining::makeBody(1, 0xb1, 5, data));
    // 未定义业务字段仍完整上传，由官邸 onStream 决定是否支持。
    const auto opaque = Rayshining::encode(Rayshining::makeBody(0xabcd, 0x42, 0xee, QByteArray::fromHex("0080")));
    const auto longBody = Rayshining::makeBody(0, 0xb1, 0, QByteArray(80, 'r'));
    {
        CallbackHandle<Rayshining::LaserHandle> handle([&](const QByteArray &body, RxTime at) {
            worker = worker && QThread::currentThread() != app.thread();
            typedTime = typedTime && at != RxTime{};
            const std::lock_guard lock(gate);
            received.emplace_back(body.constData(), body.size());
        });
        const auto count = [&] { const std::lock_guard lock(gate); return received.size(); };
        require(handle.open(Rayshining::LaserHandle::parameters("controlled")), "serial open submitted");
        require(until([&] { return handle.isOpen(); }), "serial open completed");
        auto bad = ack;
        bad[bad.size() - 3] = static_cast<char>(bad[bad.size() - 3] ^ 1);
        FakeSerialPort::enqueue(bad + ack + reply + opaque);
        require(until([&] { return count() == 3; }), "valid bodies delivered through production Handle");
        require(handle.send(sendBytes(reply.sliced(4, reply.size() - 7))) && FakeSerialPort::writes() == std::vector<QByteArray>{reply},
                "TX frames the body exactly once");
        const auto before = FakeSerialPort::writes().size();
        require(!handle.send(sendBytes(reply)), "full wire frame is not accepted as a body");
        require(!handle.send(sendBytes(QByteArray::fromHex("00003100000200"))), "short body rejected");
        require(!handle.send(sendBytes(QByteArray::fromHex("00003100000000"))), "trailing body bytes rejected");
        require(!handle.send(sendBytes(QByteArray(65542, 'x'))), "oversize body rejected");
        require(FakeSerialPort::writes().size() == before, "invalid bodies never reach serial");
        require(handle.send(sendBytes(QByteArray::fromHex("000036000000")))
                && FakeSerialPort::writes().back() == QByteArray::fromHex("57484c53000036000000930f55"),
                "empty command data framed with expected wire CRC");
        const auto readBefore = FakeSerialPort::reads();
        FakeSerialPort::enqueue(ack.first(8));
        require(until([&] { return FakeSerialPort::reads() > readBefore; }), "partial frame not read");
        FakeSerialPort::failRead();
        require(until([&] { return FakeSerialPort::opens() == 2 && handle.isOpen(); }), "auto reconnect failed");
        // 旧尾部和坏 CRC 不交付；较短的新帧不能夹带旧主体尾部，随后较长帧须完整覆盖。
        FakeSerialPort::enqueue(ack.sliced(8) + bad + ack + Rayshining::encode(longBody));
        require(until([&] { return count() >= 5; }), "new connection lost short or long frame");
        handle.close();
        require(handle.open(Rayshining::LaserHandle::parameters("controlled")), "explicit reopen submitted");
        require(until([&] { return handle.isOpen(); }), "explicit reopen completed");
        FakeSerialPort::enqueue(bad + ack);
        require(until([&] { return count() >= 6; }), "explicit reopen lost short frame");
        handle.close();
        require(worker && typedTime, "callback thread and RxTime preserved");
    }
    require(received == std::vector<QByteArray>{QByteArray::fromHex("0000b7000000"),
                QByteArray::fromHex("0001b1050005") + data, QByteArray::fromHex("abcd42ee00020080"),
                QByteArray::fromHex("0000b7000000"), longBody, QByteArray::fromHex("0000b7000000")},
            "reconnected frames replace prior bodies exactly and survive connection destruction");
    require(FakeSerialPort::livePorts() == 0 && FakeSerialPort::closes() == 3, "all connections released");
    std::cout << checks << " checks passed\n";
}
