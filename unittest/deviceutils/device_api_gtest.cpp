/*
 * Copyright 2023 Comcast Cable Communications Management, LLC
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <iostream>
#include <unistd.h>
#include <sys/stat.h>
#include <cerrno>
#include <string>
#include <vector>

#include "../mocks/deviceutils_mock.h"
#include "rdkv_cdl_log_wrapper.h"
extern "C" {
#include "device_api.h"
//#include "common_device_api.h"
//#include "urlHelper.h"
}

#define JSON_STR_LEN        1000

using namespace testing;
using namespace std;
using ::testing::Return;
using ::testing::StrEq;

//DeviceUtilsMock *g_DeviceApiMock = NULL;

extern DeviceUtilsMock *g_DeviceUtilsMock;

class DeviceApiTestFixture : public ::testing::Test {
    protected:
        DeviceUtilsMock mockDeviceUtils;

        DeviceApiTestFixture()
        {
            g_DeviceUtilsMock = &mockDeviceUtils;
        }
        virtual ~DeviceApiTestFixture()
        {
            g_DeviceUtilsMock = NULL;
        }

         virtual void SetUp()
        {
            printf("%s\n", __func__);
        }

        virtual void TearDown()
        {
            printf("%s\n", __func__);
        }

        static void SetUpTestCase()
        {
            printf("%s\n", __func__);
        }

        static void TearDownTestCase()
        {
            printf("%s\n", __func__);
        }
};

TEST(TestGetServerUrlFile, TestName_NULLCheck)
{
    EXPECT_EQ(GetServerUrlFile(NULL, 0, NULL), 0);
}

TEST(TestGetServerUrlFile, TestName_goodurl)
{
    int ret;
    char serverurl[128];
    ret = system("echo \"https://mockserver.com\" > /tmp/swupdate.conf");
    EXPECT_NE(GetServerUrlFile(serverurl, sizeof(serverurl), "/tmp/swupdate.conf"), 0);
    printf("GTEST serverurl=%s\n", serverurl);
    ret = system("rm -f /tmp/swupdate.conf");
}

TEST(TestGetServerUrlFile, TestName_goodurl1)
{
    int ret;
    char serverurl[128];
    ret = system("echo \"https://mock-ser_ver.com\" > /tmp/swupdate.conf");
    EXPECT_NE(GetServerUrlFile(serverurl, sizeof(serverurl), "/tmp/swupdate.conf"), 0);
    printf("GTEST serverurl=%s\n", serverurl);
    ret = system("rm -f /tmp/swupdate.conf");
}

TEST(TestGetServerUrlFile, TestName_filenotpresent)
{
    char serverurl[128];
    EXPECT_EQ(GetServerUrlFile(serverurl, sizeof(serverurl), "/tmp/swupdate1.conf"), 0);
}

/* COMMENTED OUT: GetTimezone is now in common_utilities
TEST_F(DeviceApiTestFixture,TestName_Nullcheck)
{
    EXPECT_EQ(GetTimezone(NULL, NULL, 0), 0);
}

TEST_F(DeviceApiTestFixture,TestName_getdevicepropfail)
{
    int ret;
    char output[8];
    EXPECT_CALL(*g_DeviceUtilsMock, getDevicePropertyData(_, _, _)).Times(1).WillOnce(Return(-1));
    //ret = system("echo \"India\" > /tmp/timeZoneDST");
    EXPECT_EQ(GetTimezone(output, "x86", sizeof(output)), 0);
}
TEST_F(DeviceApiTestFixture,TestName_gettime)
{
    int ret;
    char output[8];
    EXPECT_CALL(*g_DeviceUtilsMock, getDevicePropertyData(_, _, _)).Times(1).WillOnce(Return(0));
    ret = system("echo \"India\" > /tmp/timeZoneDST");
    EXPECT_NE(GetTimezone(output, "x86", sizeof(output)), 0);
    ret = system("rm -f  /tmp/timeZoneDST");
}
//TODO: Need to get json file from device and write some more test case
TEST_F(DeviceApiTestFixture,TestName_gettimesuccess)
{
    int ret;
    char output[8];
    EXPECT_CALL(*g_DeviceUtilsMock, getDevicePropertyData(_, _, _)).Times(1).WillOnce(Return(0));
    ret = system("echo \"IndiaDelhi\" > /tmp/timeZoneDST");
    ret = system("echo \"Delhi\" > /tmp/timeZone_offset_map");
    EXPECT_NE(GetTimezone(output, "x86", sizeof(output)), 0);
    ret = system("rm -f  /tmp/timeZone_offset_map");
    ret = system("rm -f  /tmp/timeZoneDST");
}
TEST_F(DeviceApiTestFixture,TestName_gettimeskydevice)
{
   char expectedData[] = "SKY";
   char output[8];
   EXPECT_CALL(*g_DeviceUtilsMock, getDevicePropertyData(_, _, _))
                .Times(1)
                .WillOnce(Invoke([&expectedData](const char *model, char *data, int size) {
                strncpy(data, expectedData, size - 1);
                data[size - 1] = '\0';  // Ensure null-termination
                return 0;
        }));
    EXPECT_NE(GetTimezone(output, "x86", sizeof(output)), 0);
 
}
TEST_F(DeviceApiTestFixture,TestName_gettimeskydevicearm)
{
   char expectedData[] = "SKY";
   char output[8];
   EXPECT_CALL(*g_DeviceUtilsMock, getDevicePropertyData(_, _, _))
                .Times(1)
                .WillOnce(Invoke([&expectedData](const char *model, char *data, int size) {
                strncpy(data, expectedData, size - 1);
                data[size - 1] = '\0';  // Ensure null-termination
                return 0;
        }));
    EXPECT_NE(GetTimezone(output, "arm", sizeof(output)), 0);
}
*/

TEST_F(DeviceApiTestFixture,TestName_getadditionfw_nullcheck)
{
    EXPECT_EQ(GetAdditionalFwVerInfo(NULL, 0), 0);
}
#if 0
TEST_F(DeviceApiTestFixture, TestName_Success)
{
    char data[64];
    // Instead of v_secure_popen, expect the MFR call:
    EXPECT_CALL(*g_DeviceStatusMock, GetPDRIFileNameUsingMFR(_, _))
        .Times(1)
        .WillOnce([](char* out, size_t sz){
            strcpy(out, "mockpdri.bin");
            return strlen(out);
        });

    // Now call and expect correct result:
    EXPECT_EQ(GetAdditionalFwVerInfo(data, sizeof(data)), strlen("mockpdri.bin"));
    EXPECT_STREQ(data, "mockpdri.bin");
}
#endif
TEST(TestGetPDRIFileName, Test_pdri_Nullcheck)
{
    EXPECT_EQ(GetPDRIFileName(NULL, 0), 0);
}
TEST_F(DeviceApiTestFixture,TestName_bundle_Nullcheck)
{
    EXPECT_EQ(GetInstalledBundles(NULL, 0, "dlCertBundle"), 0);
}
TEST_F(DeviceApiTestFixture, BundleBounds_ZeroCapacityDoesNotWrite)
{
    char output = '#';
    EXPECT_EQ(GetInstalledBundles(&output, 0, "dlAppBundle"), 0u);
    EXPECT_EQ(output, '#');
}

