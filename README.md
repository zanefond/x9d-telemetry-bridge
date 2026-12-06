# X9D S.Port Telemetry Bridge (ESP32-C3 SuperMini)

基于 **ESP32-C3 SuperMini** 的 FrSky Taranis X9D Plus（EdgeTX 2.10.7）S.Port 遥测无线桥接器。接收遥控器 AUX 串口输出的 S.Port 遥测数据，通过 **WiFi（Web 实时仪表盘 / TCP / UDP）** 与 **BLE 蓝牙串口（NUS）** 转发到手机。

---

## 功能特性

- **完整 S.Port 解析**：支持 `0x7E` 帧定界、`0x7D` 转义还原与 CRC 校验，解码 RSSI、RxBt、A1/A2、SWR、VFAS、Curr、Cells（单片电芯）、Alt、VSpd、Fuel、GPS（经纬度/高度/地速/航向）、RPM、Tmp1/Tmp2，并保留原始字节透传。
- **串口反相自动探测**：支持关闭（正向，默认）、开启（反相）与 `auto` 模式（3 秒未收到有效帧自动翻转极性并重试）。
- **WiFi AP 模式**（默认热点 `X9D-Telem` / 密码 `12345678`，IP `192.168.4.1`）：
  - **Web 实时仪表盘与设置页（HTTP 80 + WebSocket）**：移动端适配中文界面，约 5 Hz 实时刷新遥测数据，支持网页修改参数并保存至 NVS。
  - **TCP 透传（端口 `5760`）**：原始 S.Port 字节流透传，最多支持 3 个客户端同时连接。
  - **UDP 广播（端口 `5761`）**：向 `192.168.4.255:5761` 广播原始 S.Port 数据（可在网页开关）。
- **BLE 蓝牙（Nordic UART Service）**：设备名 `X9D-Telem`，支持 `text`（每秒一行可读文本，默认）与 `raw`（原始字节流按 MTU 分包）两种输出格式，支持串口指令控制。
- **物理按键切换模式 & 状态指示灯**：支持 BOOT 按键长按切换工作模式，板载 LED 指示遥测接收状态。

---

## 硬件接线

| FrSky X9D Plus (AUX 串口) | ESP32-C3 SuperMini | 说明 |
|---|---|---|
| AUX TX | **GPIO20** (RX) | 遥测镜像信号输入（3.3V TTL） |
| GND | **GND** | 共地连接 |
| （未使用） | GPIO21 (TX) | 预留串口 TX |

> 板载按键与 LED：BOOT 按键为 **GPIO9**（低电平有效），板载蓝色 LED 为 **GPIO8**（低电平点亮）。

## 供电

X9D Plus 电池仓（SD 卡槽旁）的 4 针 JST-PH 2.0 串口通常包含 `GND / VBAT / TX / RX`。

> [!CAUTION]
> 该口的 VBAT 是**未稳压的电池电压**（2S 约 6.0–8.4V，3S 可达 12.6V），**绝对不能直接接 SuperMini 的 5V 引脚**（板载 LDO 最高约 6V）。

推荐方案：
1. **VBAT → 小型降压模块（如 MP1584 / Mini-360，调到 5.0V）→ SuperMini 5V**，GND 共地。
2. 或使用 3.3V 输出的降压模块直接接 SuperMini 的 **3V3** 引脚（跳过板载 LDO）。
3. 调试阶段可直接用 USB-C 供电（此时仍需和遥控器 **GND 共地**）。

> [!WARNING]
> 各批次针脚顺序可能不同，**接线前务必用万用表确认**：开机后测各针对 GND 的电压，VBAT≈电池电压，TX 空闲时约 3.3V（或 0V，若为反相输出）。功耗约 80–150mA（WiFi+BLE 同开），会略微缩短遥控器续航。

## EdgeTX 设置

1. 长按 **MENU** 进入系统菜单 → 翻页到 **HARDWARE（硬件）**。
2. 找到 **Serial port / 串口** → 模式选择 **Telem Mirror（遥测镜像）**。
3. 部分版本有 **Port power / 串口供电** 选项，若用 VBAT 供电请设为 **On**。
4. 确认模型的外置/内置高频头已正常回传遥测（遥测页能看到 RSSI、RxBt）。
5. S.Port 镜像波特率为 **57600 8N1**，固件默认即为 57600；反相设置默认 `auto`，3 秒内未收到有效帧会自动切换极性。

> [!NOTE]
> 若使用 ELRS/CRSF 高频头，镜像出来的是 CRSF 协议（非 S.Port），本固件 v0.1.0 仅解析 S.Port；原始字节依然可以通过 TCP 5760 / UDP 5761 透传，但网页仪表盘不会显示数据。

---

## 固件烧录方法

### 1. 下载固件

前往本仓库的 **GitHub Releases** 或 **GitHub Actions** 构建产物下载：
- **`firmware-merged.bin`**：完整合并固件（包含 Bootloader、分区表、boot_app0 与应用程序），**直接从地址 `0x0` 烧录即可**。
- `firmware.bin`：仅应用程序固件（地址 `0x10000`）。

### 2. 烧录方式一：浏览器在线烧录（推荐，免安装环境）

