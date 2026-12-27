# RePager

**简体中文** · [English](README.en.md)

**由于到期末了，要专注复习所以暂时停在第一版，并且需要一些时间想一想这个项目应该怎么做成一个有意义的东西，而不仅是模拟一个已经过时的东西**
**早期版本,多由AI辅助开发**

**一台基于 ESP32-S3 的中文 Wi-Fi 传呼机。** 每条消息最多 64 个字。有人给你留言时，橙色的小灯闪三下，然后慢慢呼吸。转动旋钮选信，按下去，读完再收起来。

![RePager 第一版面包板实物，横屏正在显示一条离线留言，右侧橙色提示灯点亮](docs/repager-v1.jpg)

*第一版实物。拍照后固件增加了北京时间和粗体正文，阅读页现在能显示三行。*

[复现第一版](docs/build-v1.md) · [部署消息服务](docs/server.md) · [MIT 许可](LICENSE)

## 为什么做它

想把等待和收信的仪式感留在一件小东西上。手机不用接收推送，关机时消息在服务器里等你。开机连上 Wi-Fi，收到的留言会保存在设备上。

## 第一版能做什么

| 功能 | 行为 |
| --- | --- |
| 云端收件 | 电脑通过 SSH 投递，设备空闲时约每 15 秒通过 HTTPS 取信。写入本地后才回执，回执表示已送达 |
| 本地阅读 | 保存 12 条，满时优先替换最早的已读消息。全未读时新消息继续在云端等待 |
| 操作 | 旋转选信，短按打开，旋转翻行，短按或长按返回。收件箱长按约 0.65 秒打开菜单 |
| 提醒 | 未读呼吸灯、LED 亮度和屏幕明暗设置，参数掉电保存 |
| NFC | 手机写入单条 UTF-8 NDEF 文本，设备在 NFC 页显示。手机也可以读回标签里的文本 |
| 时间与天气 | 联网校准北京时间。可选服务器定时任务，每晚 21:00 发次日预报 |

这是 USB 供电的单设备面包板原型。云端收件依赖自建服务。当前固件没有滚轮打字回信、手机推送或 NFC 自动转发上云。摄像头、SD 卡和电池管理未启用。

## 从哪里开始

1. 按 [接线表](docs/build-v1.md) 接上屏幕、编码器、LED 和 NFC。可以先不搭服务器，通电验证菜单和 NFC。
2. 在装有 PlatformIO 的终端运行以下命令。首次编译会下载依赖。

```sh
git clone https://github.com/baigei0710/RePager.git
cd RePager
pio run
```

3. 按 [服务端指南](docs/server.md) 部署自己的邮箱，配置域名、烧录、配网，然后在设备关机时发送第一条留言。

## 仓库结构

- [src/main.cpp](src/main.cpp) 管屏幕、滚轮、指示灯和 NFC，[src/cloud.h](src/cloud.h) 管配网、校时、收件和持久化。
- [server](server) 包含 Python 标准库服务、SQLite 队列、Nginx 片段和可选天气任务。
- [tools](tools) 包含串口配网脚本和 Windows 发送工具。

## 许可与来源

本项目原创代码和文档按 [MIT](LICENSE) 发布。第三方依赖沿用各自许可，包括 [Adafruit GFX](https://github.com/adafruit/Adafruit-GFX-Library)、[ST7789 驱动](https://github.com/adafruit/Adafruit-ST7735-Library)、[U8g2 for Adafruit GFX](https://github.com/olikraus/U8g2_for_Adafruit_GFX) 和文泉驿点阵字体。分发编译固件时请核对所含字体及库的授权。公开信任锚来自 [ISRG Root X1](https://letsencrypt.org/certificates/)。天气数据来自 [Open-Meteo](https://open-meteo.com/)，按 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) 翻译、取整并缩写。