TEST_F(DeviceApiTestFixture, BundleBounds_ExactFitAndRejectsIncompleteEntry)
{
    if (access("/tmp/apps", F_OK) == 0 || access("/tmp/rfc/apps", F_OK) == 0) {
        GTEST_SKIP() << "Requires isolated bundle directories; existing state left untouched";
    }
    ASSERT_EQ(mkdir("/tmp/apps", 0700), 0);
    const char *manifest = "/tmp/apps/rdkfw010_package.json";
    FILE *file = fopen(manifest, "w");
    if (file == NULL) {
        rmdir("/tmp/apps");
        FAIL() << "Cannot create bundle fixture";
    }
    fputs("{\"name\":\"bundle\",\"version\":\"1\"}", file);
    fclose(file);
    char exact[11];
    memset(exact, '#', sizeof(exact));
    EXPECT_EQ(GetInstalledBundles(exact + 1, 9, "dlAppBundle"), 8u);
    EXPECT_STREQ(exact + 1, "bundle:1");
    EXPECT_EQ(exact[0], '#');
    EXPECT_EQ(exact[10], '#');
    char shortBuffer[10];
    memset(shortBuffer, '#', sizeof(shortBuffer));
    EXPECT_EQ(GetInstalledBundles(shortBuffer + 1, 8, "dlAppBundle"), 0u);
    EXPECT_EQ(shortBuffer[1], '\0');
    EXPECT_EQ(shortBuffer[0], '#');
    EXPECT_EQ(shortBuffer[9], '#');
    unlink(manifest);
    rmdir("/tmp/apps");
}

/* readdir() order is unspecified, so every record has the same length and tests assert on length and membership. */
class BundleManifestFixture : public DeviceApiTestFixture {
protected:
    const char *const kDir = "/tmp/apps";
    const size_t kRecordLength = 4;  /* "aa:1" */
    bool created = false;
    std::vector<std::string> manifests;

    void SetUp() override {
        DeviceApiTestFixture::SetUp();
        if (access(kDir, F_OK) == 0 || access("/tmp/rfc/apps", F_OK) == 0) {
            GTEST_SKIP() << "Requires isolated bundle directories; existing state left untouched";
        }
        ASSERT_EQ(mkdir(kDir, 0700), 0);
        created = true;
        for (const char *name : {"aa", "bb", "cc"}) {
            std::string path = std::string(kDir) + "/rdkfw010_" + name + "_package.json";
            FILE *file = fopen(path.c_str(), "w");
            ASSERT_NE(file, nullptr);
            fprintf(file, "{\"name\":\"%s\",\"version\":\"1\"}", name);
            fclose(file);
            manifests.push_back(path);
        }
    }

    void TearDown() override {
        for (const std::string &path : manifests) {
            unlink(path.c_str());
        }
        if (created) {
            rmdir(kDir);
        }
        DeviceApiTestFixture::TearDown();
    }

    /* Guard bytes surround the output so any write outside the capacity is visible. */
    std::string Collect(size_t capacity, size_t *length) {
        std::string raw(capacity + 2, '#');
        *length = GetInstalledBundles(&raw[0] + 1, capacity, "dlAppBundle");
        EXPECT_EQ(raw.front(), '#');
        EXPECT_EQ(raw.back(), '#');
        return raw;
    }

    static bool IsRecord(const std::string &text) {
        return text == "aa:1" || text == "bb:1" || text == "cc:1";
    }
};

/* Run under valgrind --leak-check=full or ASan: the overflowing entry stops output but the remaining nodes must still be freed. */
TEST_F(BundleManifestFixture, BundleBounds_OverflowingSecondEntryKeepsFirstAndFreesRemaining)
{
    size_t length = 0;
    /* Room for one record, a separator and "xx:" but not the version byte. */
    const std::string raw = Collect(9, &length);

    EXPECT_EQ(length, kRecordLength);
    EXPECT_EQ(raw[1 + length], '\0');
    EXPECT_EQ(strlen(raw.c_str() + 1), length);
    EXPECT_TRUE(IsRecord(raw.substr(1, length))) << raw.substr(1, length);
}

TEST_F(BundleManifestFixture, BundleBounds_ExhaustedImmediatelyBeforeSeparator)
{
    size_t length = 0;
    /* One record leaves exactly the terminating byte, so no separator may be written. */
    std::string raw = Collect(kRecordLength + 1, &length);
    EXPECT_EQ(length, kRecordLength);
    EXPECT_EQ(raw[1 + length], '\0');
    EXPECT_TRUE(IsRecord(raw.substr(1, length))) << raw.substr(1, length);

    /* A separator fits but the next record does not, so the separator must be rolled back. */
    raw = Collect(kRecordLength + 2, &length);
    EXPECT_EQ(length, kRecordLength);
    EXPECT_EQ(raw[1 + length], '\0');
    EXPECT_EQ(strlen(raw.c_str() + 1), length);
    EXPECT_TRUE(IsRecord(raw.substr(1, length))) << raw.substr(1, length);
}

TEST_F(BundleManifestFixture, BundleBounds_ExactFitKeepsAllEntriesWithSeparators)
{
    size_t length = 0;
    const size_t expected = 3 * kRecordLength + 2;
    const std::string raw = Collect(expected + 1, &length);
    const std::string output = raw.substr(1, length);

    EXPECT_EQ(length, expected);
    EXPECT_EQ(raw[1 + length], '\0');
    EXPECT_EQ(output[kRecordLength], ',');
    EXPECT_EQ(output[2 * kRecordLength + 1], ',');
    for (const char *record : {"aa:1", "bb:1", "cc:1"}) {
        EXPECT_NE(output.find(record), std::string::npos) << output;
    }
}

TEST_F(DeviceApiTestFixture,TestName_bundle_Success)
{
    int ret;
    char pBundles[400] = {0};
    ret = system("mkdir /tmp/certs;cp ca-store-update-bundle_package.json /tmp/certs/ ");
    EXPECT_NE(GetInstalledBundles(pBundles, sizeof(pBundles), "dlCertBundle"), 0);
    ret = system("rm -rf /tmp/certs/ ");
    printf("BUNDLE = %s\n",pBundles);
}
TEST_F(DeviceApiTestFixture,TestName_bundle_rfcpath)
{
    int ret;
    char pBundles[400] = {0};
    ret = system("mkdir /tmp/rfc;mkdir /tmp/rfc/certs; cp ca-store-update-bundle_package.json /tmp/rfc/certs/ ");
    EXPECT_NE(GetInstalledBundles(pBundles, sizeof(pBundles), "dlCertBundle"), 0);
    ret = system("rm -rf /tmp/rfc/certs/ ");
    ret = system("rm -rf /tmp/rfc/ ");
    printf("BUNDLE = %s\n",pBundles);
}
TEST_F(DeviceApiTestFixture,TestName_bundle_Fail)
{
    char pBundles[32] = {0};
    EXPECT_EQ(GetInstalledBundles(pBundles, sizeof(pBundles), "dlCertBundle"), 0);
}

