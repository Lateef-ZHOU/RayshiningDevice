镭晟的串口和 UDP 末端共用 `LaserDeviceT<HandleT>`。型号通过 `OthDevice<HandleT>` 使用公共 `Device<HandleT, OthCollector>`。族任务拒收，手动指令由型号发送。公共 Device 将收包交给型号的 onStream 解析和发布。主动关闭时先释锁，再通过仍可用的连接发送一次关光命令。

## 2026-12-07 UDP 独立构建（用户定）

`RAYSHINING_WITH_SERIAL` 默认开启，继续编入串口后端和 `LaserModule`。纯 UDP 应用关闭该选项并启用 HandleCore 的 Pcap，`Lidar.Rayshining` 保留 `LaserUdpModule` 及共用页面。协议类型与 `LaserDeviceT` 由 `LaserDeviceT.h` 提供，UDP 后端直接依赖此头。

## 2026-11-17：构造链接收 QObject 父对象（用户定）

LaserHandle 继承 SerialHandle 构造函数；串口和 UDP 设备的 parent 均通过 Device/Handle 链交入 QThread/QObject，在构造时建立父子关系。默认独立构造、成帧、收发和关闭关光链保持；验证见 VALIDATION.md，暂不推送。

## 2026-11-17：占用者名称的 UI 边界（用户定）

DeviceCore 的占用者名称统一为 UTF-8 std::string；激光 qmlHolder 在现有属性边界转换为 QString/QVariant，保持未占用返回无效值、已占用返回字符串（允许空名字）。命令与设备测试改用标准字符串构造锁。发送、关光、重连和关闭行为保持；验证见 VALIDATION.md，暂不推送。

## 2026-11-17：连接重置与输出缓冲（用户定）

connOpen 保留 bytes_.clear() 以丢弃旧连接的半帧，删除 body_.clear()。body_ 仅提供已校验主体的连续存储，每次交付前按新帧长度 resize 并完整写入，不作为是否成帧的状态；保留旧缓冲不会交付旧结果，也不延长 span 的借用契约。自动重连和显式重开共用此入口，允许旧结果缓冲保留至后续更新或析构。发送、CRC、长度和重同步规则及关闭逻辑不变。针对性验证见 VALIDATION.md；暂不推送。

## 2026-11-17：串口构参只接收端口名（用户定）

LaserHandle::parameters 和 LaserDevice 的 C++ open 直接接收 const std::string& portName；QML 的 QString 入口仍在边界转换为本地编码，不再构造 SerialPortInfo。枚举展示保持，连接快照只含端口身份和实际线路设置。固定 115200/8N1、无流控、发送/轮询和重连关闭保持，验证见 VALIDATION.md；暂不推送。

## 2026-11-17：网口连接参数收紧（用户定）

LaserUdpDevice 构参时仅从所选网卡取 pcapDeviceName 与 hostMAC；名称/描述仍用于原 QML 选项，不随连接快照传递。本机 MAC 参与 PcapParams 默认比较。固定 IP、端口、业务命令与既有收发/ARP/关闭链保持，验证见主程序维护操作。本地源码覆盖，不推送、不更新板端。

## 2026-11-17：onTX 接入 vector 只读引用（用户定）

onTX 输入统一为 const std::vector<unsigned char>&，同步传参不复制调用方数组；RX 仍用只读 span。激光器命令编码、串口/网口接线和主线程发送保持。 不新增成员状态；使用相邻本地 HandleCore 源码覆盖，远端锁定版本暂不变，不推送。Windows build-rxspan Release 与 CTest 9/9（含串口、UDP 和 QML）通过。 证据见主程序 docs/maintenance/validation.md 本轮记录。

## 2026-11-17：网口地址迁移（用户定）

LaserUdpDevice 的固定业务地址改为 PacketProtocol::IPv4Header::Address，从四字节 array 构造；192.168.100.200 ↔ 192.168.100.100、55100 端口和激光业务保持。UDP 测试改用新协议夹具，保留 ARP 学习、回报及关闭发送检查，不保留旧 PcapProtocol 调用。验证见 VALIDATION.md；本地源码覆盖，不推送、不更新板端。

## 2026-11-15：网卡列表接入 vector（用户定）

UDP 官邸直接缓存 const std::vector<NetworkInterfaceInfo>；拒绝负下标后按 size_t 比较和访问。选项顺序、首次枚举、字符串边界与连接行为保持，不增加转换列表。

验证：Windows Release、公开头和 CTest 9/9 通过，保留非法网卡下标拒收与 QML 验证；主程序构建及 8 秒冒烟通过。证据见相邻主程序 build/pcap-vector-RayshiningDevice-*.log；不推送。


## 2026-11-15：UDP 网卡信息适配（用户定）

LaserUdpDevice 接入标准字符串网卡信息，只在 QML 选项边界将 UTF-8 名称与描述转为 QString；pcap 标识原样进入连接参数。串口元数据仍按其本地编码显示，两种来源不混用转换规则。协议、收发、重连与关闭保持，不推送。

