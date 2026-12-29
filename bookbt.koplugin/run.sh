#!/bin/sh
cd /mnt/us/koreader/plugins/bookbt.koplugin || exit 1
umask 077
tmp=$(mktemp -d /tmp/bookbt.XXXXXX) || exit 1
a=0
b=0
awake=0
running() { /sbin/initctl status "$1" | grep -q 'start/running'; }
radio_state() { lipc-get-prop -i com.lab126.btfd BTstate 2>/dev/null; }
before=$(radio_state)
restore() {
    trap - EXIT INT TERM HUP
    bad=0
    for job in btmanagerd acsbtfd; do
        if { [ "$job" = btmanagerd ] && [ "$b" = 1 ]; } || { [ "$job" = acsbtfd ] && [ "$a" = 1 ]; }; then
            /sbin/initctl start "$job" || /sbin/initctl status "$job" | grep -q 'start/running' || bad=1
        fi
    done
    # Upstart can report running before the LIPC service accepts queries.
    if [ "$a$b" != 00 ]; then
        for delay in 1 2 3 4 5 6 7 8; do
            sleep 1
            if [ "$b" = 1 ] && ! running btmanagerd; then continue; fi
            if [ "$a" = 1 ] && ! running acsbtfd; then continue; fi
            after=$(radio_state)
            if [ -z "$before" ] || [ "$after" = "$before" ]; then break; fi
        done
        if [ "$a" = 1 ] && ! running acsbtfd; then bad=1; fi
        if [ "$b" = 1 ] && ! running btmanagerd; then bad=1; fi
        if [ "$bad" = 0 ] && [ -n "$before" ] && [ "$after" != "$before" ]; then bad=2; fi
        echo "Bluetooth restore result $bad"
    fi
    if [ "$awake" = 1 ]; then
        lipc-set-prop com.lab126.powerd preventScreenSaver 0 || bad=1
    fi
    rm -f "$tmp/bookbt" yes stop
    rmdir "$tmp"
    echo "$bad" > finished
}
trap restore EXIT
trap 'exit 1' INT TERM HUP
problem() { echo "$1" > state; exit 1; }
[ -c /dev/stpbt ] && [ -x /sbin/initctl ] || problem "Missing stpbt or initctl"
[ -w /mnt/us/documents ] || problem "Documents unavailable"
cp bookbt "$tmp/bookbt" && chmod 700 "$tmp/bookbt" || problem "Cannot prepare receiver"
[ ! -f stop ] || problem Stopped
if running acsbtfd; then /sbin/initctl stop acsbtfd || problem "Cannot pause acsbtfd"; a=1; fi
if running btmanagerd; then /sbin/initctl stop btmanagerd || problem "Cannot pause btmanagerd"; b=1; fi
sleep 1
if running acsbtfd || running btmanagerd || pidof acsbtfd || pidof btmanagerd; then problem "Bluetooth still busy"; fi
[ "$a$b" != 00 ] || problem "Enable Bluetooth first"
[ ! -f stop ] || problem Stopped
if [ -x /usr/bin/wmt_cli ]; then
    timeout 10 /usr/bin/wmt_cli bluetooth on || problem "Controller unavailable"
fi
if [ "$(lipc-get-prop com.lab126.powerd preventScreenSaver 2>/dev/null)" = 0 ]; then
    lipc-set-prop com.lab126.powerd preventScreenSaver 1 && awake=1
fi
"$tmp/bookbt"
result=$?
echo "receiver exit $result"
[ "$result" -lt 126 ] || problem "Receiver failed. See bookbt.log"