/* COMMENTED OUT: GetUTCTime and GetCapabilities are now in common_utilities
TEST(TestGetUTCTime, TestName_Nullcheck)
{
    EXPECT_EQ(GetUTCTime(NULL, 0), 0);
}
TEST(TestGetUTCTime, TestName_Success)
{
    char utc_time[6];
    EXPECT_EQ(GetUTCTime(utc_time, sizeof(utc_time)), 0);
    printf("UTC time = %s\n", utc_time);
}
TEST(TestGetCapabilities, TestName_Nullcheck)
{
    EXPECT_EQ(GetCapabilities(NULL, 0), 0);
}
TEST(TestGetCapabilities, TestName_Success)
{
    char capability[6];
    EXPECT_NE(GetCapabilities(capability, sizeof(capability)), 0);
    printf("capabilities = %s\n", capability);
}
*/

TEST_F(DeviceApiTestFixture,TestName_GetPartnerId_Nullcheck)
{
    EXPECT_EQ(GetPartnerId(NULL, 0), 0);
}
TEST_F(DeviceApiTestFixture,TestName_GetPartnerId_Success)
{
   char expectedData[] = "true";
   char output[8];
   int ret;
   EXPECT_CALL(*g_DeviceUtilsMock, getDevicePropertyData(_, _, _))
                .Times(1)
                .WillOnce(Invoke([&expectedData](const char *model, char *data, int size) {
                strncpy(data, expectedData, size - 1);
                data[size - 1] = '\0';  // Ensure null-termination
                return 0;
        }));
    ret = system("echo \"X_RDKCENTRAL-COM_RFC.Bootstrap.PartnerName=comcast\" > /tmp/bootstrap.ini");
    EXPECT_NE(GetPartnerId(output, sizeof(output)), 0);
    printf("partner ID = %s\n", output);
    ret = system("rm -f /tmp/bootstrap.in");
}
TEST_F(DeviceApiTestFixture,TestName_GetPartnerId_notfound)
{
   char expectedData[] = "false";
   char output[8];
   int ret;
   EXPECT_CALL(*g_DeviceUtilsMock, getDevicePropertyData(_, _, _))
                .Times(1)
                .WillOnce(Invoke([&expectedData](const char *model, char *data, int size) {
                strncpy(data, expectedData, size - 1);
                data[size - 1] = '\0';  // Ensure null-termination
                return 0;
        }));
    ret = system("echo \"X_RDKCENTRAL-COM_RFC.Bootstrap.PartnerName=comcast-sky\" > /tmp/bootstrap.ini");
    EXPECT_EQ(GetPartnerId(output, sizeof(output)), 0);
    printf("partner ID = %s\n", output);
    ret = system("rm -f /tmp/bootstrap.in");
}
TEST_F(DeviceApiTestFixture,TestName_GetPartnerId_SuccessThird)
{
   char expectedData[] = "false";
   char output[8];
   int ret;
   EXPECT_CALL(*g_DeviceUtilsMock, getDevicePropertyData(_, _, _))
                .Times(1)
                .WillOnce(Invoke([&expectedData](const char *model, char *data, int size) {
                strncpy(data, expectedData, size - 1);
                data[size - 1] = '\0';  // Ensure null-termination
                return 0;
        }));
    ret = system("echo \"X_RDKCENTRAL-COM_Syndication.PartnerId=xglobal\" > /tmp/bootstrap.ini");
    EXPECT_NE(GetPartnerId(output, sizeof(output)), 0);
    printf("partner ID = %s\n", output);
    ret = system("rm -f /tmp/bootstrap.in");
}
TEST_F(DeviceApiTestFixture,TestName_GetPartnerId_SuccessFourth)
{
   char expectedData[] = "false";
   char output[16];
   int ret;
   EXPECT_CALL(*g_DeviceUtilsMock, getDevicePropertyData(_, _, _))
                .Times(1)
                .WillOnce(Invoke([&expectedData](const char *model, char *data, int size) {
                strncpy(data, expectedData, size - 1);
                data[size - 1] = '\0';  // Ensure null-termination
                return 0;
        }));
    ret = system("echo \"comcast-xglobal\" > /tmp/partnerId3.dat");
    EXPECT_NE(GetPartnerId(output, sizeof(output)), 0);
    printf("partner ID = %s\n", output);
    ret = system("rm -f /tmp/partnerId3.dat");
}
TEST_F(DeviceApiTestFixture,TestName_GetPartnerId_defaultvalue)
{
   char expectedData[] = "false";
   char output[16];
   int ret;
   EXPECT_CALL(*g_DeviceUtilsMock, getDevicePropertyData(_, _, _))
                .Times(1)
                .WillOnce(Invoke([&expectedData](const char *model, char *data, int size) {
                strncpy(data, expectedData, size - 1);
                data[size - 1] = '\0';  // Ensure null-termination
                return 0;
        }));
    EXPECT_NE(GetPartnerId(output, sizeof(output)), 0);
}
TEST_F(DeviceApiTestFixture,TestName_GetOsClass_Nullcheck)
{
    EXPECT_EQ(GetOsClass(NULL, 0), 0);
}
TEST_F(DeviceApiTestFixture,TestName_GetOsClass_Fail)
{
   char expectedData[] = "false";
   char output[16];
   int ret;
   EXPECT_CALL(*g_DeviceUtilsMock, getDevicePropertyData(_, _, _))
                .Times(1)
                .WillOnce(Invoke([&expectedData](const char *model, char *data, int size) {
                strncpy(data, expectedData, size - 1);
                data[size - 1] = '\0';  // Ensure null-termination
                return 0;
        }));
   //EXPECT_CALL(*g_DeviceUtilsMock, read_RFCProperty(_, _, _, _)).Times(1).WillOnce(Return(1));
    EXPECT_NE(GetOsClass(output, sizeof(output)), 0);
    printf("GetOsClass = %s\n", output);
}