验证：Windows Release、公开头单独编译及 CTest 9/9 通过，包含 UDP 和真实 QML 接收验证；主程序增量构建、8 秒离屏冒烟及配置的 qmllint 目标通过。证据见相邻主程序 build/pcap-string-RayshiningDevice-*.log。


## 2026-11-15：按半个最小帧长分块上传（用户定）

SerialHandle<MaxRxBytes> 的编译期参数只表示上传上限，不恢复 Framer 类型或回调对象。各协议按最小帧长的一半向下取整：激光器 13 → 6 字节，Pelco-D 7 → 3 字节；温控成帧层接受非空主体加 CR，最短 2 → 1 字节，业务报文合法性仍由上层检查。SerialConn 仍最多一次读取 256 字节，然后顺序切为不超过上限的非空 span 同步上传；短块立即交付，不等凑满，同一读取块共用原 RxTime。

每次 onRX 至多返回一帧。具体 Handle 持有接收状态和连续结果，结果只在同步派发期间借用，异步使用须取得所有权；每次 connOpen 清空旧半帧。激光器和 Pelco-D 先追加整块，再查找第一份有效帧；环形容量为最大帧长加上传上限减一，避免追加末块时覆盖尚未校验的头部。激光/温控使用触发交付块的时刻，Pelco-D 保留帧头块时刻。TX、温控 75 ms 节奏、重连和关闭链不变。

设计权衡：分块减少逐字节的回调和虚函数调用次数，并不是“永远只有一帧”的证明。变长协议的错误长度可能阻塞一个长候选，候选失败后重新找头会一次发现多个既有完整帧；单字节同样可能积压，只是后续同量输入提供更多交付机会。这里接受分块恢复更慢：剩余完整帧严格等待后续非空输入，没有新输入就保持到重连清空，不加空输入排空或定时补发。一次片段缺失或长度字段损坏也可能触发，不能据此假设整体丢包率很高。详细示例及验证见 HandleCore/docs/reference.md 和各库验证记录。下方带日期的旧方案仅供历史追溯。

## 2026-11-14：成帧器同步借用字节

feed 收只读 span，完整帧经 deliver 只读 span 同步交出；半帧和完整帧底层缓冲仍由成帧器拥有。校验、噪声重同步、帧时间及重连清理行为保持；异步使用必须取得所有权，不保存 span。本轮不推送。

## 2026-11-14：串口字符串边界

SerialPortInfo 的名称与描述改用 std::string，保留 libserialport 原始编码。仅在 QML/命令行边界转换 Qt 字符串，线路规格文本转换返回标准字符串。协议、连接参数及关闭行为不变。本轮不推送。

## 2026-11-14：Handle 发送接口适配

协议生成的 QByteArray 在发送入口转换为自有 vector<unsigned char>；Handle 的单包和批量入口按 const 引用接收，内部 onTX 与 connSend 保留只读 span。入队处独立持有报文；发送间隔、协议和关闭行为保持。仅本地，不推送。

## 2026-11-14：接入只读上传视图

onData(std::span<const unsigned char>, RxTime) 在收包线程同步借用字节，视图本身不保活。HandleBase 不再包含或构造 QByteArray；Decode 直接交出 RXRuling 的视图。Device/具体设备仅在现有 Qt 解析入口构造零拷贝适配，异步使用必须先取得字节所有权。发送、重连、关闭与取消链不变。 本轮不推送。

## 2026-11-14：Handle 收发边界

激光串口 onRX/onTX 改收只读 span，encode 生成的完整报文在返回前复制进 TXRuling 的 vector。协议编解码的 Qt 边界保持，onData 使用只读 span，局部封装缓冲不向外借出。 发送顺序、重连和关闭不变；本轮不部署硬件、不推送。统一契约见 HandleCore/docs/reference.md。

## 2026-11-14：适配只读发送视图

命令主体在当前调用的局部变量中构造，再以只读 span 同步交 Handle。查询、出光、关光和模式切换行为不变；协议和串口测试使用相同借用入口。

Windows build-rxspan 增量构建及 CTest 9/9（含 QML）通过，日志 sendspan-build.log、sendspan-test-runtime.log。首轮 0xc0000135 是测试进程缺少运行库路径；补齐 PATH 后通过。 本轮不推送。

## 2026-11-14：UTF-8 日志接口（用户定）

串口 Handle、设备和网口设备的日志统一为 UTF-8 std::string，寄存器错误使用 std::format 保留 8 位小写十六进制。QML 沿用原接线，由 UICore 转换为显示文字；不新增官邸日志转发。命令、关光、状态和生命周期保持。

需要支持 C++20 std::format 的标准库。本轮仅本地修改与验证，不推送。

验证：Windows Release 构建、独立头和 CTest 9/9（包含实际 QML 页面、串口与 UDP）通过，证据 build-rxspan/logstring-all-{build,test}.log；Linux 桥接器使用本 Handle 的构建与受控转发验证通过，无实物出光操作。

## 历史：2026-11-14 TXRuling 只读 span（已被上方拥有型裁决取代）

激光器封装结果写回 send 的局部缓冲，再返回只读 span，不借用 onTX 局部产物。 重连和关闭保持，与本地 HandleCore 同批使用，暂不推送。

