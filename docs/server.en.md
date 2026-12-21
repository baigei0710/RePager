# Host a RePager mailbox

[简体中文](server.md) · [English home](../README.en.md) · [Hardware guide](build-v1.en.md)

Run one mailbox per device. A sender submits a message over SSH. The server queues it in SQLite. The pager fetches the oldest message over HTTPS with a device token, saves it in nonvolatile storage and acknowledges it. The server then removes the body and retains a short history of delivery IDs and times. The sender cannot tell whether someone opened the message.

## 1. Prepare a host

These steps assume Ubuntu with systemd, Python 3.12, Nginx, a working DNS name and an existing HTTPS site. Replace pager.example.com with your domain. The device trusts ISRG Root X1. Serve the complete certificate chain. If using another CA, replace the public root certificate in src/root_ca.h. Never put a private key there.

Install Python 3, OpenSSH and PlatformIO on the computer you will use to flash the board. Add an entry to ~/.ssh/config and adjust the host, user and key path.

```sshconfig
Host repager-host
    HostName pager.example.com
    User ubuntu
    IdentityFile ~/.ssh/id_ed25519
```

Verify the host identity and sign in with `ssh repager-host` once. The scripts use SSH in batch mode. The remote account needs permission to run the following specific commands without an interactive sudo prompt. Limit any sudoers rules to what you need and check them with visudo.

```text
sudo -n cat /var/lib/repager/device.key
sudo -n -u repager /opt/repager/server.py send
```

The provisioning script reads the key for you. Running the first command by hand prints it. Do not share the output. Only a provisioning account needs this permission. HTTPS protects traffic in transit. Message bodies and credentials are stored locally without application-level encryption. Use a trusted host and USB connection. Keep databases, keys, local configuration and flash dumps out of Git.

## 2. Install the service

On the server, check that TCP port 18764 is free. The first-install script creates a repager system account, /opt/repager, a private /var/lib/repager directory and a systemd service. It stops if the service file or data directory already exists.

```sh
sudo apt update
sudo apt install git python3 nginx curl openssl sudo
git clone https://github.com/baigei0710/RePager.git
cd RePager
sudo sh server/install.sh
sudo install -m 644 server/repager.conf /etc/nginx/snippets/repager.conf
```

Add this line **inside the HTTPS server block** for your domain. Keep your certificate and other routes intact. The service listens on loopback only. Keep port 18764 private.

```nginx
include /etc/nginx/snippets/repager.conf;
```

```sh
sudo nginx -t && sudo systemctl reload nginx
curl -i https://pager.example.com/repager/v1/next
sudo -u repager /opt/repager/server.py status
```

Expect HTTP 401 without a token. For 404 check the server block and include path. For 502 run `sudo journalctl -u repager -n 30`. Authenticated requests return 204 for an empty queue or 200 for a pending message. The device acknowledges with POST /repager/v1/ack/{id}.

## Firmware and Wi-Fi

From the repository root on your computer, run the following in PowerShell. On Linux or macOS use cp instead of Copy-Item.

```powershell
Copy-Item src/config.example.h src/config.h
```

Set REPAGER_HOST in src/config.h to your hostname without a scheme or path. The fallback example domain is useful for a local build only. Check your computer’s clock and enable a 2.4 GHz network. For an iPhone hotspot, enable Maximize Compatibility.

```powershell
pio device list
pio run -t upload --upload-port COM4
python -m pip install pyserial
python tools/provision.py setup COM4 "Your Wi-Fi name"
python tools/provision.py status COM4
```

Use your actual port and SSID. Close any serial monitor first. Enter the Wi-Fi password at the prompt. The script retrieves the device token from repager-host and provisions the board over USB. The device saves its settings and reboots.

| Screen | Meaning |
| --- | --- |
| SETUP | Waiting for provisioning |
| WIFI / SYNC | Joining Wi-Fi or synchronizing |
| OK | Last mailbox request succeeded |
| RETRY | The device will try again |
| FULL | Local save failed. Open unread mail to make room and check NVS if it persists |
| --:-- | Waiting for network time |

## 3. Test offline delivery

Power off the pager. On Windows double-click tools/RePager.cmd or run this from PowerShell.

```powershell
./tools/send.ps1 -Text "If you can read this, offline delivery worked."
```

On Linux or macOS you can use SSH directly.

```sh
echo 'Look up at the moon tonight.' | ssh repager-host 'sudo -n -u repager /opt/repager/server.py send'
```

Use one line of 1–64 Unicode code points. Queued means the server accepted the note. Run `sudo -u repager /opt/repager/server.py status` on the server and check that Pending increased. Turn the device on. Watch for the amber LED and the new message, then check that Pending decreased and Last ACK changed. Reset the board and confirm the note appears only once.

## 4. Optional forecast

Run these steps in the server checkout. Edit the copied JSON file with your city name and coordinates in decimal degrees. The default timer sends tomorrow’s forecast at 21:00 China time. If you change it, keep the JSON at field and the timer’s OnCalendar in sync.

```sh
cd server/weather
cp weather.example.json weather.json
# Edit weather.json before continuing
python3 test_weather.py
sudo install -m 644 weather.py weather.json /opt/repager/
sudo -u repager python3 /opt/repager/weather.py --preview
sudo install -m 644 repager-weather.service repager-weather.timer /etc/systemd/system/
sudo systemctl daemon-reload
sudo systemctl enable --now repager-weather.timer
systemctl list-timers repager-weather.timer
```

Preview does not enqueue mail. The job submits one forecast per target date and replaces older undelivered forecasts while preserving personal messages. It queries [Open-Meteo](https://open-meteo.com/) using the configured coordinates. Check the provider’s [terms](https://open-meteo.com/en/terms) before use.