TEST_F(DeviceApiTestFixture,TestName_GetOsClass_Success)
{
   char expectedData[] = "true";
   char output[16];
   int ret;
   EXPECT_CALL(*g_DeviceUtilsMock, getDevicePropertyData(_, _, _))
                .Times(1)
                .WillOnce(Invoke([&expectedData](const char *model, char *data, int size) {
                strncpy(data, expectedData, size - 1);
                data[size - 1] = '\0';  // Ensure null-termination
                return 0;
        }));
   EXPECT_CALL(*g_DeviceUtilsMock, read_RFCProperty(_, _, _, _)).Times(1).WillOnce(Return(1));
    EXPECT_NE(GetOsClass(output, sizeof(output)), 0);
    printf("GetOsClass = %s\n", output);
}
TEST_F(DeviceApiTestFixture,TestName_GetSerialNum_Nullcheck)
{
    EXPECT_EQ(GetSerialNum(NULL, 0), 0);
}
TEST_F(DeviceApiTestFixture,TestName_GetSerialNum_Success)
{
   char output[16];
   EXPECT_CALL(*g_DeviceUtilsMock, read_RFCProperty(_, _, _, _)).Times(1).WillOnce(Return(1));
   EXPECT_NE(GetSerialNum(output, sizeof(output)), 0);
   printf("GetSerialNumber = %s\n", output);
}
TEST_F(DeviceApiTestFixture,TestName_GetAccountID_Nullcheck)
{
    EXPECT_EQ(GetAccountID(NULL, 0), 0);
}
TEST_F(DeviceApiTestFixture,TestName_GetAccountID_Success)
{
   char output[16];
   EXPECT_CALL(*g_DeviceUtilsMock, read_RFCProperty(_, _, _, _)).Times(1).WillOnce(Return(1));
   EXPECT_NE(GetAccountID(output, sizeof(output)), 0);
   printf("GetAccountID = %s\n", output);
}
TEST_F(DeviceApiTestFixture,TestName_GetAccountID_Fail)
{
   char output[16];
   EXPECT_CALL(*g_DeviceUtilsMock, read_RFCProperty(_, _, _, _)).Times(1).WillOnce(Return(-1));
   EXPECT_NE(GetAccountID(output, sizeof(output)), 0);
   printf("GetAccountID = %s\n", output);
}

/* COMMENTED OUT: GetFirmwareVersion, GetModelNum, GetMFRName are now in common_utilities
TEST(TestGetFirmwareVersion, TestName_GetFirmwareVersion_Nullcheck)
{
    EXPECT_EQ(GetFirmwareVersion(NULL, 0), 0);
}
TEST(TestGetFirmwareVersion, TestName_GetFirmwareVersion_Success)
{
    int ret;
    char output[6];
    ret = system("echo \"imagename:12345.bin\" > /tmp/version_test.txt");
    EXPECT_NE(GetFirmwareVersion(output, sizeof(output)), 0);
    ret = system("rm -f /tmp/version_test.txt");
    printf("GetFirmwareVersion = %s\n", output);
}
TEST(TestGetFirmwareVersion, TestName_GetFirmwareVersion_Fail)
{
    int ret;
    char output[6] = {0};
    ret = system("echo \"imagenamenot:12345.bin\" > /tmp/version_test.txt");
    EXPECT_EQ(GetFirmwareVersion(output, sizeof(output)), 0);
    ret = system("rm -f /tmp/version_test.txt");
    printf("GetFirmwareVersion = %s\n", output);
}
TEST_F(DeviceApiTestFixture,TestName_GetModelNum_Nullcheck)
{
    EXPECT_CALL(*g_DeviceUtilsMock, GetModelNum(_, _)).Times(1).WillOnce(Return(0));
    EXPECT_EQ(GetModelNum(NULL, 0), 0);
}
TEST_F(DeviceApiTestFixture,TestName_GetMFRName_Nullcheck)
{
    EXPECT_EQ(GetMFRName(NULL, 0), 0);
}
TEST_F(DeviceApiTestFixture, GetMFRName_file_found)
{
    int ret;
    char data[32];
    ret = system("echo \"03272025\" > /tmp/.manufacturer");
    EXPECT_NE(GetMFRName(data, 9),0);
    EXPECT_EQ(strcmp(data, "03272025"), 0);
    ret = system("rm -f /tmp/.manufacturer");
}
TEST_F(DeviceApiTestFixture, GetMFRName_file_not_found)
{
    int ret;
    char data[32];
    EXPECT_EQ(GetMFRName(data, 7),0);
}
*/

TEST_F(DeviceApiTestFixture, TestName_GetEstbMac_Nullcheck)
{
    EXPECT_EQ(GetEstbMac(NULL, 0), 0);
}
TEST_F(DeviceApiTestFixture, TestName_GetEstbMac_Success)
{
    int ret;
    char output[32];
    ret = system("echo \"aa:bb:cc:dd:ff:gg\" > /tmp/.estb_mac_gtest.txt");
    EXPECT_NE(GetEstbMac(output, sizeof(output)), 0);
    ret = system("rm -f /tmp/.estb_mac_gtest.txt");
}
TEST_F(DeviceApiTestFixture, TestName_GetEstbMac_Fail)
{
    int ret;
    char output[8];
    EXPECT_CALL(*g_DeviceUtilsMock, getDevicePropertyData(_, _, _)).Times(1).WillOnce(Return(-1));
    EXPECT_EQ(GetEstbMac(output, sizeof(output)), 0);
}

TEST(TestGetRdmManifestVersion, TestName_GetRdmManifestVersion_Nullcheck)
{
    EXPECT_EQ(GetRdmManifestVersion(NULL, 0), 0);
}

/* COMMENTED OUT: GetFileContents is now in common_utilities
TEST_F(DeviceApiTestFixture, TestName_GetFileContents_Nullcheck)
{
    EXPECT_EQ(GetFileContents(NULL, NULL), 0);
}
TEST_F(DeviceApiTestFixture, TestName_GetFileContents_Success)
{
    char *data = NULL;
    int ret;
    EXPECT_CALL(*g_DeviceUtilsMock, getFileSize(_)).Times(1).WillOnce(Return(10));
    ret = system("echo \"Comcast India\" > /tmp/test.txt");
    EXPECT_NE(GetFileContents(&data, "/tmp/test.txt"), 0);
    ret = system("rm -f /tmp/test.txt");
    if (data != NULL) {
        printf("data is = %s\n", data);
    }
}
TEST_F(DeviceApiTestFixture, TestName_GetFileContents_Fail)
{
    EXPECT_EQ(GetFileContents(NULL, NULL), 0);
}
*/

