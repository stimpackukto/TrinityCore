#!/usr/bin/env bash
# Run on the shared Ubuntu game/web host after updating GameLab.
# sudo bash contrib/fcm/setup-local-fcm.sh esotar
set -euo pipefail
set +x
umask 077
world=${1:?Specify the worldserver Unix account}
web=www-data
key=/etc/trinity-fcm.env
api=/var/www/gamelab/api/community/fcm/send_category.php
[[ $EUID == 0 ]] || { echo 'Run with sudo.' >&2; exit 1; }
id "$world" >/dev/null
id "$web" >/dev/null
php -l "$api"
grep -q 'HTTP_X_FCM_RECEIPT' "$api" || { echo 'Update GameLab first.' >&2; exit 1; }

if [[ ! -e "$key" && ! -L "$key" ]]; then
    command -v setfacl >/dev/null || { echo 'Install acl first: sudo apt install acl' >&2; exit 1; }
    tmp=$(mktemp /etc/.trinity-fcm.XXXXXX)
    trap 'rm -f "$tmp"' EXIT
    secret=$(openssl rand -hex 32)
    [[ $secret =~ ^[a-f0-9]{64}$ ]]
    printf 'STIMPACK_FCM_SECRET=%s\n' "$secret" > "$tmp"
    unset secret
    setfacl -m "u:$world:r--,u:$web:r--,g::---,o::---" "$tmp"
    ln "$tmp" "$key"
    rm -f "$tmp"
    trap - EXIT
fi
[[ -f "$key" && ! -L "$key" && $(stat -c %u "$key") == 0 ]] || { echo 'Check key ownership.' >&2; exit 1; }
runuser -u "$web" -- test -r "$key"
runuser -u "$world" -- grep -qxE 'STIMPACK_FCM_SECRET=[a-f0-9]{64}' "$key"
# Check the deployed API without sending a message or exposing the secret.
runuser -u "$world" -- sed -n 's/^STIMPACK_FCM_SECRET=\([a-f0-9]\{64\}\)$/X-FCM-Secret: \1/p' "$key" |
    curl -q -fsS --max-time 15 --header @- --data type=auth_check \
        https://stimpack.pe.kr/api/community/fcm/send_category.php |
    php -r '$r=json_decode(stream_get_contents(STDIN), true); exit(($r["authenticated"] ?? false) === true ? 0 : 1);'
echo 'FCM authentication OK (no push sent)'
