#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

SERVER="${1:-root@192.168.1.21}"
SSH=(ssh -o BatchMode=yes "$SERVER")
[ -f "$HOME/.ssh/ulvesteen_deploy" ] && SSH=(ssh -i "$HOME/.ssh/ulvesteen_deploy" -o BatchMode=yes "$SERVER")

echo "==> Building"
npm run build

echo "==> Packing"
rm -rf .deploy
cp -r .next/standalone .deploy
rm -rf .deploy/data .deploy/.env .deploy/.env.production
mkdir -p .deploy/.next
cp -r .next/static .deploy/.next/static
cp -r public .deploy/public

echo "==> Preparing server"
"${SSH[@]}" sh < deploy/setup.sh

echo "==> Uploading"
tar czf - --owner=0 --group=0 -C .deploy . | "${SSH[@]}" '
    set -e
    cd /opt/ulvesteen
    rm -rf app.new && mkdir app.new
    tar xzf - --no-same-owner -C app.new
    chown -R ulvesteen:ulvesteen app.new
    rm -rf app.old
    if [ -d app ]; then mv app app.old; fi
    mv app.new app
    systemctl restart ulvesteen
'
rm -rf .deploy

echo "==> Checking"
host="${SERVER#*@}"
for i in 1 2 3 4 5 6 7 8 9 10; do
    if "${SSH[@]}" 'curl -fsS -o /dev/null http://localhost/' 2>/dev/null; then
        echo "Live at http://$host/"
        exit 0
    fi
    sleep 1
done
echo "The site didn't come up. Logs: ssh $SERVER journalctl -u ulvesteen -n 50" >&2
exit 1
