#!/bin/sh
set -eu
cd "$(dirname "$0")"
test ! -e /etc/systemd/system/repager.service
test ! -e /var/lib/repager
id repager >/dev/null 2>&1 || useradd --system --home-dir /var/lib/repager --shell /usr/sbin/nologin repager
install -d -m 700 -o repager -g repager /var/lib/repager
install -d /opt/repager
install -m 755 server.py /opt/repager/server.py
sudo -u repager sh -c 'umask 077; openssl rand -hex 32 > /var/lib/repager/device.key'
cat > /etc/systemd/system/repager.service <<'UNIT'
[Unit]
Description=RePager mailbox
After=network.target
[Service]
User=repager
ExecStart=/usr/bin/python3 /opt/repager/server.py serve
Restart=on-failure
UMask=0077
ProtectSystem=strict
ReadWritePaths=/var/lib/repager
ProtectHome=yes
PrivateTmp=yes
NoNewPrivileges=yes
[Install]
WantedBy=multi-user.target
UNIT
systemctl daemon-reload
systemctl enable --now repager
sleep 1
test "$(curl -s -o /dev/null -w '%{http_code}' http://127.0.0.1:18764/repager/v1/next)" = 401
systemctl is-active repager
