# 自建第一版消息服务

**简体中文** · [English](server.en.md)

一个服务实例对应一台设备。发送端通过 SSH 调用 send，服务端在 SQLite 中排队。设备携带独立密钥通过 HTTPS 获取队首，写入 NVS 后提交 ACK。离线时队列保留，确认后删除正文，仅保留近期回执编号及时间。设备收到不等于人已阅读。

## 1. 准备主机

以下以带 systemd 的 Ubuntu、Python 3.12 和 Nginx 为例。需要自己的域名、已生效的 DNS 和 HTTPS 站点。示例使用 pager.example.com，请全部换为自己的域名。固件内置 ISRG Root X1，服务端须提供能验证到该根的完整证书链。其他 CA 请替换 src/root_ca.h 内的公开根证书，勿放入私钥。

本机准备 Python 3、OpenSSH、PlatformIO。把以下示例写入本机 ~/.ssh/config，按实际情况修改用户名、主机及密钥路径。

```sshconfig
Host repager-host
    HostName pager.example.com
    User ubuntu
    IdentityFile ~/.ssh/id_ed25519
```

先执行 `ssh repager-host` 核对主机身份、验证登录。工具使用批处理模式 SSH。服务端账号需要能非交互执行下面两条特定命令。若需要配置 sudoers，请只授权所需命令，并用 visudo 检查。取得设备密钥的权限仅用于首次配网或重新配网。

```text
sudo -n cat /var/lib/repager/device.key
sudo -n -u repager /opt/repager/server.py send
```

第一条会显示设备密钥，配网脚本会自行读取，不要把它的输出贴到公开位置。消息和密钥在服务器、设备本地按明文存储，HTTPS 保护传输。请使用可信主机和串口，勿提交数据库、配置、密钥或 Flash 转储。

## 2. 安装

在服务器上执行。首次安装脚本创建系统用户 repager、目录 /opt/repager、私有数据目录 /var/lib/repager 和 systemd 服务。已有服务或数据目录时会停止。先检查 18764 未被占用。

```sh
sudo apt update
sudo apt install git python3 nginx curl openssl sudo
git clone https://github.com/baigei0710/RePager.git
cd RePager
sudo sh server/install.sh
sudo install -m 644 server/repager.conf /etc/nginx/snippets/repager.conf
```

在你自己的 Nginx **HTTPS server 块内部**加入一行，保留站点现有证书和其他路由。服务只监听 127.0.0.1，无需对外开放 18764。

```nginx
include /etc/nginx/snippets/repager.conf;
```

```sh
sudo nginx -t && sudo systemctl reload nginx
curl -i https://pager.example.com/repager/v1/next
sudo -u repager /opt/repager/server.py status
```

未带密钥应收到 HTTP 401。404 请检查站点和 include 位置，502 请检查 `sudo journalctl -u repager -n 30`。设备携带密钥时空队列返回 204，有消息返回 200，回执路径为 POST /repager/v1/ack/消息编号。

## 固件域名和配网

回到本机仓库根目录。PowerShell 示例，其他系统用 cp 代替 Copy-Item。

```powershell
Copy-Item src/config.example.h src/config.h
```

编辑 src/config.h，将 REPAGER_HOST 替换为实际域名，只写主机名，不加 https:// 和路径。未创建此文件时固件使用示例域名，只适合本地测试。确认电脑时间正确，手机热点打开 2.4 GHz 兼容模式。

```powershell
pio device list
pio run -t upload --upload-port COM4
python -m pip install pyserial
python tools/provision.py setup COM4 "你的热点名称"
python tools/provision.py status COM4
```

替换 COM4 与热点名，按提示输入 Wi-Fi 密码。脚本从 repager-host 取得密钥，通过 USB 串口下发，设备保存并重启。SETUP 表示尚未配置，WIFI 表示连接中，SYNC 表示同步中，OK 表示最近请求成功，RETRY 会重试。FULL 表示设备无法保存，先读几条消息并检查 NVS。首次校时前显示 --:--。

## 3. 发第一条离线留言

将设备断电。Windows 双击 tools/RePager.cmd 或在本机 PowerShell 执行下列命令。Linux/macOS 也可走第二种方式。

```powershell
./tools/send.ps1 -Text "小林：开机收到这条，就说明离线收信成功了。"
```

```sh
echo '今晚的月亮很好看。' | ssh repager-host 'sudo -n -u repager /opt/repager/server.py send'
```

每条限一行 1～64 个 Unicode 码点。Queued 表示排队成功。服务器执行 `sudo -u repager /opt/repager/server.py status` 应看到 Pending 增加。开机后等待设备联网，检查橙灯和收件箱，再看 Pending 回落和 Last ACK 更新。复位后已存的信应仍在且不会重复。

## 4. 可选天气预报

在服务器仓库根目录操作。先编辑示例副本，填写城市名及十进制度经纬度。默认北京时间 21:00 发次日预报，修改时间时让 JSON 的 at 和 timer 的 OnCalendar 一致。

```sh
cd server/weather
cp weather.example.json weather.json
# 编辑 weather.json 后继续
python3 test_weather.py
sudo install -m 644 weather.py weather.json /opt/repager/
sudo -u repager python3 /opt/repager/weather.py --preview
sudo install -m 644 repager-weather.service repager-weather.timer /etc/systemd/system/
sudo systemctl daemon-reload
sudo systemctl enable --now repager-weather.timer
systemctl list-timers repager-weather.timer
```

预览不发信。任务按预报日期去重，会替换还没投递的旧天气，保留普通消息。数据来自 [Open-Meteo](https://open-meteo.com/)，仅向天气接口查询配置的坐标。使用前请核对其[使用条件](https://open-meteo.com/en/terms)。
