#!/bin/sh
# Installed in the staged cluster payload, never on the read-only rootfs.
set -eu
cluster=${0%/*}
status=0
/bin/sh "$cluster/boot-register-map.sh" "$@" || status=$?
[ "$status" = 0 ] || exit "$status"

# The map worker may have selected recovery or skipped this boot. Only use
# the immutable release that passed the HMI+ launch gate.
release=${cluster%/cluster}
case "$release" in /vw/hmiplus/releases/*) ;; *) exit 0;; esac
case "${release#/vw/hmiplus/releases/}" in ''|*[!A-Za-z0-9-]*) exit 0;; esac
[ "$(cat /run/hmiplus/release)" = "$release" ] || exit 0
grep -Fqx "allow $release" /run/hmiplus/boot-health.gate || exit 0
[ -f "$cluster/turn-notification.so" ] || exit 0

# Only these MU1940 and MU1988 receivers have the checked read/dispatch ABI.
receiver=/lge/app_rw/smartlink/simplenav/simplenav
hash=$(sha256sum "$receiver")
case "${hash%% *}" in
    925fe647edd907f6efda22a3920f46857e2cdfc114386ec9afc76b6074742db6|\
    f75f8f1926d88e5945e25556a3af661367e31bbb07d6c2611b8ccb773b5cb1cd) ;;
    *) echo 'TURN_NOTIFICATION_SKIPPED unknown SimpleNav'; exit 0;;
esac

unit=simplenav.service
[ "$(systemctl show -p ActiveState "$unit")" = ActiveState=inactive ] || exit 0
case "$(systemctl show -p Environment "$unit")" in *LD_PRELOAD=*) exit 0;; esac
dir=/run/systemd/system/$unit.d
mkdir -p "$dir"
file=$dir/80-hmiplus-turn-notification.conf
tmp=$(mktemp "$dir/.turn-notification.XXXXXX")
trap 'rm -f "$tmp"' EXIT
printf '%s\n' '[Service]' 'RuntimeDirectory=hmiplus-turn-notification' \
    "Environment=LD_PRELOAD=$cluster/turn-notification.so" >"$tmp"
chmod 644 "$tmp"
mv "$tmp" "$file"
# Leave service lifetime and failure policies entirely to the factory.
systemctl daemon-reload || { rm -f "$file"; exit 1; }