Windows build-rxspan 的 serial-delivery 1/1 通过；Linux Bridge 转发通过。 Windows 日志为上述构建目录的 txspan-{build,test}.log。

## 2026-11-14：只读 span 接收裁决（用户定）

2026-11-14 接收裁决适配：onRX 返回 `std::span<const unsigned char>` 借用接收数据，onData 同步借用只读 span，现有 Qt 解析器在消费处零拷贝适配。留存或异步投递前必须复制取得字节所有权，不能仅浅拷贝视图。协议、重连和关闭逻辑不变；与本地 HandleCore 同批使用，尚未推送。

Windows/MSVC：build-rxspan 的 serial-delivery-tests 构建及专项 1/1 通过。验证日志为相应构建目录下 rxspan-build.log / rxspan-test.log（Linux 使用上述命名）。

2026-10-30 发布更新：ChartCore fa8eb35 已推送，构建入口恢复 GitHub HTTPS 固定完整提交；下方本地联调记录为历史阶段。

2026-11-03 用户定：网口连接区仅保留网卡选择和连接/断开，删除 IP、端口等固定参数展示及对应 QML 参数字段；实际连接配置、校验、ARP 和收发关闭行为保持。

Windows 验证：通过主程序本地源码覆盖增量构建，五个网口官邸 qmllint 目标成功；仍有 QObject 属性类型的既有静态提示。八秒离屏冒烟通过，仅既有字体提示；未进行硬件操作或 Linux 验证。证据：LiDAR_DataACQ/build/build-network-ui.log、smoke-network-ui.json。

2026-11-03 上传接口：LaserDeviceT 直接继承传输 Handle 与纯 C++ DeviceBase，以 onData 虚函数执行原解析；串口/UDP 末端提供 Qt 属性、锁信号并在析构首句预清理。删除上传闭包与 Handle 成员，连接查询、关光和解析逻辑保持。

# 镭晟激光器官邸（RayshiningDevice）

2026-11-02 连接生命周期：串口与 UDP 共用 LaserPage。Acquired 到达后先回读 isOpen，再合并查询脉宽、型号/SN、状态和测量，并启动 500 ms 查询；自动重连成功也执行此初始化。AboutToRelease 在主线程促断前同步尝试一次关光（后端 C++ 执行）并停表，失败继续关闭、不等待确认。Released 到达且实际已关闭后清空状态/脉宽列表并停表；迟到的旧 Released 不清新连接状态，不再借线程 finished 或布尔连接信号推断。

2026-11-03 连接显示整理（用户定）：串口连接区只保留端口选择和连接/断开，删除线路规格说明、connectionDescription 属性和字符串组装函数。固定线路参数仍由 LaserHandle::parameters 构参；UDP 页面及通信行为保持。

功能：协议、Handle 内的环形缓冲成帧、串口/UDP C++ 后端和 QML 官邸。`Lidar.Rayshining / LaserModule`（串口）与 `LaserUdpModule`（桥接 UDP）可直接交给工作台，页面唯一拥有自己的具体后端；不分任务族、不创建 Collector。当前页面只显示、控制及查询种子地址 0，不自动连接或出光。连接后初查型号、序列号、状态和测量，此后固定每 0.5 秒读取种子状态和测量；连接成功另查询一次脉宽列表，此后可用专用“更新”按钮重查，不加入周期轮询。放大界面、查询及诊断日志均已移除；底层协议解析兼容保留，QML 忽略非种子回报。用户已实测种子支持调功，发送仍使用 0..100%，显示按其确认的 0..255 回报范围换算。本仓采用 MIT，署名为 2026 周涛（ZHOU TAO），见 LICENSE 与 THIRD_PARTY_NOTICES.md；厂商文档不纳入仓库。

## UDP 桥接版本

主程序本轮装配 LaserUdpModule，原串口 LaserModule 仍可供其他应用直接使用。UDP 页面只选择网卡，固定端点由 LaserUdpDevice 的实际构参给出：Windows `192.168.100.200:55100` ↔ 板端 `192.168.100.100:55100`，MAC 经 ARP 学习。地址为 Pcap 报文端点，不要求配置到系统网卡；不是系统 UDP socket，也不额外定义 UDPHandle。

UDP 的一个数据报就是一个 WHLS 主体：地址、命令、脉宽号、长度及数据。板端 BridgeCore/LaserHandle 完成串口外层封装/校验；Windows 解析、显示和命令复用串口版本，不增加第二层封套。UDP 仍遵循 Pcap 的 MTU、首连只暂存最新包及无可靠交付保证，不引入重试状态机。首查合包消除连续初查造成的确定性覆盖，不承诺网络丢包后脉宽必然到达，手动“更新”仍可使用。

## 边界