TEST_F(DeviceApiTestFixture, TestName_GetServURL_Nullcheck)
{
    EXPECT_EQ(GetServURL(NULL, 0), 0);
}
TEST_F(DeviceApiTestFixture, TestName_GetServURL_SuccessStatered_DebugServices_Enabled)
{
    char output[32];
    int ret;
    char servUrl[]="https://www.statered.com";
    EXPECT_CALL(*g_DeviceUtilsMock, isInStateRed()).Times(1).WillOnce(Return(true));
    EXPECT_CALL(*g_DeviceUtilsMock, RDK_isDbgSrvUnlocked()).Times(1).WillOnce(Return(true));
    //EXPECT_CALL(*g_DeviceUtilsMock, read_RFCProperty(_, _, _, _)).Times(1).WillOnce(Return(1));
    ret = system("echo \"BUILD_TYPE=vbn\" > /tmp/device_gtest.prop");
    //EXPECT_CALL(*g_DeviceUtilsMock, filePresentCheck(_)).Times(1).WillOnce(Return(1));
    ret = system("echo \"https://www.statered.com\" > /tmp/stateredrecovry.conf");
    ret = GetServURL(output, sizeof(output));
    EXPECT_EQ(strncmp(output,servUrl,strlen(servUrl)),0);
    printf("output ====================================== %s \n",output);
    printf("servUrl ===================================== %s \n" ,servUrl);
    ret = system("rm -f /tmp/stateredrecovry.conf");
    ret = system("rm -f /tmp/device_gtest.prop");
    printf("Server URL = %s\n", output);
}
TEST_F(DeviceApiTestFixture, TestName_GetServURL_SuccessStatered_DebugServices_Disabled)
{
    char output[32];
    int ret;
    char servUrl[]="https://www.statered.com";
    EXPECT_CALL(*g_DeviceUtilsMock, isInStateRed()).Times(1).WillOnce(Return(true));
    EXPECT_CALL(*g_DeviceUtilsMock, RDK_isDbgSrvUnlocked()).Times(1).WillOnce(Return(true));
    //EXPECT_CALL(*g_DeviceUtilsMock, read_RFCProperty(_, _, _, _)).Times(1).WillOnce(Return(1));
    ret = system("echo \"BUILD_TYPE=vbn\" > /tmp/device_gtest.prop");
    //EXPECT_CALL(*g_DeviceUtilsMock, filePresentCheck(_)).Times(1).WillOnce(Return(1));
    ret = system("echo \"https://www.statered.com\" > /tmp/stateredrecovry.conf");
    ret = GetServURL(output, sizeof(output));
    EXPECT_EQ(strncmp(output,servUrl,strlen(servUrl)),0);
    printf("output ====================================== %s \n",output);
    printf("servUrl ===================================== %s \n" ,servUrl);
    ret = system("rm -f /tmp/stateredrecovry.conf");
    ret = system("rm -f /tmp/device_gtest.prop");
    printf("Server URL = %s\n", output);
}
TEST_F(DeviceApiTestFixture, TestName_GetServURL_SuccessStatered_Prod_DebugServices_Enabled)
{
    char output[32];
    int ret;
    char servUrl[]="https://www.statered.com";
    EXPECT_CALL(*g_DeviceUtilsMock, isInStateRed()).Times(1).WillOnce(Return(true));
    //EXPECT_CALL(*g_DeviceUtilsMock, read_RFCProperty(_, _, _, _)).Times(1).WillOnce(Return(1));
    ret = system("echo \"BUILD_TYPE=PROD\" > /tmp/device_gtest.prop");
    //EXPECT_CALL(*g_DeviceUtilsMock, filePresentCheck(_)).Times(1).WillOnce(Return(1));
    EXPECT_CALL(*g_DeviceUtilsMock, RDK_isDbgSrvUnlocked()).Times(1).WillOnce(Return(true));
    ret = system("echo \"https://www.statered.com\" > /tmp/stateredrecovry.conf");
    ret = GetServURL(output, sizeof(output));
    EXPECT_EQ(strncmp(output,servUrl,strlen(servUrl)),0);
    printf("output ====================================== %s\n ",output);
    printf("servUrl ===================================== %s \n" ,servUrl);
    ret = system("rm -f /tmp/stateredrecovry.conf");
    ret = system("rm -f /tmp/device_gtest.prop");
    printf("Server URL = %s\n", output);
}
TEST_F(DeviceApiTestFixture, TestName_GetServURL_SuccessStatered_Prod_DebugServices_Disabled)
{
    char output[64];
    int ret;
    char servUrl[]="https://www.tr181Rfc.com";
    EXPECT_CALL(*g_DeviceUtilsMock, isInStateRed()).Times(1).WillOnce(Return(true));
    //EXPECT_CALL(*g_DeviceUtilsMock, read_RFCProperty(_, _, _, _)).Times(1).WillOnce(Return(1));
    ret = system("echo \"BUILD_TYPE=PROD\" > /tmp/device_gtest.prop");
    //EXPECT_CALL(*g_DeviceUtilsMock, filePresentCheck(_)).Times(1).WillOnce(Return(1));
    EXPECT_CALL(*g_DeviceUtilsMock, RDK_isDbgSrvUnlocked()).Times(1).WillOnce(Return(false));
    ret = system("echo \"https://www.statered.com\" > /tmp/stateredrecovry.conf");
    ret = system("echo \"https://www.autotool.com\" > /tmp/swupdate.conf");
    EXPECT_CALL(*g_DeviceUtilsMock, read_RFCProperty(_, _, _, _))
                .Times(1)
                .WillOnce(Invoke([&servUrl]( char* type, const char* key, char *out_value, size_t datasize ) {
                strncpy(out_value, servUrl , datasize-1);
                out_value[datasize - 1] = '\0';
                return strlen(out_value);
                }));

    ret=GetServURL(output , sizeof(output));
    EXPECT_EQ(strncmp(output , servUrl , strlen(servUrl)),0);
    printf("Output ========================= %s\n ", output);
    printf("servUrl ======================== %s \n ",servUrl);
    ret = system("rm -f /tmp/stateredrecovry.conf");
    ret = system("rm -f /tmp/device_gtest.prop");
    printf("Server URL = %s\n", output);
}
TEST_F(DeviceApiTestFixture, TestName_GetServURL_SuccessSwupdate_DebugServices_Enabled)
{
    char output[32];
    int ret;
    char servUrl[]="https://www.rdkautotool.com";
    EXPECT_CALL(*g_DeviceUtilsMock, isInStateRed()).Times(1).WillOnce(Return(false));
    EXPECT_CALL(*g_DeviceUtilsMock, RDK_isDbgSrvUnlocked()).Times(1).WillOnce(Return(true));
    EXPECT_CALL(*g_DeviceUtilsMock, filePresentCheck(_)).Times(1).WillOnce(Return(0));
    //EXPECT_CALL(*g_DeviceUtilsMock, read_RFCProperty(_, _, _, _)).Times(1).WillOnce(Return(1));
    ret = system("echo \"BUILD_TYPE=vbn\" > /tmp/device_gtest.prop");
    ret = system("echo \"https://www.rdkautotool.com\" > /tmp/swupdate.conf");
    ret=GetServURL(output , sizeof(output));
    EXPECT_EQ(strncmp(output , servUrl , strlen(servUrl)),0);
    printf("Output ========================= %s\n ", output);
    printf("servUrl ======================== %s \n ",servUrl);
    ret = system("rm -f /tmp/swupdate.conf");
    ret = system("rm -f /tmp/device_gtest.prop");
    printf("Server URL = %s\n", output);
}

