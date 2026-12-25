#!/bin/bash
# Run as the signed-in user. Only retiring the old system helper needs sudo.
set -euo pipefail
source_app="${1:?Pass the built OPDTouchControl.app}"
here="$(cd "$(dirname "$0")" && pwd)"
user_id="$(id -u)"
[[ "$user_id" -ge 500 && "$user_id" = "$(stat -f %u /dev/console)" ]]
domain="gui/$user_id"
label=org.unixnu.opd-touch-ui
agents="$HOME/Library/LaunchAgents"
app=/Applications/OPDTouchControl.app
legacy=/Applications/TB710FUControls.app
widget=Contents/PlugIns/OPDTouchControlWidget.appex
registration=/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister
helper=/usr/local/bin/tb710fu-autorotate
check_id() {
    [[ ! -L "$1" && "$(plutil -extract CFBundleIdentifier raw "$1/Contents/Info.plist")" = "$2" ]]
}
check_id "$source_app" org.unixnu.OPDTouchControl
check_id "$source_app/$widget" org.unixnu.OPDTouchControl.Widget
[[ -s "$source_app/$widget/Contents/Resources/Metadata.appintents/extract.actionsdata" ]]
codesign --verify --deep --strict "$source_app"
[[ ! -e "$app" ]] || check_id "$app" org.unixnu.OPDTouchControl
[[ ! -e "$legacy" ]] || check_id "$legacy" com.tb710fu.controls
[[ -w /Applications && ! -L "$app" && ! -L "$legacy" ]]
[[ ! -e "/Library/LaunchAgents/$label.plist" ]] || { echo "System agent already owns $label" >&2; exit 1; }
mkdir -p "$agents" "$HOME/Library/Application Support/OPDTouchControl"
backup="$(mktemp -d "$HOME/Library/Application Support/OPDTouchControl/previous.XXXXXXXX")"
echo "Backup $backup"
ditto "$source_app" "$backup/staged.app"
codesign --verify --deep --strict "$backup/staged.app"
plutil -lint "$here/$label.plist"
if [[ -f "$agents/$label.plist" ]]; then cp -p "$agents/$label.plist" "$backup/$label.plist"; fi
rollback() {
    trap - ERR
    set +e
    launchctl bootout "$domain/$label" 2>/dev/null || true
    if [[ ! -d "$backup/staged.app" && -d "$app" ]]; then
        pluginkit -r "$app/$widget"
        mv "$app" "$backup/failed.app"
    fi
    if [[ -d "$backup/OPDTouchControl.app" ]]; then mv "$backup/OPDTouchControl.app" "$app"; fi
    if [[ -d "$app" ]]; then
        "$registration" -f "$app"
        [[ ! -d "$app/$widget" ]] || pluginkit -a "$app/$widget"
    fi
    if [[ -f "$backup/$label.plist" ]]; then
        cp -p "$backup/$label.plist" "$agents/$label.plist"
        launchctl bootstrap "$domain" "$agents/$label.plist"
    elif [[ -f "$agents/$label.plist" ]]; then
        mv "$agents/$label.plist" "$backup/new.plist"
    fi
}
trap rollback ERR
launchctl bootout "$domain/$label" 2>/dev/null || true
if [[ -d "$app" ]]; then mv "$app" "$backup/OPDTouchControl.app"; fi
mv "$backup/staged.app" "$app"
install -m 644 "$here/$label.plist" "$agents/$label.plist"
"$registration" -f "$app"
pluginkit -a "$app/$widget"
launchctl bootstrap "$domain" "$agents/$label.plist"
ready=0
for ((i=0; i<20; ++i)); do
    sleep 1
    pid="$(launchctl print "$domain/$label" 2>/dev/null | awk '$1=="pid" && $2=="=" {print $3; exit}' || true)"
    if [[ "$pid" =~ ^[1-9][0-9]*$ && "$pid" = "$(plutil -extract publisherPID raw /tmp/opd2515_control_state.json 2>/dev/null)" ]] &&
       plutil -extract keepAwake raw /tmp/opd2515_control_state.json >/dev/null 2>&1 &&
       pluginkit -m -v -i org.unixnu.OPDTouchControl.Widget | grep -F "$app/$widget" >/dev/null; then
        ready=1
        break
    fi
done
test "$ready" = 1
trap - ERR

# Retire both redundant jobs only after the replacement reports state.
for job in com.tb710fu.controls.app com.tb710fu.autorotate; do
    launchctl bootout "$domain/$job" 2>/dev/null || true
    if launchctl print "$domain/$job" >/dev/null 2>&1; then echo "$job still loaded" >&2; exit 1; fi
    if [[ -f "$agents/$job.plist" ]]; then mv "$agents/$job.plist" "$backup/"; fi
done
if [[ -d "$legacy" ]]; then
    pluginkit -r "$legacy/Contents/PlugIns/TB710FUControlsWidget.appex" || true
    "$registration" -u "$legacy" || true
    mv "$legacy" "$backup/TB710FUControls.retired"
fi
if [[ -f "$helper" ]]; then
    cp -p "$helper" "$backup/"
    if [[ -t 0 ]]; then sudo /bin/rm "$helper"; else sudo -S /bin/rm "$helper"; fi
fi
echo "OPDTouchControl installed"
