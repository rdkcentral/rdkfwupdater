/*
 * SPDX-License-Identifier: Apache-2.0
 */

#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include <cstdio>
#include <cstring>
#include <unistd.h>
#include <sys/stat.h>

#include "miscellaneous_mock.h"
#include "./mocks/deviceutils_mock.h"
#include "./mocks/interface_mock.h"

extern "C" {
#include "rdkv_cdl.h"
#include "rdkv_upgrade.h"

extern DeviceUtilsMock *g_DeviceUtilsMock;
FwDlInterfaceMock *g_InterfaceMock = nullptr;
extern MockExternal *global_mockexternal_ptr;

DeviceProperty_t device_info = {};
Rfc_t rfc_list = {};
ImageDetails_t cur_img_detail = {};

void getPidStore(const char *, const char *) {}
void setDwnlState(int) {}
}

namespace {

TEST(FirmwareCleanupDownloadTest, UnsafeDestinationRejectedBeforeTransport)
{
    NiceMock<MockExternal> external;
    NiceMock<DeviceUtilsMock> device;
    NiceMock<FwDlInterfaceMock> interface;
    global_mockexternal_ptr = &external;
    g_DeviceUtilsMock = &device;
    g_InterfaceMock = &interface;

    DeviceProperty_t properties = {};
    snprintf(properties.difw_path, sizeof(properties.difw_path), "%s", "/opt/CDL");

    RdkUpgradeContext_t context = {};
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://mock.example/image.bin";
    context.dwlloc = "/tmp/outside.bin";
    context.device_info = &properties;

    void *curl = reinterpret_cast<void *>(1);
    int httpCode = 123;

    EXPECT_CALL(external, doHttpFileDownload(testing::_, testing::_, testing::_, testing::_, testing::_, testing::_)).Times(0);

    EXPECT_NE(downloadFile(&context, &httpCode, &curl), 0);
    EXPECT_EQ(httpCode, 0);

    global_mockexternal_ptr = nullptr;
    g_DeviceUtilsMock = nullptr;
    g_InterfaceMock = nullptr;
}

TEST(FirmwareCleanupDownloadTest, FailedDownloadRemovesImageAndHeaderOnly)
{
    mkdir("/opt/CDL", 0755);

    const char *image = "/opt/CDL/rdkfw009-valid.bin";
    const char *header = "/opt/CDL/rdkfw009-valid.bin.header";
    const char *canary = "/opt/rdkfw009-outside.canary";

    FILE *file = fopen(image, "wb");
    ASSERT_NE(file, nullptr);
    fclose(file);
    file = fopen(header, "wb");
    ASSERT_NE(file, nullptr);
    fclose(file);
    file = fopen(canary, "wb");
    ASSERT_NE(file, nullptr);
    ASSERT_EQ(fwrite("canary", 1, 6, file), 6u);
    fclose(file);

    NiceMock<MockExternal> external;
    NiceMock<DeviceUtilsMock> device;
    NiceMock<FwDlInterfaceMock> interface;
    global_mockexternal_ptr = &external;
    g_DeviceUtilsMock = &device;
    g_InterfaceMock = &interface;

    DeviceProperty_t properties = {};
    snprintf(properties.difw_path, sizeof(properties.difw_path), "%s", "/opt/CDL");
    properties.dev_name[0] = '\0';
    properties.dev_type[0] = '\0';
    properties.maint_status[0] = '\0';

    Rfc_t rfc = {};
    RdkUpgradeContext_t context = {};
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://mock.example/rdkfw009-valid.bin";
    context.dwlloc = image;
    context.immed_reboot_flag = "false";
    context.disableStatsUpdate = const_cast<char *>("yes");
    context.direct_cdn = true;
    context.device_info = &properties;
    context.rfc_list = &rfc;

    ON_CALL(interface, getAppMode()).WillByDefault(testing::Return(APP_BACKGROUND));
    ON_CALL(device, isInStateRed()).WillByDefault(testing::Return(false));
    ON_CALL(external, isDwnlBlock(testing::_)).WillByDefault(testing::Return(0));
    ON_CALL(external, isThrottleEnabled(testing::_, testing::_, testing::_)).WillByDefault(testing::Return(false));
    ON_CALL(external, isOCSPEnable()).WillByDefault(testing::Return(0));
    ON_CALL(external, isIncremetalCDLEnable(testing::_)).WillByDefault(testing::Return(0));
    ON_CALL(device, doCurlInit()).WillByDefault(testing::Return(reinterpret_cast<void *>(1)));
    ON_CALL(device, doStopDownload(testing::_)).WillByDefault(testing::Return());
    ON_CALL(external, doHttpFileDownload(testing::_, testing::_, testing::_, testing::_, testing::_, testing::_))
        .WillByDefault(testing::Invoke([](void *, FileDwnl_t *, MtlsAuth_t *, unsigned int, char *, int *status) {
            *status = 404;
            return 33;
        }));

    void *curl = nullptr;
    int httpCode = 123;
    downloadFile(&context, &httpCode, &curl);

    EXPECT_EQ(access(image, F_OK), -1);
    EXPECT_EQ(access(header, F_OK), -1);

    file = fopen(canary, "rb");
    ASSERT_NE(file, nullptr);
    char contents[7] = {};
    ASSERT_EQ(fread(contents, 1, 6, file), 6u);
    fclose(file);
    EXPECT_STREQ(contents, "canary");

    unlink(image);
    unlink(header);
    unlink(canary);
    global_mockexternal_ptr = nullptr;
    g_DeviceUtilsMock = nullptr;
    g_InterfaceMock = nullptr;
}

} // namespace

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
