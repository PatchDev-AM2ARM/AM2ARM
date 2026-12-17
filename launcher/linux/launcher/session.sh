#!/bin/sh
# route.py passes the resolved display environment to this whole session.
set -eu
rt=${AM2ARM_RUNTIME_DIR:?}
app=$(dirname -- "$rt")
card=${SDCARD_PATH:?}
frontend=${AM2ARM_FRONTEND:?}
backend=${AM2ARM_DISPLAY_PATH:?}
mode=$1
shift
loader="$rt/core/ld-linux-aarch64.so.1"
libs="$rt/core:$rt/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
printf 'Display path: %s\n' "$backend"
case "$backend" in
    ports) ;;
    direct)
        case "$frontend" in
            spruce|ports|tools)
                case "${AM2ARM_DEVICE_PROFILE:-}" in
                    g350|rg351p)
                        # AmberELEC keeps its Pulse session in the firmware home.
                        # Resolve it before redirecting GameMaker's saves to the card.
                        if [ -z "${PULSE_SERVER:-}" ]; then
                            server=$(LC_ALL=C timeout 3 pactl info 2>/dev/null | sed -n 's/^Server String: //p')
                            if [ -n "$server" ]; then export PULSE_SERVER="$server"; fi
                        fi
                        cookie="${XDG_CONFIG_HOME:-${HOME:-/storage}/.config}/pulse/cookie"
                        if [ -z "${PULSE_COOKIE:-}" ] && [ -r "$cookie" ]; then
                            export PULSE_COOKIE="$cookie"
                        fi
                        ;;
                esac
                portable_home="$app/state/home"
                if [ "$mode" = auto ]; then
                    portable_home="$card/AM2ARM-data/home"
                    for older in "$card/AM2ARM/state/home" "${AM2ARM_PORTS_DIR:-$card/ports}/AM2ARM/state/home"; do
                        if [ -d "$older/.config" ]; then portable_home=$older; break; fi
                    done
                fi
                export HOME="$portable_home"
                mkdir -p "$HOME"
                export XDG_CONFIG_HOME="$HOME/.config" XDG_DATA_HOME="$HOME/.local/share"
                ;;
        esac
        ;;
    *) exit 1 ;;
esac
bundled_python() {
    "$loader" --library-path "$libs" "$rt/python/usr/bin/python3.11" "$@"
}
if [ "$mode" = auto ]; then
    export AM2ARM_FIRST_RUN=1
    unset AM2ARM_RESET_PROMPT
    target=
    if [ "${1:-}" = --setup ]; then
        shift
        bundled_python "$rt/first_run.py" setup
    else
        if [ "${AM2ARM_RESUME+x}" = x ]; then
            target=$AM2ARM_RESUME
        else
            target=$(bundled_python "$rt/first_run.py" resume)
        fi
        if [ "$target" = reset ]; then
            export AM2ARM_RESET_PROMPT=1
            target=
        fi
    fi
    unset AM2ARM_RESUME
    if [ -z "$target" ]; then
        echo 'Opening the edition menu.'
        AM2ARM_SINGLE_SCREEN=$(bundled_python "$rt/first_run.py" screens "$backend")
        export AM2ARM_SINGLE_SCREEN
        if [ "$backend" = ports ]; then
            /bin/sh "$app/patcher/launch.sh" || exit $?
        else
            bundled_python "$rt/nextui_session.py" patcher || exit $?
        fi
        target=$(bundled_python "$rt/first_run.py" selected)
        if [ -z "$target" ]; then echo 'No completed installation selected.'; exit 1; fi
    else
        echo 'Opening the last played edition.'
    fi
    export AM2ARM_PLAY_DIR="$target"
    unset AM2ARM_RESET_PROMPT
    mode=game
fi
if [ "$backend" = direct ]; then
    status=0
    bundled_python "$rt/nextui_session.py" "$mode" || status=$?
    if [ "$mode" = game ] && [ "$status" -eq 78 ]; then
        export AM2ARM_DISPLAY_NOTICE=westonpack
        if [ "${AM2ARM_FETCH_DISPLAY:-}" = 1 ] && [ "${AM2ARM_FIRST_RUN:-}" = 1 ]; then
            bundled_python "$rt/nextui_session.py" patcher || exit $?
            unset AM2ARM_DISPLAY_NOTICE
            bundled_python "$rt/nextui_session.py" game
            exit $?
        fi
        bundled_python "$rt/nextui_session.py" patcher || :
    fi
    exit "$status"
elif [ "$mode" = game ]; then
    # The Ports game launcher uses the firmware's python3.
    unset PYTHONPATH PYTHONHOME PYTHONPYCACHEPREFIX
    export PYTHONDONTWRITEBYTECODE=1
    unset AM2ARM_PROGRAM_CACHE
    cache="$card/AM2ARM-data/graphics-cache"
    if [ ! -e "$card/AM2ARM-data/disable-startup-cache.txt" ] &&
       [ ! -L "$cache" ] && mkdir -p "$cache" 2>/dev/null; then
        export AM2ARM_PROGRAM_CACHE="$cache"
    fi
    exec /bin/sh "${AM2ARM_PLAY_DIR:-${AM2ARM_PORTS_DIR:?}/AM2ARM Standard}/launch.sh" "$@"
fi
exec /bin/sh "$app/patcher/launch.sh" --output "${AM2ARM_PORTS_DIR:-$card/ports}" "$@"
