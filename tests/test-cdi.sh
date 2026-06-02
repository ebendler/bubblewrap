#!/usr/bin/env bash

set -euo pipefail

srcd=$(cd "$(dirname "$0")" && pwd)
. "${srcd}/libtest.sh"

test_count=0
ok () {
    test_count=$((test_count + 1))
    echo ok "$test_count" "$@"
}
done_testing () {
    echo "1..$test_count"
}

if ! "${BWRAP}" --help | grep -q -- '--cdi-device'; then
    echo "1..0 # SKIP CDI support not compiled in"
    exit 0
fi

mkdir -p /tmp/cdi-host-ro /tmp/cdi-host-rw
echo ro > /tmp/cdi-host-ro/value
echo rw > /tmp/cdi-host-rw/value

outer="${BWRAP} --bind / / --bind ${srcd}/fixtures/cdi/etc /etc/cdi --bind ${srcd}/fixtures/cdi/run /var/run/cdi"

${outer} -- "${BWRAP}" --bind / / --tmpfs /tmp --cdi-device nvidia.com/gpu=0 -- \
    sh -c 'test "$CDI_SPEC_LEVEL" = run && test "$NVIDIA_VISIBLE_DEVICES" = 0'
ok "resolves CDI device from standard paths with /var/run priority"

outer_etc="${BWRAP} --bind / / --bind ${srcd}/fixtures/cdi/etc /etc/cdi --tmpfs /var/run/cdi"
${outer_etc} -- "${BWRAP}" --bind / / --tmpfs /tmp --cdi-device nvidia.com/gpu=0 -- \
    sh -c 'test "$(cat /tmp/cdi-container-ro/value)" = ro && test "$(cat /tmp/cdi-container-rw/value)" = rw'
ok "applies CDI mount edits"

${outer} -- "${BWRAP}" --bind / / --tmpfs /tmp --cdi-device nvidia.com/gpu=9 -- true 2>err.txt && {
    echo "expected missing CDI device to fail" >&2
    exit 1
}
assert_file_has_content err.txt "unresolvable CDI device"
ok "missing CDI device fails before command"

outer_unsupported="${BWRAP} --bind / / --bind ${srcd}/fixtures/cdi/unsupported /etc/cdi --tmpfs /var/run/cdi"
${outer_unsupported} -- "${BWRAP}" --bind / / --tmpfs /tmp --cdi-device nvidia.com/gpu=unsupported -- \
    sh -c 'test "$SUPPORTED_EDIT" = 1' 2>unsupported-err.txt
assert_file_has_content unsupported-err.txt "CDI hooks are not executed by bwrap"
assert_file_has_content unsupported-err.txt "CDI netDevices are not supported by bwrap"
assert_file_has_content unsupported-err.txt "CDI additionalGids are not supported by bwrap"
assert_file_has_content unsupported-err.txt "CDI intelRdt is not supported by bwrap"
ok "unsupported CDI edits warn and supported edits apply"

done_testing