TEST_F(DeviceApiTestFixture, TestName_GetServURL_SuccessSwupdate_DebugServices_Disabled)
{
    char output[32];
    int ret;
    char servUrl[]="https://www.rdkautotool.com";
    EXPECT_CALL(*g_DeviceUtilsMock, isInStateRed()).Times(1).WillOnce(Return(false));
    EXPECT_CALL(*g_DeviceUtilsMock, RDK_isDbgSrvUnlocked()).Times(1).WillOnce(Return(true));
    EXPECT_CALL(*g_DeviceUtilsMock, filePresentCheck(_)).Times(1).WillOnce(Return(0));
    //EXPECT_CALL(*g_DeviceUtilsMock, read_RFCProperty(_, _, _, _)).Times(1).WillOnce(Return(1));
    ret = system("echo \"BUILD_TYPE=vbn\" > /tmp/device_gtest.prop");
    ret = system("echo \"https://www.rdkautotool.com\" > /tmp/swupdate.conf");
    ret=GetServURL(output , sizeof(output));
    EXPECT_EQ(strncmp(output , servUrl , strlen(servUrl)),0);
    printf("Output ========================= %s\n ", output);
    printf("servUrl ======================== %s \n ",servUrl);
    ret = system("rm -f /tmp/swupdate.conf");
    ret = system("rm -f /tmp/device_gtest.prop");
    printf("Server URL = %s\n", output);
}

TEST_F(DeviceApiTestFixture, TestName_GetServURL_SuccessSwupdate_Prod_DebugServices_Enabled)
{
    char output[32];
    int ret;
    char servUrl[]="https://www.rdkautotool.com";
    EXPECT_CALL(*g_DeviceUtilsMock, isInStateRed()).Times(1).WillOnce(Return(false));
    EXPECT_CALL(*g_DeviceUtilsMock, filePresentCheck(_)).Times(1).WillOnce(Return(0));
    ret = system("echo \"BUILD_TYPE=PROD\" > /tmp/device_gtest.prop");
    EXPECT_CALL(*g_DeviceUtilsMock, RDK_isDbgSrvUnlocked()).Times(1).WillOnce(Return(true));
    ret = system("echo \"https://www.rdkautotool.com\" > /tmp/swupdate.conf");
    ret=GetServURL(output , sizeof(output));
    EXPECT_EQ(strncmp(output , servUrl , strlen(servUrl)),0);
    printf("Output ========================= %s\n ", output);
    printf("servUrl ======================== %s \n ",servUrl);
    ret = system("rm -f /tmp/swupdate.conf");
    ret = system("rm -f /tmp/device_gtest.prop");
    printf("Server URL = %s\n", output);
}

TEST_F(DeviceApiTestFixture, TestName_GetServURL_SuccessSwupdate_Prod_DebugServices_Disabled)
{
    char output[64];
    int ret;
    char servUrl[]= "https://www.tr181Rfc.com";
    EXPECT_CALL(*g_DeviceUtilsMock, isInStateRed()).Times(1).WillOnce(Return(false));
    ret = system("echo \"BUILD_TYPE=PROD\" > /tmp/device_gtest.prop");
    EXPECT_CALL(*g_DeviceUtilsMock, RDK_isDbgSrvUnlocked()).Times(1).WillOnce(Return(false));
    ret = system("echo \"https://www.rdkautotool.com\" > /tmp/swupdate.conf");
    EXPECT_CALL(*g_DeviceUtilsMock, read_RFCProperty(_, _, _, _))
	        .Times(1)
		.WillOnce(Invoke([&servUrl]( char* type, const char* key, char *out_value, size_t datasize ) {
		strncpy(out_value, servUrl , datasize-1);
                out_value[datasize - 1] = '\0';
		return strlen(out_value);
		}));

    ret=GetServURL(output , sizeof(output));
    EXPECT_EQ(strncmp(output , "https://www.tr181Rfc.com/xconf/swu/stb", strlen("https://www.tr181Rfc.com/xconf/swu/stb")),0);
    printf("Output ========================= %s\n ", output);
    printf("servUrl ======================== %s \n ",servUrl);
    ret = system("rm -f /tmp/swupdate.conf");
    ret = system("rm -f /tmp/device_gtest.prop");
    printf("Server URL = %s\n", output);
}

/* COMMENTED OUT: GetBuildType is now in common_utilities
TEST_F(DeviceApiTestFixture, TestName_GetBuildType_Success)
{
    int ret;
    char output[8];
    BUILDTYPE eBuildType;
    ret = system("echo \"BUILD_TYPE=vbn\" > /tmp/device_gtest.prop");
    EXPECT_NE(GetBuildType(output, sizeof(output), &eBuildType), 0);
    ret = system("rm -f /tmp/device_gtest.prop");
    printf("Build Type = %s\n", output);
}
*/

//TODO: Need to write more test case
TEST_F(DeviceApiTestFixture, TestName_GetExperience_Nullcheck)
{
    EXPECT_EQ(GetExperience(NULL, 0), 0);
}

TEST_F(DeviceApiTestFixture,TestName_GetRemoteInfo_Nullcheck)
{
    EXPECT_EQ(GetRemoteInfo(NULL, 0), 0);
}

TEST_F(DeviceApiTestFixture,TestName_GetRemoteInfo_Success)
{
    int ret;
    char pRemoteInfo[256] = {0};
    ret = system("cp rc-proxy-params.json /tmp/ ");
    EXPECT_NE(GetRemoteInfo(pRemoteInfo, sizeof(pRemoteInfo)), 0);
    ret = system("rm -rf /tmp/rc-proxy-params.json ");
    printf("RemoteInfo = %s\n",pRemoteInfo);
}
TEST_F(DeviceApiTestFixture,TestName_GetRemoteInfo_Fail)
{
    char pRemoteInfo[256] = {0};
    EXPECT_EQ(GetRemoteInfo(pRemoteInfo, sizeof(pRemoteInfo)), 0);
}
TEST_F(DeviceApiTestFixture,TestName_GetRemoteVers_Nullcheck)
{
    EXPECT_EQ(GetRemoteVers(NULL, 0), 0);
}

TEST_F(DeviceApiTestFixture,TestName_GetRemoteVers_Success)
{
    int ret;
    char pRemoteInfo[256] = {0};
    ret = system("cp rc-proxy-params.json /tmp/ ");
    EXPECT_NE(GetRemoteVers(pRemoteInfo, sizeof(pRemoteInfo)), 0);
    ret = system("rm -rf /tmp/rc-proxy-params.json ");
    printf("RemoteVersion = %s\n",pRemoteInfo);
}
TEST_F(DeviceApiTestFixture,TestName_GetRemoteVers_Fail)
{
    char pRemoteInfo[256] = {0};
    EXPECT_EQ(GetRemoteVers(pRemoteInfo, sizeof(pRemoteInfo)), 0);
}

