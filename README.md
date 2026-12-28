# BTC Pocket · ESP32-S3 口袋机

在一块 1.8 英寸 AMOLED 上看时间、天气和 BTC 行情，也可以按住屏幕与小智对话。基于 [微雪 ESP32-S3-Touch-AMOLED-1.8](https://www.waveshare.net/wiki/ESP32-S3-Touch-AMOLED-1.8) V2，使用 Arduino C++。公开版基于 1.6.4，天气示例设为上海。

![应用菜单与小智交互，验证码为模拟数据](docs/speech.png)

## 日常操作

| 操作 | 效果 |
| --- | --- |
| 轻点表盘时间 | 输入四位密码。主密码进入 BTC 和设置，小智密码单独进入语音助手 |
| 轻点 K 线 | 在 5m、15m、1h、4h 之间循环，自动保存 |
| 设置价格提醒 | 上下限分别用升调和降调提示，已设置时显示金色铃铛 |
| 短按 PWR | 返回表盘并锁定 |
| 长按 BOOT 8 秒 | 进入 Wi-Fi 配网。使用能访问相关服务的 2.4 GHz 网络 |
| 设置页上滑到底 | 点关机，拔掉 USB 后再次确认。按 PWR 开机 |

**提醒只在 BTC 前台工作。** 行情来自 Gate 的 BTC_USDT 永续合约最新成交价，约每 3 秒刷新。退出、锁屏或使用小智时停止行情和提醒。设备不执行交易，无需交易所密钥。

![锁屏与触摸反馈](docs/pin-preview.png)
![关机确认与 USB 供电保护](docs/power.png)

## 开发

- [构建说明与分区限制](docs/BUILD.md) · [入口](BtcPocket/BtcPocket.ino) · [分区表](BtcPocket/partitions.csv)
- Pocket.h 管理页面和输入，Screen.h 绘制界面。Board.h 管理屏幕、电源与传感器。
- PerpNetwork.h 请求行情，WeatherNet.h 请求 Open-Meteo 预报。修改 latitude 和 longitude 可以换城市。表盘城市名是独立的 L_wCity 位图，修改坐标不会自动替换名称。时间按北京时间显示。
- VoiceNet.h、VoiceIO.h 和 VoiceProtocol.h 负责小智连接、采集与播放。语音发往小智云端，首次连接可能需要自行激活。图中验证码仅用于演示。

请勿在 Issue 中附上 Wi-Fi 密码、设备备份、激活码或完整串口日志。四位密码只用于界面访问控制。

## 来源与许可

语音实现参考[微雪小智应用](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.8/tree/main/firmware/brookesia/components/XiaozhiApp)和[小智通信协议](https://github.com/78/xiaozhi-esp32/blob/main/docs/websocket.md)。天气数据由 [Open-Meteo](https://open-meteo.com/) 提供。

[Espressif 音频编解码组件](https://github.com/espressif/esp-adf-libs/tree/d98cd582f0b7dc2b8fb187f898ad98c8dcb5f958/esp_audio_codec)仅限乐鑫产品使用，详见 [EspAudio/LICENSE](EspAudio/LICENSE)。该许可仅适用于对应组件。项目其余部分暂未指定开源许可证。
