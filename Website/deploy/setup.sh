#!/bin/sh
set -e

if ! command -v node >/dev/null || [ "$(node -p 'process.versions.node.split(".")[0]')" -lt 24 ]; then
    echo "Installing Node 24..."
    export DEBIAN_FRONTEND=noninteractive
    apt-get update -qq
    apt-get install -y -qq curl xz-utils ca-certificates >/dev/null
    dist=https://nodejs.org/dist/latest-v24.x
    tmp=$(mktemp -d)
    curl -fsSL "$dist/SHASUMS256.txt" -o "$tmp/SHASUMS256.txt"
    file=$(grep -o 'node-v[0-9.]*-linux-x64.tar.xz' "$tmp/SHASUMS256.txt" | head -1)
    curl -fsSL "$dist/$file" -o "$tmp/$file"
    (cd "$tmp" && grep " $file\$" SHASUMS256.txt | sha256sum -c - >/dev/null)
    tar xJf "$tmp/$file" -C /usr/local --strip-components=1
    rm -rf "$tmp"
fi

id ulvesteen >/dev/null 2>&1 || useradd --system --home-dir /var/lib/ulvesteen --shell /usr/sbin/nologin ulvesteen
mkdir -p /opt/ulvesteen /var/lib/ulvesteen
chown ulvesteen:ulvesteen /var/lib/ulvesteen

cat > /etc/systemd/system/ulvesteen.service <<'UNIT'
[Unit]
Description=Ulvesteen website
After=network.target

[Service]
User=ulvesteen
WorkingDirectory=/opt/ulvesteen/app
Environment=NODE_ENV=production PORT=80 HOSTNAME=0.0.0.0 DATA_DIR=/var/lib/ulvesteen
ExecStart=/usr/local/bin/node server.js
Restart=always
AmbientCapabilities=CAP_NET_BIND_SERVICE

[Install]
WantedBy=multi-user.target
UNIT
systemctl daemon-reload
systemctl enable ulvesteen >/dev/null 2>&1