/* Direct CDN: GetServURL must return /xconf/firmware/stb/ when isDirectCDNEnabled() is true (bootstrap path) */
TEST_F(DeviceApiTestFixture, TestName_GetServURL_DirectCDN_Bootstrap)
{
    char output[128];
    int ret;
    char servUrl[] = "https://xconf.example.com";

    EXPECT_CALL(*g_DeviceUtilsMock, isInStateRed()).Times(1).WillOnce(Return(false));
    EXPECT_CALL(*g_DeviceUtilsMock, RDK_isDbgSrvUnlocked()).Times(1).WillOnce(Return(false));
    EXPECT_CALL(*g_DeviceUtilsMock, isDirectCDNEnabled()).WillRepeatedly(Return(true));

    ret = system("echo \"BUILD_TYPE=PROD\" > /tmp/device_gtest.prop");
    ret = system("rm -f /tmp/swupdate.conf");

    /* Mock the bootstrap TR181 URL read */
    EXPECT_CALL(*g_DeviceUtilsMock, read_RFCProperty(_, _, _, _))
        .Times(1)
        .WillOnce(Invoke([&servUrl](char* type, const char* key, char *out_value, size_t datasize) {
            strncpy(out_value, servUrl, datasize - 1);
            out_value[datasize - 1] = '\0';
            return (int)strlen(out_value);
        }));

    ret = GetServURL(output, sizeof(output));
    EXPECT_GT(ret, 0);
    EXPECT_NE(strstr(output, "/xconf/firmware/stb/"), nullptr);
    EXPECT_EQ(strstr(output, "/xconf/swu/stb"), nullptr);

    ret = system("rm -f /tmp/device_gtest.prop");
    printf("DirectCDN Bootstrap URL = %s\n", output);
}

/* Direct CDN disabled: GetServURL must still return /xconf/swu/stb (bootstrap path, legacy) */
TEST_F(DeviceApiTestFixture, TestName_GetServURL_DirectCDN_Disabled_Bootstrap)
{
    char output[128];
    int ret;
    char servUrl[] = "https://xconf.example.com";

    EXPECT_CALL(*g_DeviceUtilsMock, isInStateRed()).Times(1).WillOnce(Return(false));
    EXPECT_CALL(*g_DeviceUtilsMock, RDK_isDbgSrvUnlocked()).Times(1).WillOnce(Return(false));
    EXPECT_CALL(*g_DeviceUtilsMock, isDirectCDNEnabled()).WillRepeatedly(Return(false));

    ret = system("echo \"BUILD_TYPE=PROD\" > /tmp/device_gtest.prop");
    ret = system("rm -f /tmp/swupdate.conf");

    EXPECT_CALL(*g_DeviceUtilsMock, read_RFCProperty(_, _, _, _))
        .Times(1)
        .WillOnce(Invoke([&servUrl](char* type, const char* key, char *out_value, size_t datasize) {
            strncpy(out_value, servUrl, datasize - 1);
            out_value[datasize - 1] = '\0';
            return (int)strlen(out_value);
        }));

    ret = GetServURL(output, sizeof(output));
    EXPECT_GT(ret, 0);
    EXPECT_NE(strstr(output, "/xconf/swu/stb"), nullptr);
    EXPECT_EQ(strstr(output, "/xconf/firmware/stb/"), nullptr);

    ret = system("rm -f /tmp/device_gtest.prop");
    printf("Legacy Bootstrap URL = %s\n", output);
}

/* Direct CDN: GetServURL must return https://<host>/xconf/firmware/stb/ when isDirectCDNEnabled() is true
   and bootstrap URL is empty (xconf-host path) */
TEST_F(DeviceApiTestFixture, TestName_GetServURL_DirectCDN_XconfHost)
{
    char output[128];
    int ret;
    char xconfHost[] = "xconf-prod.example.com";

    EXPECT_CALL(*g_DeviceUtilsMock, isInStateRed()).Times(1).WillOnce(Return(false));
    EXPECT_CALL(*g_DeviceUtilsMock, RDK_isDbgSrvUnlocked()).Times(1).WillOnce(Return(false));
    EXPECT_CALL(*g_DeviceUtilsMock, isDirectCDNEnabled()).WillRepeatedly(Return(true));

    ret = system("echo \"BUILD_TYPE=PROD\" > /tmp/device_gtest.prop");
    ret = system("rm -f /tmp/swupdate.conf");

    /* First read_RFCProperty call: eBootstrap → failure (buffer cleared), Second: eXconf → hostname */
    EXPECT_CALL(*g_DeviceUtilsMock, read_RFCProperty(_, _, _, _))
        .Times(2)
        .WillOnce(Invoke([](char* type, const char* key, char *out_value, size_t datasize) {
            out_value[0] = '\0';  /* Ensure buffer is empty on bootstrap failure */
            return -1;
        }))
        .WillOnce(Invoke([&xconfHost](char* type, const char* key, char *out_value, size_t datasize) {
            strncpy(out_value, xconfHost, datasize - 1);
            out_value[datasize - 1] = '\0';
            return (int)strlen(out_value);
        }));

    ret = GetServURL(output, sizeof(output));
    EXPECT_GT(ret, 0);
    EXPECT_NE(strstr(output, "/xconf/firmware/stb/"), nullptr);
    EXPECT_EQ(strstr(output, "/xconf/swu/stb"), nullptr);
    EXPECT_NE(strstr(output, "https://"), nullptr);

    ret = system("rm -f /tmp/device_gtest.prop");
    printf("DirectCDN XconfHost URL = %s\n", output);
}

/* Direct CDN: GetServURL must return <host>/xconf/firmware/stb/ when isDirectCDNEnabled() is true
   and device is in State Red (recovery path) */
TEST_F(DeviceApiTestFixture, TestName_GetServURL_DirectCDN_StateRed_Recovery)
{
    char output[128];
    int ret;
    char recoveryUrl[] = "https://recovery.example.com";

    EXPECT_CALL(*g_DeviceUtilsMock, isInStateRed()).Times(1).WillOnce(Return(true));
    EXPECT_CALL(*g_DeviceUtilsMock, RDK_isDbgSrvUnlocked()).Times(1).WillOnce(Return(false));
    EXPECT_CALL(*g_DeviceUtilsMock, isDirectCDNEnabled()).WillRepeatedly(Return(true));
    ret = system("echo \"BUILD_TYPE=PROD\" > /tmp/device_gtest.prop");
    ret = system("rm -f /tmp/stateredrecovry.conf");

    /* read_RFCProperty call: eRecovery → recovery host URL */
    EXPECT_CALL(*g_DeviceUtilsMock, read_RFCProperty(_, _, _, _))
        .Times(1)
        .WillOnce(Invoke([&recoveryUrl](char* type, const char* key, char *out_value, size_t datasize) {
            strncpy(out_value, recoveryUrl, datasize - 1);
            out_value[datasize - 1] = '\0';
            return (int)strlen(out_value);
        }));

    ret = GetServURL(output, sizeof(output));
    EXPECT_GT(ret, 0);
    EXPECT_NE(strstr(output, "/xconf/firmware/stb/"), nullptr);
    EXPECT_EQ(strstr(output, "/xconf/swu/stb"), nullptr);

    ret = system("rm -f /tmp/device_gtest.prop");
    printf("DirectCDN StateRed Recovery URL = %s\n", output);
}