- `Protocol.h`：CRC-16/MODBUS、帧长度校验及原样数据区封装。CRC 初值 FFFF、反射多项式 A001；范围为模块地址至数据末尾，线上高字节先发。空输入保留初值 FFFF。
- `LaserHandle.h` 的 onRX 持有容量 65553（最大帧 65548 + 分块上限 6 - 1）的环形缓冲，按最多六字节追加并检查 WHLS、声明长度、帧尾与 CRC。坏候选只丢一个字节重同步；找到一帧即保存连续主体并返回 Decode，剩余候选等待下一块非空输入。每次 connOpen 清空旧缓冲，独立 Framer.h 已删除。
- `LaserHandle.h`：复用 HandleCore 的 SerialHandle。RX 交出已验证并去除外层帧头尾的报文主体；TX 接收相同格式的主体，检查长度后由 Handle 调用 `encode(body)` 补 WHLS、CRC16 和 0x55。parameters 提供 115200/8N1/无流控参数。现有 start 仍接收 SerialParams，调用方应采用该参数工厂。
- `LaserDevice.h`：本型号的模块/命令/寄存器枚举、回复值类型和语义解析均在此定义；寄存器格式映射为类内私有静态函数，供查询校验和解析共用。两个 final C++ 官邸通过同仓 LaserDeviceT 复用 DeviceBase、命令与解析；串口持有唯一 LaserHandle，UDP 持有唯一 PcapHandle，不包装第二个业务设备或复制解析器。型号通过 OthDevice 接入 OthFamily，复用设备身份、连接状态、锁和日志源。
- 回调 RxTime 是触发本次交付的读取块观测时间；重同步积压帧使用后续触发字节的读取时刻，不冒充硬件时刻，不重入 onRX。
- 最大数据长度 65535、最小帧长 13、最大帧长 65548。每次追加后先处理候选，达到最大帧长时必然验证或丢弃坏头，因此合法最大帧不会因覆盖而损失头部。移除前缀不搬移剩余字节；有效帧直接从环中复制主体一次，不先复制完整帧再裁剪。
- 成帧与 Handle 层不检查命令的业务合法性、模块能力或数据区字段含义。长度字节可表达的所有值均在容量内；坏长度声明过大时会等待收齐再重新同步，未加入帧超时或内部候选头抢占。数据停止时不会自行完成。
- 串口打开、重连、写超时、停止和等待沿用 HandleCore；成帧状态随连接销毁。LaserHandle 析构首句 stop，且所有收包状态位于连接中。

协议依据：镭晟《激光器控制接口及串口通讯协议 V1.3.1》。帧头 WHLS，地址和长度大端；数据区按字段区分字节序，由官邸解释，不统一转换为整数。

## Handle 双向主体格式

成帧器检查完整线上帧后，移除开头 `WHLS`（4 字节）和末尾 `CRC16 + 0x55`（3 字节），交付自有 `QByteArray`：

```text
地址（2） + 命令（1） + 脉宽号（1） + 数据长度（2） + 数据（N）
```

主体相对偏移 0/2/3/4/6 分别对应以上字段。地址和数据长度仍保留大端原始字节，数据区不作数值解释；正文中的 WHLS/55 不会被删除。空数据确认仍有 6 字节，例如模式切换确认上交 `00 00 B7 00 00 00`，不会退化成空数组。

公共 Device 的 `onData` 将主体和时间戳交给 `LaserDeviceT::onStream`。型号在收包线程解析并校验整包，失败时记录原因并返回空，成功时返回 `std::monostate`。整包验证成功后，以官邸为上下文排队到主线程处理：非绘图状态经 `replyReady` 交出，绘图量更新缓存后经 `telemetryReady` 交一次完整快照。不另设公开解码入口或独立回复文件，出现实际复用需求时再抽取。串口成帧器同步接收 `const std::function<void(const QByteArray &, RxTime)> &`，不保存交付回调或输入视图。发送同样使用主体格式：官邸调用 `makeBody` 只组地址、命令、脉宽号、长度和数据；Handle 负责完整线上封装，不接受完整帧作为下行接口。`encode(body)` 只用于 Handle 成帧及线上帧验证工具。

## C++ 官邸接口与数据

- `open(SerialPortInfo)` / `close()`：显式连接与同步关闭；close（含换参重连和后端析构）在关闭前由后端经 Handle 尝试发送一次种子地址、脉宽号 0 的关光帧，发送失败也继续关闭，不等待确认、不受设备占用阻止。发送成功不代表已收到硬件关光确认。连接规格固定 115200/8N1/无流控。重连行为仍由 Handle 负责，官邸不缓存端口、模块选择或 UI 草稿。串口枚举直接使用 HandleCore 的串口接口。
- `readRegisters(Module, quint8 widthIndex, const QList<Register>&)`：显式提交一次查询，模块为 Seed/Amplifier，脉宽号 0..5，寄存器非空且属于已定义枚举。发送前使用 canEngage；拒绝时写具体失败日志，Handle 已报告的发送失败不重复记录。返回 true 仅表示发送成功，不等于收到确认；没有待回包账本、轮询或自动重试业务。
- `replyReady`：只交非绘图寄存器或命令确认 `Reply{module, command, widthIndex, readings}`。B1 支持任意多个完整 8 字节寄存器记录，非绘图项保留原顺序及重复项；仅含绘图项的包不发此信号。B5/B6/B7/B8 为无数据确认；其中 B7/B8 要求地址和脉宽号均为 0。无数据确认不伪造当前模式、光开关通道或最新出光参数，也不触发绘图。
- `telemetryReady(RxTime, Module, QVariantMap)`：一包只要包含绘图量，就在整包处理完后发一次八值完整快照；同包更新八项仍只发一次。字段为 laserTemperature、mcuTemperature、pa1Current、pa2Current、pa3Current、sdCurrent、voltage、pztOffset，单位分别为 °C、A、V。QML 按模块路由后可以原样交 ChartCore 的 `LaserTelemetryChart.append(at, values)`，不再自行凑值。

