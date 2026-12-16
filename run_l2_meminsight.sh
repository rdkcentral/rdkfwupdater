# Copyright 2023 Comcast Cable Communications Management, LLC
# 
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# SPDX-License-Identifier: Apache-2.0
#

export top_srcdir=`pwd`
RESULT_DIR="/tmp/l2_test_report"
mkdir -p "$RESULT_DIR"


# Ensure debug.ini exists and only add the entry once
ls /usr/local/etc | grep -nri "debug.ini"
cp /usr/local/etc/debug.ini /etc/debug.ini
WORKDIR=`pwd`
export ROOT=/usr
export INSTALL_DIR=${ROOT}/local
mkdir -p $INSTALL_DIR
git clone https://github.com/rdkcentral/common_utilities.git
cd common_utilities
git checkout develop
autoreconf -i
./configure  --enable-rdkcertselector --prefix=${INSTALL_DIR} CFLAGS=" -DRDK_LOGGER "
make && make install

cd ../

#Build rdkfwupdater
autoreconf -i
./configure --prefix=${INSTALL_DIR} --enable-rdkcertselector=yes --enable-mountutils=yes --enable-rfcapi=yes CFLAGS="-DRDK_LOGGER -DRDKFW_L2_TEST_BUILD"
make clean
make && make install

# Verify daemon binary was installed
echo ""
echo "Verifying rdkFwupdateMgr installation..."
if [ -f "/usr/local/bin/rdkFwupdateMgr" ]; then
    echo "Daemon binary found: /usr/local/bin/rdkFwupdateMgr"
    ls -lh /usr/local/bin/rdkFwupdateMgr
else
    echo "ERROR: Daemon binary NOT found at /usr/local/bin/rdkFwupdateMgr"
    echo "  Tests will fail - build may have failed"
    exit 1
fi

#./cov_build.sh

# Compile Test binary for mfrutils
cc -o /usr/bin/mfr_util test/functional-tests/tests/mfrutils.c 
if ! cc -std=c11 -Wall -Wextra -Werror -shared -fPIC \
    test/functional-tests/meminsight/standalone.c \
    -o /usr/local/lib/libmeminsight_standalone.so; then
    echo "ERROR: Failed to build libmeminsight_standalone.so"
    exit 1
fi

echo "Verifying meminsight lib and bin  installation..."
if [ -x "/usr/local/bin/meminsight" ] && [ -f "/usr/local/lib/libmeminsight_standalone.so" ]; then
    echo "meminsight bin and libmeminsight_standalone.so are present"
else
    echo "ERROR: meminsight bin or libmeminsight_standalone.so lib is not present"
    ls -lh /usr/local/bin/meminsight
    ls -lh /usr/local/lib/libmeminsight_standalone.so
    exit 1
fi

export ENABLE_MEMINSIGHT_STANDALONE=true
export MEMINSIGHT_BIN=/usr/local/bin/meminsight
export MEMINSIGHT_LIBRARY=/usr/local/lib/libmeminsight_standalone.so
export MEMINSIGHT_OUTPUT="${MEMINSIGHT_OUTPUT:-/tmp/meminsight-reports}"

rbuscli setv Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.SWDLSpLimit.Enable boolean true
rbuscli setv Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.SWDLSpLimit.TopSpeed int 1280000
rbuscli setv Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Identity.DbgServices.Enable boolean true
rbuscli setv Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.SWDLDirect.Enable boolean false
unset RDKFW_FORCE_DIRECTCDN
cp test/functional-tests/tests/rc-proxy-params.json /tmp/rc-proxy-params.json

# ========================================
# Start D-Bus System Daemon (Required for D-Bus tests)
# ========================================

#mkdir -p /etc/dbus-1/system.d
#cp test/functional-tests/tests/org.rdkfwupdater.Service.conf /etc/dbus-1/system.d/
#pkill -HUP dbus-daemon 2>/dev/null || true
#sleep 1

#echo ""
#echo "Starting D-Bus system daemon..."

#if ! pgrep -x "dbus-daemon" > /dev/null; then
#    mkdir -p /run/dbus
#    dbus-daemon --system --fork
#    sleep 2

#    if pgrep -x "dbus-daemon" > /dev/null; then
#        echo " D-Bus daemon started successfully"
#    else
#        echo "ERROR: Failed to start D-Bus daemon"
#        echo "  D-Bus tests will fail!"
#    fi
#else
#    echo "D-Bus daemon already running"
#fi


echo ""
echo "=========================================="
echo "Running L2 Integration Tests"
echo "=========================================="
echo ""


rbuscli setv Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.SWDLDirect.Enable boolean false
unset RDKFW_FORCE_DIRECTCDN

# ========================================
# PHASE 1: Standard Certificate Tests (client.p12)
# ========================================

echo "[Phase 1/3] Running standard tests with normal certificates..."
echo "Running existing image download tests..."
pytest --json-report --json-report-file $RESULT_DIR/rdkfwupdater_image_tests.json \
    test/functional-tests/tests/test_imagedwnl.py \
    test/functional-tests/tests/test_imagedwnl_error.py
L2_STATUS=$?

MEMINSIGHT_SUMMARY="$RESULT_DIR/meminsight-summary.md"
echo "Generating MemInsight summary report..."
if python3 "$top_srcdir/test/functional-tests/meminsight/summarize_reports.py" \
    "$MEMINSIGHT_OUTPUT" -o "$MEMINSIGHT_SUMMARY"; then
    echo "MemInsight summary report: $MEMINSIGHT_SUMMARY"
else
    echo "ERROR: Failed to generate MemInsight summary report"
    if [ "$L2_STATUS" -eq 0 ]; then
        L2_STATUS=1
    fi
fi

#    test/functional-tests/tests/test_certbundle_dwnl.py \
#    test/functional-tests/tests/test_peripheral_imagedwnl.py

#rbuscli setv Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.SWDLDirect.Enable boolean true
#export RDKFW_FORCE_DIRECTCDN=true

#echo "Running DirectCDN image download tests..."
#pytest --json-report --json-report-file $RESULT_DIR/rdkfwupdater_dcdn_image_tests.json \
#    test/functional-tests/tests/test_DCDN_imagedwnl.py \
#    test/functional-tests/tests/test_DCDN_imagedwnl_error.py \
#    test/functional-tests/tests/test_DCDN_certbundle_dwnl.py \
#    test/functional-tests/tests/test_DCDN_peripheral_imagedwnl.py

#rbuscli setv Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.SWDLDirect.Enable boolean false
#unset RDKFW_FORCE_DIRECTCDN

echo "=========================================="
echo "L2 Test Results"
echo "=========================================="
echo "Image tests report: $RESULT_DIR/rdkfwupdater_image_tests.json"
echo "MemInsight reports: $MEMINSIGHT_OUTPUT"
#echo "D-Bus tests report: $RESULT_DIR/rdkfwupdater_dbus_tests.json"
echo "=========================================="
exit "$L2_STATUS"
