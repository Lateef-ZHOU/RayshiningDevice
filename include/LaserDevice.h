#pragma once
#include "LaserDeviceT.h"
#include "LaserHandle.h"

namespace Rayshining {
class LaserDevice final
#ifdef Q_MOC_RUN
    : public LaserHandle
#else
    : public LaserDeviceT<LaserHandle>
#endif
{
    Q_OBJECT
    Q_PROPERTY(std::string displayName MEMBER displayName CONSTANT)
    Q_PROPERTY(std::string subtitle MEMBER subtitle CONSTANT)
    Q_PROPERTY(bool isOpen READ isOpen)
    Q_PROPERTY(QVariant holder READ qmlHolder)
    QML_NAMED_ELEMENT(LaserDevice)
    QML_ATTACHED(LaserDevice)
    QML_UNCREATABLE("由串口激光器 QML 官邸拥有")
    using Base = LaserDeviceT<LaserHandle>;
public:
    static LaserDevice *qmlAttachedProperties(QObject *owner) { return new LaserDevice(owner); }
    explicit LaserDevice(QObject *parent) : Base("RS-1550-300-MINI", parent) {}
    ~LaserDevice() override { PreDestruction(); }

    // 表单只交端口；协议规格固定，不缓存串口设置或 UI 选择。
    [[nodiscard]] bool open(const std::string &portName) { return LaserHandle::open(LaserHandle::parameters(portName)); }
    Q_INVOKABLE bool open(const QString &portName)
    {
        if (portName.trimmed().isEmpty()) {
            Q_EMIT logMessage("请选择串口，连接未提交");
            return false;
        }
        return open(portName.toLocal8Bit().toStdString());
    }
    Q_INVOKABLE QStringList ports() const
    {
        QStringList names;
        for (const auto &port : availablePorts()) names.append(QString::fromLocal8Bit(port.portName.data(), static_cast<qsizetype>(port.portName.size())));
        return names;
    }
    Q_INVOKABLE void close() { Base::close(); }
    Q_INVOKABLE bool readRegisters(Module module, int width, const QList<Register> &addresses)
    { return Base::readRegisters(module, width, addresses); }
    Q_INVOKABLE bool startEmission(Module module, int width, int frequencyKhz, int powerPercent, int widthNs)
    { return Base::startEmission(module, width, frequencyKhz, powerPercent, widthNs); }
    Q_INVOKABLE bool stopEmission(Module module, int width) { return Base::stopEmission(module, width); }
    Q_INVOKABLE bool setControlMode(bool internal) { return Base::setControlMode(internal); }
Q_SIGNALS:
    void lockChanged(HandleCore::ResourcePhase phase) override;
    void replyReady(RxTime at, const Rayshining::Reply &reply) override;
    void telemetryReady(RxTime at, Rayshining::Module module, const QVariantMap &values) override;
private:
    void PreDestruction() noexcept final
    {
        static_assert(FinalLifecycleLayer<LaserDevice, decltype(&LaserDevice::PreDestruction),
                                          HandleBase, DeviceBase>);
        Base::PreDestruction();
    }
};
}
QML_DECLARE_TYPEINFO(Rayshining::LaserDevice, QML_HAS_ATTACHED_PROPERTIES)