沿用 2026-10-28 全量快照裁定并于 2026-10-30 扩充为八项，八条曲线在每次通知的同一个 RxTime 同时追加。种子和放大各在官邸保存一份八值缓存；本包未回报的量沿用缓存，尚未收到过的量为 NaN，不能补零或等待八项全齐。重复绘图寄存器按包内顺序覆盖，末项生效。局部 plotUpdated 标志仅存在于当前包；普通状态不进入缓存。先验证整包再更新，语义坏包不污染缓存。缓存只在主线程读写，后台不接触；每次连接建立后的 Acquired 在本轮回包之前排队；回读仍在线才清空旧测量，包括自动重连成功。

这是“按包聚合”，不是跨包合并：八项分八个协议帧返回，就发八次完整快照，图表写入 64 个点，以维持采样行对齐；不会在逐寄存器循环里再额外推送。QML 定时器每轮只向种子发一次 `readRegisters`，包含八项测量及状态，尽量让设备同包回报。不能把串口同一次 read 中的多个独立帧误认作一个协议包。缓存/图表更新不会自行查询。

`Reading` 持有 `Register` 地址和 `RegisterValue`，后者用 variant 表达 uint16 位图、uint32、float、固定四字符、EmissionState 或 PulseWidthOption，不再另存可与值不一致的“数据类型”字段。地址与主体长度大端；寄存器地址及普通数值小端；脉宽选项按文档示例为首字节可选标记（00/80）及后三字节大端值。序列号/型号片段保留零字节，不在后端拼接或缓存。模式与报警保留文档定义的低 16 位位图，位解释留给显示业务。

未定义地址/命令/寄存器、非法枚举值、残缺记录和非有限浮点数均拒绝整份业务回包，并通过现有 Handle.logMessage 报告原因；不上传部分结果，下一帧继续解析。Handle 的成帧校验不受这些业务拒绝影响。未来协议新增寄存器时需补充本仓类型映射，不把未知地址冒充已定义枚举。

时间按 RxTime 值传递；C++ 官邸仅保存上述最新绘图缓存，不保存历史或其他状态副本。`Reply` 在原定义内提供 Qt 值类型元信息及只读 values 映射，QML 保存实际显示的非绘图回报；不新增注册文件或后端状态缓存。创建、连接、查询、关闭和析构均在对象所属主线程进行。析构首句执行私有 PreDestruction：先 Handle.stop 等回调退出，再 retiring 和父层释放锁；Qt 上下文销毁撤销尚未交付的回复。锁只在同步 AboutToRelease 中释放；Acquired/Released 的排队通知不参与撤锁，不增加连接代数或阶段缓存。

## QML 官邸与控制

下拉行为统一由 UICore 维护：串口使用 ChoiceField，脉宽/频率使用不带持值确认层的 ChoiceBox。菜单避开选择框，按上下可用空间展开，长列表在面板内滚动；空候选不弹空面板，收到候选后自动恢复。没有为此保存第二份选择状态或改变发令条件。UICore 已采用远端固定版本 5d4ccc1。

