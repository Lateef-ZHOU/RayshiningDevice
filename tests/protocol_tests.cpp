#include "SerialRxProbe.h"
#include <string>
#include "CallbackHandle.h"
#include <cstdlib>
#include <iostream>
#include <vector>
#include <QCoreApplication>
#include <LaserHandle.h>


// 将既有 Qt 测试命令转换为自有字节。
static std::vector<unsigned char> sendBytes(const QByteArray &bytes)
{
    return {reinterpret_cast<const unsigned char *>(bytes.constData()),
            reinterpret_cast<const unsigned char *>(bytes.constData()) + bytes.size()};
}

// 仅用于本次同步 feed 表达式；不延长 Qt 测试输入的生命周期。
static std::span<const unsigned char> rxBytes(const QByteArray &bytes)
{
    return {reinterpret_cast<const unsigned char *>(bytes.constData()), static_cast<std::size_t>(bytes.size())};
}

namespace {
int checks = 0;
void require(bool ok, const char *message)
{
    ++checks;
    if (!ok) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
QByteArray hex(const char *s) { return QByteArray::fromHex(s); }
struct Receiver {
    SerialRxProbe<Rayshining::LaserHandle, Rayshining::MinFrameSize / 2> receiver;
    std::vector<QByteArray> bodies;
    RxTime last{};
    void feed(const QByteArray &data, RxTime at = {})
    {
        receiver.feed(rxBytes(data), at, [this](std::span<const unsigned char> body, RxTime time) {
            bodies.emplace_back(reinterpret_cast<const char *>(body.data()), static_cast<qsizetype>(body.size())); last = time;
        });
    }
};
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    using namespace Rayshining;
    require(crc16(QByteArrayView("123456789", 9)) == 0x4b37, "CRC standard vector");
    require(crc16({}) == 0xffff, "CRC empty accumulator");
    const std::vector<QByteArray> examples{
        hex("57484c5300003700000800000000000000004a7955"),
        hex("57484c53000037000008010000000000000086b855"),
        hex("57484c530000b7000000af2755"),
        hex("57484c5300003501000c0a00000050000000000000c8dd6a55"),
        hex("57484c530000b5010000d77755"),
        hex("57484c53000031000024930000009400000095000000960000009700000098000000990000009a0000009b000000acb955"),
        hex("57484c530000b10000489300000031353530940000002d414349950000002d360000960000008000006497000000800000c8980000008000012c99000000000000009a000000000000009b00000000000000066055")
    };
    const std::vector<QByteArray> expectedBodies{
        hex("0000370000080000000000000000"),
        hex("0000370000080100000000000000"),
        hex("0000b7000000"),
        hex("00003501000c0a00000050000000000000c8"),
        hex("0000b5010000"),
        hex("000031000024930000009400000095000000960000009700000098000000990000009a0000009b000000"),
        hex("0000b10000489300000031353530940000002d414349950000002d360000960000008000006497000000800000c8980000008000012c99000000000000009a000000000000009b00000000000000")
    };
    for (std::size_t i = 0; i < examples.size(); ++i) {
        const auto &frame = examples[i];
        require(validFrame(frame), "document frame CRC/length");
        require(encode(makeBody(readBe16(frame[4], frame[5]), static_cast<unsigned char>(frame[6]),
                       static_cast<unsigned char>(frame[7]), QByteArrayView(frame).sliced(10, frame.size()-13))) == frame,
                "document frame exact encoding");
        for (qsizetype split = 0; split <= frame.size(); ++split) {
            Receiver r;
            r.feed(frame.first(split));
            require(r.bodies.size() == (split == frame.size() ? 1u : 0u), "partial frame waits");
            r.feed(frame.sliced(split));
            require(r.bodies == std::vector<QByteArray>{expectedBodies[i]}, "all split points deliver body only");
        }
    }
    const auto good = examples[2];
    const auto goodBody = expectedBodies[2];
    Receiver joined;
    QByteArray bytes;
    for (const auto &frame : examples) bytes += frame;
    joined.feed(bytes);
    require(joined.bodies == expectedBodies, "multiple frames in one read");
    Receiver single;
    for (const char byte : bytes) single.feed(QByteArray(1, byte));
    require(single.bodies == expectedBodies, "one byte reads");
    for (qsizetype i : {qsizetype(0), qsizetype(6), good.size()-3, good.size()-1}) {
        auto bad = good; bad[i] = static_cast<char>(bad[i] ^ 1);
        Receiver r; r.feed(bad + good);
        require(r.bodies == std::vector<QByteArray>{goodBody}, "bad header/body/CRC/tail resync");
    }
    auto nested = encode(makeBody(0, 0xb1, 0, good)); nested[nested.size()-1] = 0;
    Receiver inner; inner.feed(nested);
    require(inner.bodies == std::vector<QByteArray>{goodBody}, "bad outer frame preserves inner frame");
    // 从空缓冲起步：54 字节假长候选罩住三份独立的最短帧，直到末尾才能否定候选。
    auto blocked = encode(makeBody(0, 0xb1, 0, good + good + good + QByteArray(2, 'x')));
    blocked[blocked.size()-1] = 0;
    require(blocked.size() == 54, "long bad candidate fixture size");
    Receiver pending;
    pending.feed(blocked.first(48));
    require(pending.bodies.empty(), "unverified long candidate must wait for its declared end");
    pending.feed(blocked.sliced(48));
    require(pending.bodies == std::vector<QByteArray>{goodBody}, "one RX chunk must release at most one frame");
    pending.feed({});
    require(pending.bodies.size() == 1, "empty input must not drain a buffered frame");
    pending.feed("xxxxxx", RxTime{std::chrono::seconds(42)});
    require(pending.bodies == std::vector<QByteArray>{goodBody, goodBody}, "six new bytes provide one delivery opportunity");
    require(pending.last == RxTime{std::chrono::seconds(42)}, "pending frame uses triggering read time");
    pending.feed({});
    require(pending.bodies.size() == 2, "last buffered frame waits when input stops");
    pending.feed("x");
    require(pending.bodies == std::vector<QByteArray>{goodBody, goodBody, goodBody}, "later nonempty chunk releases last buffered frame");

    SerialRxProbe<LaserHandle, 1> bytewise;
    std::vector<QByteArray> bytewiseBodies;
    const auto recordBytewise = [&](std::span<const unsigned char> body, RxTime) {
        bytewiseBodies.emplace_back(reinterpret_cast<const char *>(body.data()), static_cast<qsizetype>(body.size()));
    };
    bytewise.feed(rxBytes(blocked), {}, recordBytewise);
    require(bytewiseBodies.size() == 1, "single-byte input also leaves frames after long-candidate rejection");
    bytewise.feed(rxBytes("xxxxxx"), {}, recordBytewise);
    require(bytewiseBodies.size() == 3, "single-byte input clears the same backlog sooner");

    const auto special = encode(makeBody(1, 0xb1, 5, QByteArray("WHLS\x55WHLS\x55", 10)));
    Receiver embedded; embedded.feed(special);
    require(embedded.bodies == std::vector<QByteArray>{hex("0001b105000a") + QByteArray("WHLS\x55WHLS\x55", 10)},
            "strip only outer framing and preserve address command width length and payload");
    Receiver prefix; prefix.feed("junkWH"); prefix.feed(good.sliced(2));
    require(prefix.bodies == std::vector<QByteArray>{goodBody}, "partial header across reads");
    const auto maximum = encode(makeBody(1, 0xb1, 0, QByteArray(static_cast<qsizetype>(MaxDataSize), '\x55')));
    require(maximum.size() == static_cast<qsizetype>(MaxFrameSize), "maximum size");
    Receiver wrap; wrap.feed(QByteArray(static_cast<qsizetype>(MaxFrameSize)-7, 'x'));
    wrap.feed(maximum + good + maximum);
    const auto maximumBody = hex("0001b100ffff") + QByteArray(static_cast<qsizetype>(MaxDataSize), '\x55');
    require(wrap.bodies == std::vector<QByteArray>{maximumBody, goodBody, maximumBody}, "ring wrap and maximum frames");
    Receiver boundary;
    boundary.feed(maximum.first(maximum.size() - 1));
    boundary.feed(maximum.last(1) + good.first(5));
    require(boundary.bodies == std::vector<QByteArray>{maximumBody}, "six-byte append must not overwrite maximum candidate head");
    boundary.feed(good.sliced(5));
    require(boundary.bodies == std::vector<QByteArray>{maximumBody, goodBody}, "chunk tail must preserve next partial header");
    require(encode(makeBody(0, 0x31, 0, QByteArray(65536, 'x'))).isEmpty(), "oversize payload rejected");
    require(!validFrame(good + good), "validFrame rejects trailing frame");
    auto lengthBad = good; lengthBad[9] = 1;
    Receiver length; length.feed(lengthBad + good);
    require(length.bodies == std::vector<QByteArray>{goodBody}, "corrupted length resync");
    auto longBad = QByteArray("WHLS", 4) + QByteArray(4, '\0') + hex("ffff");
    longBad += QByteArray(static_cast<qsizetype>(MaxFrameSize)-longBad.size()-good.size(), 'x');
    longBad += good;
    Receiver longLength; longLength.feed(longBad);
    require(longLength.bodies == std::vector<QByteArray>{goodBody}, "full capacity bad length preserves later frame");
    Receiver timestamp; const auto at = RxTime{} + std::chrono::seconds(42);
    timestamp.feed(good.first(8)); timestamp.feed(good.sliced(8), at);
    require(timestamp.last == at, "timestamp is completing read time");
    Receiver fresh; fresh.feed(good.sliced(8)); fresh.feed(good);
    require(fresh.bodies == std::vector<QByteArray>{goodBody}, "new connection no old partial state");
    const auto params = LaserHandle::parameters("not-opened");
    require(params.portName == "not-opened" && params.baudRate == 115200 && params.dataBits == DataBits::D8
            && params.stopBits == StopBits::One && params.parity == SP_PARITY_NONE
            && params.flowControl == SP_FLOWCONTROL_NONE, "fixed serial configuration");
    { CallbackHandle<LaserHandle> handle([](const QByteArray &, RxTime) {});
      require(!handle.isOpen(), "handle constructs without opening hardware");
      QString diagnostic;
      QObject::connect(&handle, &LaserHandle::logMessage, &app,
                       [&diagnostic](const std::string &utf8Message) { const QString message = QString::fromUtf8(utf8Message.data(), qsizetype(utf8Message.size())); diagnostic = message; });
      require(!handle.send(sendBytes("broken")) && diagnostic.contains(QStringLiteral("主体长度")), "TX rejects malformed body");
      diagnostic.clear();
      require(!handle.send(sendBytes(goodBody)) && diagnostic.contains(QStringLiteral("未连接")), "valid TX reaches serial transport"); }
    std::cout << checks << " checks passed\n";
}