1. 按住 ESP32-C3 SuperMini 上的 **BOOT** 键不放，再通过 USB 数据线连接电脑（或先插线后按住 BOOT 点按 RST），进入下载模式。
2. 使用 Chrome / Edge 浏览器打开官方 Web 烧录工具：
   [https://espressif.github.io/esptool-js/](https://espressif.github.io/esptool-js/)
3. 点击 **Connect** 选择对应的 USB 串口设备。
4. Flash Address 填入 **`0x0`**，选择下载好的 **`firmware-merged.bin`**。
5. 点击 **Program** 开始烧录，完成后重新上电或按 RST 键重启。

### 3. 烧录方式二：命令行 `esptool.py`

```bash
pip install esptool
esptool.py --chip esp32c3 write_flash 0x0 firmware-merged.bin
```

---

## 手机端使用说明

### WiFi 模式（默认热点 `X9D-Telem`，密码 `12345678`）

1. **实时仪表盘与系统设置**：
   手机连接 WiFi `X9D-Telem` 后，浏览器访问 **`http://192.168.4.1`**，即可查看实时遥测数据并在“系统设置”标签页配置工作模式、波特率、串口反相、WiFi 名称/密码、UDP 广播与 BLE 输出格式。
2. **TCP 原始流客户端**：
   在支持 S.Port TCP 遥测的地面站/App 中连接 `192.168.4.1`，端口 **`5760`**，即可接收原始 S.Port 字节流（同时支持最多 3 个客户端）。
3. **UDP 广播**：
   开启后向 `192.168.4.255:5761` 发送原始 S.Port 数据包。

### BLE 蓝牙模式（设备名 `X9D-Telem`）

使用 Nordic UART Service（Service UUID: `6E400001-B5A3-F393-E0A9-E50E24DCCA9E`）：
- **Android 推荐 App**：**Serial Bluetooth Terminal**（选择 Bluetooth LE 设备 `X9D-Telem`）或 **nRF Connect**
- **iOS 推荐 App**：**nRF Connect** 或 **LightBlue**（订阅 TX 特征 `6E400003` 的 Notify，向 RX 特征 `6E400002` 发送指令）

默认输出为每秒一行的可读文本，例如：
```text
RSSI=85 RxBt=5.1 VFAS=16.4 Curr=12.3 Alt=12.3 VSpd=0.4 Fuel=78 Lat=31.230416 Lon=121.473701 GSpd=15.2
```

**BLE 文本控制指令**（通过 RX 特征发送）：
- `mode wifi` — 切换为仅 WiFi 模式并重启
- `mode ble` — 切换为仅 BLE 模式并重启
- `mode both` — 切换为 WiFi + BLE 双开模式并重启
- `fmt raw` — 切换 BLE 输出为原始 S.Port 字节流（立即生效）
- `fmt text` — 切换 BLE 输出为每秒一行文本（立即生效）
- `status` — 查询当前运行模式、波特率、反相状态及帧统计

---

## 模式切换与指示灯说明

- **默认模式**：`WiFi + BLE` 双开。
- **按键切换**：长按板载 **BOOT** 键（GPIO9）**超过 2 秒**，模式按 `WiFi -> BLE -> WiFi+BLE` 循环切换，保存至 NVS 并自动重启。
- **LED 指示灯（GPIO8）**：
  - **慢闪**（每 1.5 秒闪烁一次）：当前未收到有效 S.Port 遥测帧
  - **快闪**：正在接收有效 S.Port 遥测帧
  - **快闪 3 次**：按键切换模式成功，即将重启
- **USB 串口调试日志**：插上电脑 USB 可在 `115200` 波特率串口监视器中看到每 5 秒打印一次当前模式、IP、BLE 状态与帧统计。

---

## 常见问题排查

1. **一直慢闪，收不到遥测数据（或 `crcErr` 很高）**：
   - 检查接线是否将遥控器 AUX **TX** 接到 ESP32-C3 的 **GPIO20（RX）**，并确认 **GND 共地**。
   - 检查遥控器 AUX 串口是否已设为 `Telemetry Mirror`、波特率是否为 `57600`。
   - 若直接接在外部反相 S.Port 总线上，请在网页设置中将“串口信号反相”设为 **开启** 或 **自动探测 (3s)**。
2. **手机连上 WiFi 后无法打开 `192.168.4.1`**：
   - 部分手机在检测到 WiFi 无外网时会自动切回移动数据或拒绝访问内网地址，请在手机弹窗提示“当前 WLAN 不可上网”时选择 **保持连接**，或暂时关闭手机蜂窝数据后重试。
3. **修改了 SSID / 密码后忘记或无法连接**：
   - 可以通过 BLE 串口发送 `mode wifi` / `status` 检查，或通过 USB 重新烧录固件（或擦除 Flash 后重烧）。
4. **BLE 蓝牙搜不到 `X9D-Telem`**：
   - 确认当前模式不是“仅 WiFi”（长按 BOOT >2 秒可切换模式）；在 Android 上需授予蓝牙与定位权限，并通过 BLE 专用 App（如 Serial Bluetooth Terminal 的 BLE 标签页）而非系统蓝牙设置配对。