- `LaserModule` / `LaserUdpModule` 经共用 LaserPage 继承 UICore 的 ModulePage，左侧只保留种子页的温度/电流/电压趋势，初始范围依次为 0–80 °C、0–5 A、0–30 V；右侧依次为连接、激光状态、激光控制，日志沿用公共页面；不再提供状态查询分区。激光状态使用两行五列：上行为激光输出、模式、脉宽、功率、频率，下行为对应回报值；与下方小字型号、SN 两行保持组间距。后端由附加对象机制按页创建一次，不向顶层借出。没有放大图窗、状态栏、模块选择或 QML 放大状态缓存。
- 连接/断开、设置参数并出光/关光、切换为内控/切换为外控，每对按钮铺满一行并等分可用宽度。ChartCore 的所有非空曲线组均显示图例，包括单曲线场景；已采用 ChartCore 本地固定版本 fa8eb35，电压组现为系统电压与 PZT 两条曲线。
- 脉宽、频率和功率复用波束计划同款 FieldRow，共用 120 像素标签宽度，输入左边缘纵向对齐，脉宽行右侧保留更新按钮。表单独持端口、脉宽选择、频率和功率；功率复用 UICore 的 IntField，校验整数 0..100%，初值 1%，只在点击“设置参数并出光”时提交，编辑本身不发送。功率草稿与设备回报分别表示下次请求和当前状态，不互相覆盖。按 2026-10-29 用户实测，功率读口为 0..255，C++ 保留原值，状态栏以 `原值 × 100 / 255` 显示一位小数：25 为 9.8%，255 为 100.0%。这属于实机读写量程差异，不修改发送值。串口固定 115200/8N1/无流控；选择使用与网卡相同的不可编辑 ChoiceField，只能从页面创建时枚举的列表选择，不提供串口刷新按钮。控制区不因离线或空脉宽列表置灰；离线发送由后端拒绝并报告原因。模式和报警仅按实际回报更新。
- `startEmission(module, width, frequencyKhz, powerPercent, widthNs)` 显式设置参数并出光；当前 QML 固定传种子地址及用户输入功率，C++ 验证 0..100 后原值编码，不按模块改成 100%。V1.3.1 的文字曾描述种子固定功率，但地址 0 的开光示例携带 80%，原厂界面也提供功率调节；用户现已确认当前实机可调，不据旧文字强制覆盖输入。QML 要求使用查询所得的可选脉宽值；频率的实际型号范围仍以设备手册和硬件拒绝为准。脉宽值按协议示例大端，频率和功率小端；没有新增独立的在线调功命令。
- 频率协议以 kHz 为单位：发送 uint32 小端值，寄存器 0x80 同样按 uint32 小端回读，QML 原值显示，不乘除 1000 或取档。RS-1550-300-MINI 手册的重复频率规格为 5/8/10 kHz（可定制），用户已确认 8 kHz 能正确回报。按用户要求，频率菜单只提供 5、8、10 kHz，默认 10，不可编辑；选择仅改变下次显式发送的参数，发送时直接读控件 currentValue，不重复保存草稿。实际频率仍由设备回报更新，即使与所选值不同也原样显示，不反写选择项。
- 状态脉宽按设备实际回报的脉宽号查设备返回的可选列表并显示 ns，不使用控制区待发送选项；编号或列表尚未返回时显示“—”。报警不占状态栏，按实际回报变化写入日志，列出当前报警项及原位图；解除时记录“激光报警已解除”。使用已有回报缓存比较，不另存报警状态；首次正常、重复轮询和无报警字段的包均不刷日志，也不触发补查。型号与 SN 按各寄存器的原始四字符拼接，显示处只去除零填充；在独立两列表单中各占一行，避免频率位数变化挤窄 SN，不截断编号。空状态显示“—”。
- 协议脉宽号为 0..5，共六个槽位，对应寄存器 0x96..0x9B；每槽回报可选标记和实际 ns 值。下拉框初始为空白，不显示占位提示；单位在标签“脉宽（ns）”中，选项只显示数值。仅收到可选且大于零的值后加入，按协议编号排列，不硬编码四档或任何 ns 数值。连接成功自动查询一次全部六槽，也可点击旁边“更新”重查；定时读取和确认补查不带列表。部分回报按编号更新选项，相同回报及普通状态不重建菜单，尽量保留已选编号；不可选项移除，断连清空。发送使用选项自带的原编号和实际值，不将菜单行号当编号。点击出光时才读取当前候选；没有可选项直接失败并提示，不提交命令、不维护可用性状态。查询和关光仍可用协议编号 0。已选草稿不由当前脉宽号回报覆盖。
- `stopEmission(module, width)` 关光；`setControlMode(internal)` 按协议固定地址 0、脉宽号 0。内外控分别用两个按钮直接发令，不另存模式草稿。用户已确认当前型号只有一个通道，已删除光开关控件、参数及 setOpticalChannel 发送入口；底层回复格式兼容保持。没有自动控制联动。
- 种子 B5/B6 确认后查种子状态（含功率），B7 只查模式，B8 仅保留底层解析兼容，页面忽略。种子 B1 直接显示，永不触发查询。非种子回报在 QML 忽略，不更新显示或引起补查。因此定时读取回包不会形成响应式查询循环；空图、过时值也不会启动查询。不缓存待确认发送参数。
- 发送成功只记录“命令已发送”，不改写出光/关光或模式状态。图表的共享历史上提已列入 ChartCore 待办，本轮仍使用完整快照接口。

断开时将种子状态栏的全部回报恢复为空值，同时清空脉宽列表；输入草稿和历史曲线保留。关光不清空状态：空确认仍补查一次，显示只按实际读回值更新。定时器只随连接启停，固定 500 ms，删除轮询开关、间隔和手动状态查询；型号/SN 在连接初查取得。

## 构建与测试

需要 CMake >= 3.28、C++20、Qt 6.11.2（Core/Qml/Quick/GuiPrivate/ShaderTools）、libserialport >= 0.1.1、libpcap >= 1.10.0（Windows 使用兼容 Npcap）和 Boost.CircularBuffer。默认从 HandleCore 远端拉取固定提交 `3470a1d9f3826f4a666b0e53c29c001f0901fbbd`，启用 Serial/Pcap；DeviceCore 固定 `b392e3fec0461ca9412a71f9f49a2a61a0516df0`。界面复用 UICore/ChartCore；当前八通道图表尚未推送，ChartCore 从相邻本地 Git 仓库按完整提交 fa8eb354ba7c216ec4827ea7dfd52d01494d3a19 获取；发布后再切回远端，也可用 `FETCHCONTENT_SOURCE_DIR_LIDAR_CHARTCORE` 指向开发目录。上层已提供目标时直接复用，不依赖 FamilyCore。

