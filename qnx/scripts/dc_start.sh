#!/bin/sh
# DualControl - start the services on the QNX target (run as root).
#
#   dc_start.sh            plain mode: kernel-verified identity protects the car
#   dc_start.sh secpol     also launch with security-policy types (image built
#                          with mkqnximage --secpol=secure and a policy that
#                          defines the dc_* types; see README)
#   dc_start.sh slm        launch under SLM, which restarts crashed services
#   dc_start.sh stop       stop everything
#
# Environment: DC_BIN (default /data/dualcontrol/bin), DC_PORT (default 5555)

BIN=${DC_BIN:-/data/dualcontrol/bin}
ETC=${DC_ETC:-/data/dualcontrol/etc}
PORT=${DC_PORT:-5555}
MODE=${1:-plain}

stop_all() {
    # Stop our own SLM instance first (never the system's), so it does not
    # restart the services we are about to stop.
    if [ -f /tmp/dc_slm.pid ]; then
        kill $(cat /tmp/dc_slm.pid) >/dev/null 2>&1
        rm -f /tmp/dc_slm.pid
    fi
    slay -f dc_bridge  >/dev/null 2>&1
    slay -f dc_gate    >/dev/null 2>&1
    slay -f dc_vehicle >/dev/null 2>&1
}

case "$MODE" in
stop)
    stop_all
    echo "DualControl stopped."
    exit 0
    ;;
plain)
    $BIN/dc_vehicle &
    waitfor /dev/name/local/dc_vehicle 5
    $BIN/dc_gate &
    waitfor /dev/name/local/dc_gate 5
    $BIN/dc_bridge -p $PORT &
    ;;
secpol)
    on -T dc_vehicle_t $BIN/dc_vehicle &
    waitfor /dev/name/local/dc_vehicle 5
    on -T dc_gate_t $BIN/dc_gate &
    waitfor /dev/name/local/dc_gate 5
    on -T dc_bridge_t $BIN/dc_bridge -p $PORT &
    ;;
slm)
    if ! which slm >/dev/null 2>&1; then
        echo "slm is not on this image (rebuild with mkqnximage --slm=yes, see README)"
        exit 1
    fi
    slm -V -n /dev/slm-dc $ETC/dualcontrol-slm.xml &
    echo $! > /tmp/dc_slm.pid
    ;;
*)
    echo "usage: dc_start.sh [plain|secpol|slm|stop]"
    exit 1
    ;;
esac

sleep 1
echo "DualControl started ($MODE). AI bridge on TCP port $PORT."