/* RDKEMW-21926: secure debug gating for firmware server URL override */

TEST_F(DeviceApiTestFixture, GetServURL_DbgSrvUnlocked_UsesOverride)
{
    char url[512] = {0};
    const char overrideUrl[] = "https://override.test/xconf/swu/stb";

    system("echo \"https://override.test/xconf/swu/stb\" > /tmp/swupdate.conf");

    EXPECT_CALL(*g_DeviceUtilsMock, isInStateRed())
        .Times(1)
        .WillOnce(Return(false));

    EXPECT_CALL(*g_DeviceUtilsMock, RDK_isDbgSrvUnlocked())
        .Times(1)
        .WillOnce(Return(true));

    EXPECT_CALL(*g_DeviceUtilsMock, filePresentCheck(StrEq(SWUPDATE_CONF)))
        .Times(1)
        .WillOnce(Return(RDK_API_SUCCESS));

    EXPECT_GT(GetServURL(url, sizeof(url)), 0u);
    EXPECT_STREQ(overrideUrl, url);

    system("rm -f /tmp/swupdate.conf");
}


TEST_F(DeviceApiTestFixture, GetServURL_DbgSrvLocked_IgnoresOverride)
{
    char url[512] = {0};
    const char fallbackUrl[] = "https://fallback.test";
    const char expectedUrl[] = "https://fallback.test/xconf/swu/stb";

    system("echo \"BUILD_TYPE=PROD\" > /tmp/device_gtest.prop");
    system("echo \"https://override.test/xconf/swu/stb\" > /tmp/swupdate.conf");

    EXPECT_CALL(*g_DeviceUtilsMock, isInStateRed())
        .Times(1)
        .WillOnce(Return(false));

    EXPECT_CALL(*g_DeviceUtilsMock, RDK_isDbgSrvUnlocked())
        .Times(1)
        .WillOnce(Return(false));

    /* Locked debug services must not even inspect the override file. */
    EXPECT_CALL(*g_DeviceUtilsMock, filePresentCheck(_))
        .Times(0);

    EXPECT_CALL(*g_DeviceUtilsMock, read_RFCProperty(_, _, _, _))
        .Times(1)
        .WillOnce(Invoke(
            [&fallbackUrl](char *, const char *, char *out_value, size_t datasize)
            {
                strncpy(out_value, fallbackUrl, datasize - 1);
                out_value[datasize - 1] = '\0';
                return (int)strlen(out_value);
            }));

    EXPECT_CALL(*g_DeviceUtilsMock, isDirectCDNEnabled())
        .Times(1)
        .WillOnce(Return(false));

    EXPECT_GT(GetServURL(url, sizeof(url)), 0u);
    EXPECT_STREQ(expectedUrl, url);

    system("rm -f /tmp/swupdate.conf /tmp/device_gtest.prop");
}


TEST_F(DeviceApiTestFixture, GetServURL_DbgSrvUnlocked_InvalidOverride)
{
    char url[512] = {0};

    system("echo \"invalid-override-url\" > /tmp/swupdate.conf");

    EXPECT_CALL(*g_DeviceUtilsMock, isInStateRed())
        .Times(1)
        .WillOnce(Return(false));

    EXPECT_CALL(*g_DeviceUtilsMock, RDK_isDbgSrvUnlocked())
        .Times(1)
        .WillOnce(Return(true));

    EXPECT_CALL(*g_DeviceUtilsMock, filePresentCheck(StrEq(SWUPDATE_CONF)))
        .Times(1)
        .WillOnce(Return(RDK_API_SUCCESS));

    EXPECT_CALL(*g_DeviceUtilsMock, t2ValNotify(_, _))
        .Times(1);

    EXPECT_EQ(GetServURL(url, sizeof(url)), 0u);
    EXPECT_EQ(url[0], '\0');

    system("rm -f /tmp/swupdate.conf");
}


TEST_F(DeviceApiTestFixture, GetServURL_StateRed_DbgSrvUnlocked_UsesOverride)
{
    char url[512] = {0};
    const char stateRedUrl[] = "https://statered.test/xconf/swu/stb";

    system("echo \"https://statered.test/xconf/swu/stb\" > /tmp/stateredrecovry.conf");

    EXPECT_CALL(*g_DeviceUtilsMock, isInStateRed())
        .Times(1)
        .WillOnce(Return(true));

    EXPECT_CALL(*g_DeviceUtilsMock, RDK_isDbgSrvUnlocked())
        .Times(1)
        .WillOnce(Return(true));

    EXPECT_GT(GetServURL(url, sizeof(url)), 0u);
    EXPECT_STREQ(stateRedUrl, url);

    system("rm -f /tmp/stateredrecovry.conf");
}


TEST_F(DeviceApiTestFixture, GetServURL_StateRed_DbgSrvLocked_IgnoresOverride)
{
    char url[512] = {0};
    const char recoveryUrl[] = "https://recovery.test";

    /* File intentionally exists: locked path must ignore it. */
    system("echo \"https://statered.test/xconf/swu/stb\" > /tmp/stateredrecovry.conf");

    EXPECT_CALL(*g_DeviceUtilsMock, isInStateRed())
        .Times(1)
        .WillOnce(Return(true));

    EXPECT_CALL(*g_DeviceUtilsMock, RDK_isDbgSrvUnlocked())
        .Times(1)
        .WillOnce(Return(false));

    EXPECT_CALL(*g_DeviceUtilsMock, read_RFCProperty(_, _, _, _))
        .Times(1)
        .WillOnce(Invoke(
            [&recoveryUrl](char *, const char *, char *out_value, size_t datasize)
            {
                strncpy(out_value, recoveryUrl, datasize - 1);
                out_value[datasize - 1] = '\0';
                return (int)strlen(out_value);
            }));

    EXPECT_CALL(*g_DeviceUtilsMock, isDirectCDNEnabled())
        .Times(1)
        .WillOnce(Return(false));

    EXPECT_GT(GetServURL(url, sizeof(url)), 0u);
    EXPECT_STREQ(recoveryUrl, url);

    system("rm -f /tmp/stateredrecovry.conf");
}