Boost 优先复用上层已有的 `Boost::circular_buffer` 目标，或查找已安装的 Boost >= 1.88 CMake 包；否则自动下载 Boost 1.88.0 官方 CMake 归档，并核验 SHA256。仅启用 CircularBuffer 及其必要的头文件依赖，不编译其他 Boost 库、不增加运行时动态库。首次自动下载约 100 MB；离线构建可通过 `FETCHCONTENT_SOURCE_DIR_BOOST` 指向已解压的同版 CMake 归档。

容器使用 [Boost Software License 1.0](https://www.boost.org/LICENSE_1_0.txt)，第三方源码随下载归档保留许可证。容器行为见 [Boost.CircularBuffer 官方说明](https://www.boost.org/doc/libs/1_88_0/doc/html/circular_buffer.html)。这里使用固定容量的 `circular_buffer`，不使用按需分配的 `circular_buffer_space_optimized`。其纯 C++ 头文件也可供后续风廓线和 Pelco-D 复用；本次不修改这两条现有链路。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="Qt安装前缀;libserialport安装前缀"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Windows 按 HandleCore 说明提供 Npcap SDK/导入库并安装运行驱动，测试时将 Qt/bin、libserialport/bin 及 Npcap DLL 目录加到 PATH；Linux 自定义安装 libserialport 时提供其 pkg-config 路径。集成目标为 `Lidar::RayshiningDevice`，静态 QML 插件 `RayshiningDeviceplugin`；如上层已配置 HandleCore，需预先启用其 Serial 和 Pcap 模块。

协议验证覆盖文档七个报文的 CRC/逐字节编码及上交主体、所有两段分割位置、逐字节输入、粘包、垃圾前缀、跨读取帧头、错误头/CRC/帧尾/长度重同步、坏帧内部的有效帧、数据内 WHLS/55、最大帧与环形回绕、超长发送拒绝、读取时刻、连接状态隔离、Handle 创建销毁与 TX 裁决。串口替身验证真实接收链交付的主体、空数据确认、未定义业务字段原样交付、连接销毁后的数据所有权及发送完整帧。独立容器测试只依赖 Boost，验证预留不填满、容量内保留、超出覆盖、多次回绕、移除后再追加、清空后复用，以及只读共享份额的覆盖释放。每个公开头还单独编译。默认测试只用串口/Pcap 替身，不操作实物；另有显式 `qml-tests --live-udp "网卡显示名"` 检查生产 UDP 页面，只查询，断开时按页面规则尝试关光。2026-10-30 的 ARM 桥接实测见 VALIDATION。

## 后续

当前页面按用户实测只使用种子地址，种子调光与读写功率量程已由用户确认；新菜单、换算和发送链使用串口替身及离线页面验证，尚待用户在当前设备上核对新显示。频率菜单按实机支持限定为 5/8/10 kHz，可选脉宽仍只来自设备回报。公开发布只覆盖本仓自有实现。

### SD 电流与 PZT 偏移量：协议依据与接入（2026-10-30）

V1.3.1 协议表未列出这两个测量项；用户提供的原厂 V3.0.48 上位机则有明确读法。其周期查询的 0x31 请求包含下列两个地址，回复按每项“4 字节寄存器地址 + 4 字节值”解析，取值后直接显示，没有用 PA 电流或系统电压推算：

| 测量项 | 寄存器 | 原厂解析 | 单位 |
| --- | --- | --- | --- |
| SD 电流（种子电流） | 0x85 | 小端 IEEE 754 float32 | A |
| PZT 偏移量 | 0x8F | 小端 IEEE 754 float32 | V |

这是原厂软件的互操作依据，尚未验证本台设备对这两个地址的实际回报，不作为厂家对全部型号的协议承诺。只保存自行整理的映射与核查记录，不分发厂商程序、手册或反汇编内容。

已沿现有边界接入：官邸增加枚举、浮点解析、测量查询及最新值缓存；每包结束仍交一份同时间戳的完整快照。0x85/0x8F 各占一个普通小端 32 位查询地址，追加到同一 0x31 包，不单独发两道查询；回复沿用 0xB1 的地址/值记录。ChartCore 的电流组增加 SD，电压组增加 PZT；Handle、串口成帧及 UDP 桥接保持。未回报项保持 NaN，不拿零或其他通道推算值代替。

用户截图里的 PZT 约 2 V，因此共用电压轴改为 0–30 V，以同时显示系统电压和 PZT。电流仍为 0–5 A，约 0.03 A 的 SD 曲线会靠近零线，悬停可读具体数值。显示不缩放测量值，不修改其他曲线和手势。软件收发及绘图验证使用替身与合成数据，实际设备的两个新测量值仍待用户核对。

另发现原厂修改说明 V3.0.45（2026-02-03）注明删除 MCU 温度检测；V3.0.48 的 0x90 回复分支也不再更新温度文本。这与给定协议表不同，后续应核对当前 MCU 曲线的适用性，本轮不擅自删除或重定义。

## 资源阶段通知（2026-11-02）

连接采用 HandleCore 的 `connectionChanged(ResourcePhase)`；主动关闭前在所属线程同步发 `AboutToRelease`，完成事件用于回读现状。页面借出已有 `deviceState` 机制对象，不再保存 isOpen/isLocked/holder 的 QML 转交属性；标签通过连接/锁完成阶段回读，不恢复通用 statusChanged。固定依赖已同步；本轮提交尚未推送，验证使用显式本地源码覆盖。
关光和停表位于同步 `AboutToRelease`：关光由 `LaserDeviceT` 构造时直连该通知发出（2026-11-09 起），覆盖主动断开、换参重连和后端析构，不依赖 QML 页面是否仍在；页面只停表。`Released` 确认仍离线时清空状态/脉宽选项；`Acquired` 确认在线后发首轮合并查询并启动轮询。不以延迟的完成通知撤单或向新连接发送关光。


2026-11-03 验证：Windows Qt 6.11.2 Release、独立头编译与九项协议/解析/命令/串口/UDP/QML 验证 9/9 通过。接口联调使用相邻源码覆盖，新依赖固定为本地提交，尚未推送；未连接实物设备或更新板卡。

## 源码目录（2026-11-03）

公开文件直接放在 `include/`，引用时使用文件名，不再携带原单仓库的业务目录前缀。CMake 目标名称、C++ 类型和 QML 模块名保持不变；使用方须同步更新头文件路径及固定依赖版本。
协议头使用 `LaserProtocol.h`，避免与其他设备的同名协议头冲突；页面仍在 `qml/`。

目录整理验证（2026-11-03）：Windows：公开头独立编译及 CTest 通过；Linux：BridgeCore 引用新路径构建、CTest 4/4 通过。本轮通过本地源码覆盖验证，固定依赖同步更新到本地提交；尚未推送，不代表已验证远端拉取。

## 2026-11-04：设备日志直接接线（用户定）

删除具体设备的 logSource 自引用属性，QML 直接监听现有设备对象的 logMessage/connectionChanged；设备失败日志直接调用继承自 Handle 的信号。协议、收发、重连和关闭顺序不变。 本轮仅本地整理，未推送；Windows 集成验证记录见主程序维护操作。

## 2026-11-04：设备身份与占用查询（用户定）

设备名称/副标题由构造传入 DeviceBase 的公开 const 成员，Qt 通过 MEMBER CONSTANT 直接暴露；占用查询只保留 holder，Qt 用无效 QVariant 表示空闲、字符串表示占用，删除 isLocked 属性。既有连接、重连、收发和取消逻辑保持。

本轮仅本地整理；集成验证记录见主程序 docs/maintenance/validation.md，不推送。


## 2026-11-04：Handle 连接入口统一（用户定）

串口和 UDP 连接适配改用 Handle.open，删除 LaserDeviceT.close 薄转发，直接继承 Handle.close；Qt 必需入口及 isOpen 契约保持，查询、关光和关闭次序不变。

Windows 主程序增量构建和八秒离屏冒烟通过；本仓测试调用已同步，本轮未单独重跑本仓全套测试，不含硬件或 Linux/ARM 验证。 依赖固定到相邻本地提交，尚未推送，联调使用源码覆盖。

串口与 UDP 两个末端共用 LaserDeviceT<HandleT>，业务模板直接继承无需 Collector 的 Device<HandleT>。连接、锁与同步预析构归 Device，激光器自身解析回报、维护遥测并发出信号。

2026-11-05 表单统一（用户定）：激光状态接入公共 ReadoutRow/Readout，型号与 SN 前的 20 像素组间留白保持，脉宽更新按钮和回报格式保持。 公共视觉规格由 UICore 提供，不增加业务状态。Windows 主程序增量构建、八秒离屏冒烟通过；固定依赖在本地更新，暂不推送。


### 2026-11-05 公共视觉与连接布局

串口与网口连接区使用 UICore ConnectionSection，型号/SN 使用紧凑 InfoRow；保留身份区上方 20 像素留白及脉宽更新按钮。查询、回报与绘图不变。 本轮仅本地整理，未推送；Windows 集成验证记录见主程序维护操作。

## 参数三行布局（2026-11-05 用户定）

激光状态首排为型号/SN纵向读数。脉宽、频率、功率为三列，分别按标题、设备回报、输入三行排列，复用UICore ReadoutField。脉宽刷新按钮保留；实际脉宽仍由设备返回列表与回报编号确定，功率回报仍按0..255换算百分比。

所有参数与操作统一归激光状态，删除独立激光控制栏；身份、参数和操作之间用横线分组。激光输出读数与出光/关光成组，模式读数与内控/外控成组。编辑仅更新下一次命令草稿，不下发出光；出光按钮仍提交上方全部参数，提示气泡说明其行为。回报不覆盖草稿，连接查询及关闭行为不变。

验证：Windows Release增量构建、QML专项1/1通过；覆盖三行读数、频率回报不受菜单候选限制、功率编辑完成不出光、脉宽列表及断开清理。未操作实物设备、未推送。

## 表单分隔与提示统一（2026-11-05 用户定）

激光状态的两条横线改用 UICore FormSeparator；分组位置、主题留白、按钮横向排布及所有发令逻辑保持。

验证：Windows 主程序 Release 增量构建、四窗装配和八秒桌面冒烟通过，运行 stderr 为空；UICore CTest 3/3通过。未连接硬件，未推送。
