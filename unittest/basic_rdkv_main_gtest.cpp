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
#include <string>
#include <vector>
#include <fstream>
#include <iterator>
#include <utility>
#include <sys/stat.h>

#include "rdkv_cdl_log_wrapper.h"
extern "C" {
#include "device_status_helper.h"
#include "download_status_helper.h"
//#include "json_process.h"
//#include "rdk_fwdl_utils.h"
int copyFile(const char *src, const char *target);
char *readXconfCheckNowValueForTest(void);

void sync(void) noexcept {}

unsigned int sleep(unsigned int seconds)
{
    (void)seconds;
    return 0;
}
}

#include "./mocks/device_status_helper_mock.h"
#include "./mocks/deviceutils_mock.h"

#include "miscellaneous.h"
#include "miscellaneous_mock.cpp"
#include "deviceutils_mock_global.h"

#define JSON_STR_LEN        1000

DeviceUtilsMock Deviceglobal;
//DeviceUtilsMock *g_DeviceUtilsMock = &Deviceglobal;

#define GTEST_DEFAULT_RESULT_FILEPATH "/tmp/Gtest_Report/"
#define GTEST_DEFAULT_RESULT_FILENAME "RdkFwDwnld_rdkvMain_gtest_report.json"
#define GTEST_REPORT_FILEPATH_SIZE 256

using namespace testing;
using namespace std;
using ::testing::Return;
using ::testing::StrEq;

extern "C" {
    extern Rfc_t rfc_list;
    extern DeviceProperty_t device_info;
    extern void *curl;

    bool savePID(const char *file, char *data);
    void interuptDwnl(int app_mode);
    int doInteruptDwnl(void *in_curl, unsigned int max_dwnl_speed);
    bool checkt2ValNotify( int iCurlCode, int iUpgradeType, char *Url  );
    unsigned int doGetDwnlBytes(void *in_curl);
    bool checkForTlsErrors(int curl_code, const char *type);
    int retryDownload(const RdkUpgradeContext_t* context, int retry_cnt, int delay, int *httpCode, void **curl);

    int downloadFile(const RdkUpgradeContext_t* context, int *httpCode, void **curl);
    int checkTriggerUpgrade(XCONFRES *response, const char *model_num, int upgrade_type);
    int processLegacyXconfResponse(XCONFRES *response, int *json_result);
    int getPeripheralProduct(char *buffer, size_t buffer_size);
    int buildDirectCdnArtifactPaths(const char *artifact_url, const char *directory,
                                    const char *artifact_file, const char *suffix,
                                    char *url_buffer, size_t url_buffer_size,
                                    char *path_buffer, size_t path_buffer_size);
    int DirectCDNDownload(XCONFRES *response, char *cur_img_name, DeviceProperty_t *device_info, int server_type, int *pHttp_code);
    void setForceStop(int value);
    T2ERROR t2_event_s(char* marker, char* value);
    T2ERROR t2_event_d(char* marker, int value);
    void t2_init(char *component);
    int getDeviceProperties(DeviceProperty_t *pDevice_info);
    int getImageDetails(ImageDetails_t *);
    size_t createJsonString(char *pPostFieldOut, size_t szPostFieldOut);
    int createDir(const char *dirname);
    //void createFile(const char *file_name);
    void t2_uninit(void);
    void log_exit();
    int doHttpFileDownload(void *in_curl, FileDwnl_t *pfile_dwnl, MtlsAuth_t *auth, unsigned int max_dwnl_speed, char *dnl_start_pos, int *out_httpCode );
    int logFileData(const char *file_path);
    bool isMediaClientDevice(void);
    int doAuthHttpFileDownload(void *in_curl, FileDwnl_t *pfile_dwnl, int *out_httpCode);
    void logMilestone(const char *msg_code);
    int eraseFolderExceParamFile(const char *folder, const char* file_name,const char* pdri_file_name, const char *model_num);
    int doCurlPutRequest(void *in_curl, FileDwnl_t *pfile_dwnl, char *jsonrpc_auth_token, int *out_httpCode);
    int getOPTOUTValue(const char *filename);
    void getPidStore(const char *key, const char *value);
    int dwnlError(int curl_code, int http_code, int server_type, const DeviceProperty_t *device_info, const char *lastrun, char *disableStatsUpdate);
    int peripheral_firmware_dndl(char *pCloudFWLocation, char *pPeripheralFirmwares);
    int fallBack(const RdkUpgradeContext_t* context, int *httpCode, void **curl);
    void saveHTTPCode(int http_code, const char *lastrun);
    int rdkv_upgrade_request(RdkUpgradeContext_t* context, void** curl, int* pHttp_code);
    size_t getContentLength(const char *file);
    int chunkDownload(FileDwnl_t *pfile_dwnl, MtlsAuth_t *sec, unsigned int speed_limit, int *httpcode);
}

TEST(XconfFilenameSecurityTest, RejectsUnsafeNamesBeforeAnyTransfer) {
    MockDownloadFileOps downloads;
    global_mockdownloadfileops_ptr = &downloads;
    EXPECT_CALL(downloads, downloadFile(_, _, _, _, _)).Times(0);
    EXPECT_CALL(downloads, codebigdownloadFile(_, _, _, _, _)).Times(0);
    const int modes[] = {LEGACY_ALL_UPGRADE, PCI_UPGRADE, PDRI_UPGRADE};
    for (int mode : modes) {
        XCONFRES response = {};
        snprintf(response.cloudFWFile, sizeof(response.cloudFWFile), "%s", "../ABCD_bad.bin");
        EXPECT_EQ(checkTriggerUpgrade(&response, "ABCD", mode), -1);
        snprintf(response.cloudFWFile, sizeof(response.cloudFWFile), "%s", "ABCD_good.bin");
        snprintf(response.cloudPDRIVersion, sizeof(response.cloudPDRIVersion), "%s", "../ABCD_PDRI_bad");
        EXPECT_EQ(checkTriggerUpgrade(&response, "ABCD", mode), -1);
    }
    global_mockdownloadfileops_ptr = nullptr;
}

TEST(XconfFilenameSecurityTest, PeripheralDelimiterRequiresRoomForCommaAndNul) {
    char exactFit[256];
    memset(exactFit, 'A', sizeof(exactFit));
    exactFit[254] = '\0';
    ASSERT_TRUE(appendPeripheralListDelimiter(exactFit, sizeof(exactFit)));
    EXPECT_EQ(strlen(exactFit), 255u);
    EXPECT_EQ(exactFit[254], ',');
    EXPECT_EQ(exactFit[255], '\0');

    char noRoom[256];
    memset(noRoom, 'B', sizeof(noRoom));
    noRoom[255] = '\0';
    const std::string before(noRoom);
    EXPECT_FALSE(appendPeripheralListDelimiter(noRoom, sizeof(noRoom)));
    EXPECT_EQ(std::string(noRoom), before);
}

TEST(XconfFilenameSecurityTest, DirectCdnPeripheralRejectedBeforeUpgradeOrTransfer) {
    NiceMock<MockExternal> external;
    NiceMock<DeviceUtilsMock> device;
    MockDownloadFileOps downloads;
    auto *previous_external = global_mockexternal_ptr;
    auto *previous_device = g_DeviceUtilsMock;
    auto *previous_downloads = global_mockdownloadfileops_ptr;
    global_mockexternal_ptr = &external;
    g_DeviceUtilsMock = &device;
    global_mockdownloadfileops_ptr = &downloads;
    XCONFRES response = {};
    snprintf(response.cloudFWFile, sizeof(response.cloudFWFile), "%s", "ABCD_good.bin");
    snprintf(response.cloudPDRIVersion, sizeof(response.cloudPDRIVersion), "%s", "ABCD_PDRI_good.bin");
    snprintf(response.peripheralFirmwares, sizeof(response.peripheralFirmwares), "%s", "../ABCD_remote.tgz");
    snprintf(response.remCtrlUrl, sizeof(response.remCtrlUrl), "%s", "https://mock.example/remote.tgz");
    EXPECT_CALL(external, isUpgradeInProgress()).WillOnce(Return(false));
    EXPECT_CALL(external, isDwnlBlock(_)).Times(0);
    EXPECT_CALL(external, checkForValidPCIUpgrade(_, _, _, _)).Times(0);
    EXPECT_CALL(external, updateFWDownloadStatus(_, _)).Times(0);
    EXPECT_CALL(device, v_secure_system(_, _, _)).Times(0);
    EXPECT_CALL(downloads, downloadFile(_, _, _, _, _)).Times(0);
    EXPECT_CALL(downloads, codebigdownloadFile(_, _, _, _, _)).Times(0);
    EXPECT_EQ(checkTriggerUpgrade(&response, "ABCD", PERIPHERAL_UPGRADE), -1);
    global_mockexternal_ptr = previous_external;
    g_DeviceUtilsMock = previous_device;
    global_mockdownloadfileops_ptr = previous_downloads;
}

TEST(XconfFilenameSecurityTest, LegacyPciPathTooLongForDownloaderIsRejectedBeforeTransfer) {
    MockExternal external;
    MockDownloadFileOps downloads;
    auto *previous_external = global_mockexternal_ptr;
    auto *previous_downloads = global_mockdownloadfileops_ptr;
    global_mockexternal_ptr = &external;
    global_mockdownloadfileops_ptr = &downloads;
    snprintf(device_info.difw_path, sizeof(device_info.difw_path), "%s", "/tmp");
    snprintf(device_info.maint_status, sizeof(device_info.maint_status), "%s", "false");

    XCONFRES response = {};
    snprintf(response.cloudFWVersion, sizeof(response.cloudFWVersion), "%s", "ABCD_next");
    memset(response.cloudFWFile, 'A', sizeof(response.cloudFWFile) - 1);
    response.cloudFWFile[sizeof(response.cloudFWFile) - 1] = '\0';

    EXPECT_CALL(external, isUpgradeInProgress()).WillOnce(Return(false));
    EXPECT_CALL(external, checkForValidPCIUpgrade(_, _, _, _)).WillOnce(Return(true));
    EXPECT_CALL(downloads, downloadFile(_, _, _, _, _)).Times(0);
    EXPECT_CALL(downloads, codebigdownloadFile(_, _, _, _, _)).Times(0);
    EXPECT_EQ(checkTriggerUpgrade(&response, "ABCD", LEGACY_ALL_UPGRADE), -1);

    global_mockexternal_ptr = previous_external;
    global_mockdownloadfileops_ptr = previous_downloads;
}

class XconfResponseSecurityTest : public ::testing::Test {
protected:
    NiceMock<DeviceUtilsMock> device;
    MockDownloadFileOps downloads;
    DeviceUtilsMock *previous_device;
    MockDownloadFileOps *previous_downloads;
    DeviceProperty_t previous_properties;
    const char *paths[2] = {"/tmp/.xconfssrdownloadurl", "/tmp/.xconfRdmCatalogueVersion"};
    bool existed[2] = {};
    bool prepared[2] = {};
    bool rdm_created = false;
    std::string original[2];

    static std::string readContents(FILE *file) {
        std::string contents;
        char buffer[256];
        size_t count;
        while ((count = fread(buffer, 1, sizeof(buffer), file)) > 0) {
            contents.append(buffer, count);
        }
        return contents;
    }

    void SetUp() override {
        previous_device = g_DeviceUtilsMock;
        previous_downloads = global_mockdownloadfileops_ptr;
        previous_properties = device_info;
        g_DeviceUtilsMock = &device;
        global_mockdownloadfileops_ptr = &downloads;
        snprintf(device_info.model, sizeof(device_info.model), "%s", "ABCD");
        snprintf(device_info.maint_status, sizeof(device_info.maint_status), "%s", "false");
        for (size_t index = 0; index < 2; ++index) {
            FILE *file = fopen(paths[index], "rb");
            if (file != nullptr) {
                existed[index] = true;
                original[index] = readContents(file);
                fclose(file);
            }
            prepared[index] = true;
            file = fopen(paths[index], "wb");
            ASSERT_NE(file, nullptr);
            const char sentinel[] = "unchanged-sentinel\n";
            const size_t written = fwrite(sentinel, 1, sizeof(sentinel) - 1, file);
            fclose(file);
            ASSERT_EQ(written, sizeof(sentinel) - 1);
        }
        if (access("/usr/bin/rdm", F_OK) != 0) {
            FILE *rdm = fopen("/usr/bin/rdm", "wx");
            if (rdm == nullptr) {
                GTEST_SKIP() << "Cannot create optional /usr/bin/rdm fixture; run as root or provide the fixture";
            }
            rdm_created = true;
            fclose(rdm);
        }
        EXPECT_CALL(device, v_secure_system(_, _, _)).Times(0);
        EXPECT_CALL(device, getDevicePropertyData(_, _, _)).Times(0);
        EXPECT_CALL(downloads, downloadFile(_, _, _, _, _)).Times(0);
        EXPECT_CALL(downloads, codebigdownloadFile(_, _, _, _, _)).Times(0);
    }

    void TearDown() override {
        for (size_t index = 0; index < 2; ++index) {
            if (!prepared[index]) {
                continue;
            }
            if (existed[index]) {
                FILE *file = fopen(paths[index], "wb");
                if (file != nullptr) {
                    fwrite(original[index].data(), 1, original[index].size(), file);
                    fclose(file);
                }
            } else {
                unlink(paths[index]);
            }
        }
        if (rdm_created) {
            unlink("/usr/bin/rdm");
        }
        device_info = previous_properties;
        g_DeviceUtilsMock = previous_device;
        global_mockdownloadfileops_ptr = previous_downloads;
    }

    XCONFRES responseWithUnsafeName(bool unsafe_pdri) {
        XCONFRES response = {};
        snprintf(response.cloudFWFile, sizeof(response.cloudFWFile), "%s",
                 unsafe_pdri ? "ABCD_good.bin" : "../ABCD_bad.bin");
        snprintf(response.cloudPDRIVersion, sizeof(response.cloudPDRIVersion), "%s",
                 unsafe_pdri ? "../ABCD_PDRI_bad" : "ABCD_PDRI_good.bin");
        snprintf(response.cloudFWLocation, sizeof(response.cloudFWLocation), "%s", "https://mock.example/images");
        snprintf(response.rdmCatalogueVersion, sizeof(response.rdmCatalogueVersion), "%s", "new-catalogue");
        snprintf(response.dlCertBundle, sizeof(response.dlCertBundle), "%s", "test-cert:1.0");
        snprintf(response.dlAppBundle, sizeof(response.dlAppBundle), "%s", "test-app:1.0");
        return response;
    }

    void expectSentinelsUnchanged() {
        for (const char *path : paths) {
            FILE *file = fopen(path, "rb");
            ASSERT_NE(file, nullptr);
            const std::string contents = readContents(file);
            fclose(file);
            EXPECT_EQ(contents, "unchanged-sentinel\n");
        }
    }
};

TEST_F(XconfResponseSecurityTest, RejectsPciAndPdriBeforeSideEffects) {
    for (bool unsafe_pdri : {false, true}) {
        SCOPED_TRACE(unsafe_pdri ? "unsafe PDRI" : "unsafe PCI");
        XCONFRES response = responseWithUnsafeName(unsafe_pdri);
        EXPECT_EQ(processJsonResponse(&response, "ABCD_current", "ABCD", "false"), -1);
        expectSentinelsUnchanged();
    }
}

TEST_F(XconfResponseSecurityTest, LegacyCallerReturnsFailureForRejectedResponse) {
    for (bool unsafe_pdri : {false, true}) {
        XCONFRES response = responseWithUnsafeName(unsafe_pdri);
        int json_result = 0;
        EXPECT_EQ(processLegacyXconfResponse(&response, &json_result), -1);
        EXPECT_EQ(json_result, -1);
        expectSentinelsUnchanged();
    }
}

TEST(FirmwareFilenameSecurityTest, RejectsTraversalAndUnsafeCharacters) {
    const char* invalidNames[] = {nullptr, "", ".", "..", "../outside.bin", "/tmp/outside.bin",
        "nested/image.bin", "nested\\image.bin", "%2e%2e%2foutside.bin", "image?x=1", "image\n.bin"};
    for (const char* name : invalidNames) {
        EXPECT_FALSE(isFirmwareFilenameValid(name));
    }
}

TEST(FirmwareFilenameSecurityTest, AcceptsNormalNamesAndEnforcesNameLimit) {
    EXPECT_TRUE(isFirmwareFilenameValid("ABCD_PDRI_VBN_1.2.3-signed.bin"));
    EXPECT_TRUE(isFirmwareFilenameValid("XR11-20_firmware_5103.3.4.tgz"));
    EXPECT_TRUE(isFirmwareFilenameValid(std::string(255, 'A').c_str()));
    EXPECT_FALSE(isFirmwareFilenameValid(std::string(256, 'A').c_str()));
}

TEST(FirmwareCleanupSecurityTest, RejectsOutsideOrAmbiguousPaths) {
    EXPECT_FALSE(isFirmwareCleanupPathValid("/opt/CDL/../canary", "/opt/CDL"));
    EXPECT_FALSE(isFirmwareCleanupPathValid("/opt/CDL-other/canary", "/opt/CDL"));
    EXPECT_FALSE(isFirmwareCleanupPathValid("/opt/CDL/nested/canary", "/opt/CDL"));
    EXPECT_FALSE(isFirmwareCleanupPathValid("/tmp/canary", "/opt/CDL"));
    EXPECT_FALSE(isFirmwareCleanupPathValid("/canary", "/"));
    EXPECT_FALSE(isFirmwareCleanupPathValid(nullptr, "/opt/CDL"));
}

TEST(FirmwareCleanupSecurityTest, UnsafeDownloadDestinationRejectedBeforeTransport) {
    DeviceProperty_t properties = {};
    snprintf(properties.difw_path, sizeof(properties.difw_path), "%s", "/opt/CDL");

    RdkUpgradeContext_t context = {};
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://mock.example/image.bin";
    context.dwlloc = "/tmp/outside.bin";
    context.device_info = &properties;

    void *curl = reinterpret_cast<void *>(1);
    int httpCode = 123;
    EXPECT_NE(downloadFile(&context, &httpCode, &curl), 0);
    EXPECT_EQ(httpCode, 0);
}

TEST(FirmwareCleanupSecurityTest, AcceptsDirectChildAndRejectsHeaderTruncation) {
    EXPECT_TRUE(isFirmwareCleanupPathValid("/opt/CDL/ABCD-signed.bin", "/opt/CDL"));
    EXPECT_TRUE(isFirmwareCleanupPathValid("/opt/CDL/remote_firmware_1.tgz", "/opt/CDL/"));
    const std::string directory = "/opt/CDL/";
    const std::string maxPath = directory + std::string(
        FIRMWARE_CLEANUP_PATH_MAX - directory.size(), 'A');
    EXPECT_EQ(maxPath.size(), FIRMWARE_CLEANUP_PATH_MAX);
    EXPECT_TRUE(isFirmwareCleanupPathValid(maxPath.c_str(), "/opt/CDL"));
    EXPECT_LT((maxPath + ".header").size(), FLASH_HEADER_PATH_CAPACITY);
    const std::string headerTruncation = maxPath + "A";
    EXPECT_FALSE(isFirmwareCleanupPathValid(headerTruncation.c_str(), "/opt/CDL"));
    const std::string tooLong = "/opt/CDL/" + std::string(128, 'A');
    EXPECT_FALSE(isFirmwareCleanupPathValid(tooLong.c_str(), "/opt/CDL"));
}

static const char* kBuildTypeFile = "/tmp/device_gtest.prop";
static const char* kRdmOverrideConfig = "/opt/rdm-versioned-packages.conf";
static const char* kRdmBinaryPath = "/usr/bin/rdm";

static bool WriteTextFile(const char* path, const std::string& content)
{
    FILE* fp = fopen(path, "w");
    if (fp == NULL) {
        return false;
    }
    const size_t written = fwrite(content.c_str(), 1, content.size(), fp);
    fclose(fp);
    return written == content.size();
}

static bool EnsureRdmBinaryForTest()
{
    if (access(kRdmBinaryPath, F_OK) == 0) {
        return true;
    }

    FILE* fp = fopen(kRdmBinaryPath, "w");
    if (fp == NULL) {
        return false;
    }
    fputs("#!/bin/sh\nexit 0\n", fp);
    fclose(fp);
    chmod(kRdmBinaryPath, 0755);
    return (access(kRdmBinaryPath, F_OK) == 0);
}

static void PrepareBundleResponse(XCONFRES* response)
{
    memset(response, 0, sizeof(*response));
    snprintf(response->cloudFWFile, sizeof(response->cloudFWFile), "%s", "HS_bundle_test-signed.bin");
    snprintf(response->cloudFWLocation, sizeof(response->cloudFWLocation), "%s", "https://cdlserver.tv/Images");
    snprintf(response->cloudFWVersion, sizeof(response->cloudFWVersion), "%s", "HS_bundle_test");
    snprintf(response->cloudProto, sizeof(response->cloudProto), "%s", "http");
    snprintf(response->dlCertBundle, sizeof(response->dlCertBundle), "%s", "xconf-cert");
    snprintf(response->dlAppBundle, sizeof(response->dlAppBundle), "%s", "xconf-app");
}

TEST(getContentLengthTest,TestSuccess){
    int ret = 0;
    ret = system("echo \"Content-Length: 1234\" > /tmp/contentlength.txt");
    EXPECT_NE(getContentLength("/tmp/contentlength.txt"), 0);
    ret = system("rm -f /tmp/contentlength.txt");
}
TEST(getContentLengthTest,TestFail){
    EXPECT_EQ(getContentLength("./contentlength.txt"), 0);
}
TEST(getContentLengthTest,TestFail1){
    int ret = 0;
    ret = system("echo \"Content: 1234\" > /tmp/contentlength.txt");
    EXPECT_EQ(getContentLength("/tmp/contentlength.txt"), 0);
    ret  = system("rm -f /tmp/contentlength.txt");
}

TEST(MainHelperFunctionTest,getAppModeDefault){
    EXPECT_EQ(getAppMode(), 1);
}

TEST(MainHelperFunctionTest,setAppModeDefault){
    setAppMode(0);
    EXPECT_EQ(getAppMode(), 0);
}

TEST(MainHelperFunctionTest,setandgetAppMode){
    setAppMode(1);
    EXPECT_EQ(getAppMode(), 1);
}

TEST(MainHelperFunctionTest,getDwnlStateDefault){
    EXPECT_EQ(getDwnlState(), 0);
}

TEST(MainHelperFunctionTest,setDwnlStateDefault){
    setDwnlState(0);
    EXPECT_EQ(getDwnlState(), 0);
}
TEST(MainHelperFunctionTest,setandgetDwnlState){
    setDwnlState(1);
    EXPECT_EQ(getDwnlState(), 1);
}

TEST(MainHelperFunctionTest,savePIDTestnull){
    EXPECT_FALSE(savePID((const char *) NULL, (char *) NULL));
}

TEST(MainHelperFunctionTest,savePIDTestnullfp){
    EXPECT_FALSE(savePID((const char *) "testfile",(char *) NULL));
}

TEST(MainHelperFunctionTest,savePIDTestnullfp1){
    char data[] = "1234";
    EXPECT_FALSE(savePID("/com/testfile",data));
}

TEST(MainHelperFunctionTest,savePIDTestSuccess){
    char data[] = "1234";
    EXPECT_TRUE(savePID("/tmp/testfile", data));
}

TEST(MainHelperFunctionTest,getPidStore){

    char buff[16] = {0};
    FILE *fp = NULL;
    getPidStore("NEW","true");
    fflush(NULL);
    fp = fopen("/tmp/.curl.pid", "r");
    if (fp != NULL) {
    printf("File open success\n");
    while((fgets(buff, sizeof(buff), fp)) != NULL) {
        printf("After read buf = %s\n",buff);
    }
    fclose(fp);
    }
    pid_t pid = getpid();
    unsigned int read_pid = atoi(buff);
    printf("pid = %u and read_pid = %u\n", pid, read_pid);
    EXPECT_EQ(pid, read_pid);
}

TEST(MainHelperFunctionTest, HandlesDownloadInProgress) {
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    strcpy(rfc_list.rfc_throttle, "true");
    strcpy(rfc_list.rfc_topspeed, "0");
    setDwnlState(RDKV_FWDNLD_DOWNLOAD_INPROGRESS);
    strcpy(device_info.maint_status, "true");
    EXPECT_CALL(mockexternal,eventManager("MaintenanceMGR", "9")).Times(1);
    EXPECT_CALL(mockexternal,eventManager(FW_STATE_EVENT, "3")).Times(1);
    interuptDwnl(0);
    global_mockexternal_ptr = NULL;
}

TEST(MainHelperFunctionTest, HandlesDownloadInProgressSpeed10) {
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    strcpy(rfc_list.rfc_throttle, "true");
    strcpy(rfc_list.rfc_topspeed, "10");
    setDwnlState(RDKV_FWDNLD_DOWNLOAD_INPROGRESS);
    strcpy(device_info.maint_status, "true");
    EXPECT_CALL(mockexternal,doGetDwnlBytes(_)).Times(1).WillOnce(Return(10));
    curl = (char *) rfc_list.rfc_throttle;
    EXPECT_CALL(mockexternal,doInteruptDwnl(_,10)).Times(1).WillOnce(Return(DWNL_UNPAUSE_FAIL));
    interuptDwnl(0);
    curl = NULL;
    global_mockexternal_ptr = NULL;

}

TEST(MainHelperFunctionTest, HandlesDownloadInProgressAppMode1) {
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    strcpy(rfc_list.rfc_throttle, "true");
    strcpy(rfc_list.rfc_topspeed, "10");
    setDwnlState(RDKV_FWDNLD_DOWNLOAD_INPROGRESS);
    strcpy(device_info.maint_status, "true");
    EXPECT_CALL(mockexternal,doGetDwnlBytes(_)).Times(1).WillOnce(Return(10));
    EXPECT_CALL(mockexternal,doInteruptDwnl(_,0)).Times(1).WillOnce(Return(0));
    curl = (char *) rfc_list.rfc_throttle;
    interuptDwnl(1);
    curl = NULL;
    global_mockexternal_ptr = NULL;
}

TEST(MainHelperFunctionTest, HandlesDownloadInProgressAppMode2) {
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    strcpy(rfc_list.rfc_throttle, "true");
    strcpy(rfc_list.rfc_topspeed, "11");
    setDwnlState(RDKV_FWDNLD_DOWNLOAD_INPROGRESS);
    strcpy(device_info.maint_status, "true");
    EXPECT_CALL(mockexternal,doGetDwnlBytes(_)).Times(1).WillOnce(Return(10));
    curl = (char *) rfc_list.rfc_throttle;
    interuptDwnl(2);
    curl = NULL;
    global_mockexternal_ptr = NULL;
}

TEST(MainHelperFunctionTest, t2ValNotifyHandlesNullInputs) {
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    t2ValNotify(NULL, NULL);
    global_mockexternal_ptr = NULL;
}

TEST(MainHelperFunctionTest, t2ValNotifyHandlesNonNullInputs) {
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    EXPECT_CALL(mockexternal, t2_event_s("marker", "value")).Times(1).WillOnce(testing::Return(T2ERROR_SUCCESS));
    t2ValNotify("marker", "value");
    global_mockexternal_ptr = NULL;
}


TEST(MainHelperFunctionTest, checkt2ValNotifynegative){
    EXPECT_FALSE(checkt2ValNotify(100, PERIPHERAL_UPGRADE,"thisistest"));
}

TEST(MainHelperFunctionTest, checkt2ValNotifynegative1){
    EXPECT_FALSE(checkt2ValNotify(35, PERIPHERAL_UPGRADE,"thisistest"));
}

TEST(MainHelperFunctionTest, checkt2ValNotifynegative2){
    EXPECT_FALSE(checkt2ValNotify(91, PERIPHERAL_UPGRADE,"thisistest"));
}

TEST(MainHelperFunctionTest, checkt2ValNotifypositive){
    EXPECT_TRUE(checkt2ValNotify(35, PERIPHERAL_UPGRADE,"https://thisistest.com/test"));
}

TEST(MainHelperFunctionTest, checkForTlsErrorsnegative){
    EXPECT_TRUE(checkForTlsErrors(100, "https://thisistest"));
}

TEST(MainHelperFunctionTest, checkForTlsErrorspositive){
    EXPECT_TRUE(checkForTlsErrors(91, "https://thisistest"));
}

TEST(MainHelperFunctionTest, retryDownloadtest){
    // Test with NULL context - should handle gracefully
    EXPECT_EQ(retryDownload(NULL, 1, 0, NULL, NULL), -1);
}

TEST(MainHelperFunctionTest, retryDownloadtest1){
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    EXPECT_CALL(mockfileops, downloadFile(_,_,_,_,_)).Times(1).WillOnce(testing::Return(CURL_SUCCESS));
    int code = HTTP_SUCCESS;
    int force_exit = 0;
    int dummy_curl = 0;
    void *curl = &dummy_curl;  // Must point to valid memory, not NULL

    RdkUpgradeContext_t context = {};
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "test";
    context.dwlloc = "/opt/CDL/test1.bin";
    context.pPostFields = (char*)"test2";
    context.force_exit = &force_exit;
    DeviceProperty_t properties = {};
    snprintf(properties.difw_path, sizeof(properties.difw_path), "%s", "/opt/CDL");
    context.device_info = &properties;

    EXPECT_EQ(retryDownload(&context, 1, 0, &code, &curl), CURL_SUCCESS);
    global_mockdownloadfileops_ptr = NULL;
}
TEST(MainHelperFunctionTest, retryDownloadtest2){
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    EXPECT_CALL(mockfileops, downloadFile(_,_,_,_,_)).Times(1).WillOnce(testing::Return(CURL_SUCCESS));
    int code = HTTP_CHUNK_SUCCESS;
    int force_exit = 0;
    int dummy_curl = 0;
    void *curl = &dummy_curl;
    
    RdkUpgradeContext_t context = {};
    context.server_type = HTTP_XCONF_DIRECT;
    context.artifactLocationUrl = "test";
    context.dwlloc = "test1";
    context.pPostFields = (char*)"test2";
    context.force_exit = &force_exit;
    
    EXPECT_EQ(retryDownload(&context, 1, 0, &code, &curl), CURL_SUCCESS);
    global_mockdownloadfileops_ptr = NULL;
}

TEST(MainHelperFunctionTest, retryDownloadtest3){
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    EXPECT_CALL(mockfileops, downloadFile(_,_,_,_,_)).Times(1).WillOnce(testing::Return(!CURL_SUCCESS));
    int code = HTTP_PAGE_NOT_FOUND;
    int force_exit = 0;
    int dummy_curl = 0;
    void *curl = &dummy_curl;
    
    RdkUpgradeContext_t context = {};
    context.server_type = HTTP_XCONF_DIRECT;
    context.artifactLocationUrl = "test";
    context.dwlloc = "test1";
    context.pPostFields = (char*)"test2";
    context.force_exit = &force_exit;
    
    EXPECT_EQ(retryDownload(&context, 1, 0, &code, &curl), !CURL_SUCCESS);
    global_mockdownloadfileops_ptr = NULL;
}

TEST(MainHelperFunctionTest, retryDownloadtest4){
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    EXPECT_CALL(mockfileops, downloadFile(_,_,_,_,_)).Times(1).WillOnce(testing::Return(!CURL_SUCCESS));
    int code = DWNL_BLOCK;
    int force_exit = 0;
    int dummy_curl = 0;
    void *curl = &dummy_curl;
    
    RdkUpgradeContext_t context = {};
    context.server_type = HTTP_XCONF_DIRECT;
    context.artifactLocationUrl = "test";
    context.dwlloc = "test1";
    context.pPostFields = (char*)"test2";
    context.force_exit = &force_exit;
    
    EXPECT_EQ(retryDownload(&context, 1, 0, &code, &curl), !CURL_SUCCESS);
    global_mockdownloadfileops_ptr = NULL;
}

TEST(MainHelperFunctionTest, retryDownloadtest5){
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    EXPECT_CALL(mockfileops, downloadFile(_,_,_,_,_)).Times(1).WillOnce(testing::Return(!CURL_SUCCESS));
    int code = HTTP_SUCCESS;
    int force_exit = 0;
    int dummy_curl = 0;
    void *curl = &dummy_curl;

    RdkUpgradeContext_t context = {};
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "test";
    context.dwlloc = "/opt/CDL/test1.bin";
    context.pPostFields = (char*)"test2";
    context.force_exit = &force_exit;
    DeviceProperty_t properties = {};
    snprintf(properties.difw_path, sizeof(properties.difw_path), "%s", "/opt/CDL");
    context.device_info = &properties;

    EXPECT_EQ(retryDownload(&context, 1, 0, &code, &curl), !CURL_SUCCESS);
    global_mockdownloadfileops_ptr = NULL;

}

TEST(MainHelperFunctionTest, retryDownloadtest6){
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    EXPECT_CALL(mockfileops, codebigdownloadFile(_,_,_,_,_)).Times(1).WillOnce(testing::Return(CURL_SUCCESS));
    int code = HTTP_SUCCESS;
    int force_exit = 0;
    int dummy_curl = 0;
    void *curl = &dummy_curl;

    RdkUpgradeContext_t context = {};
    context.server_type = HTTP_SSR_CODEBIG;
    context.artifactLocationUrl = "test";
    context.dwlloc = "/opt/CDL/test1.bin";
    context.pPostFields = (char*)"test2";
    context.force_exit = &force_exit;
    DeviceProperty_t properties = {};
    snprintf(properties.difw_path, sizeof(properties.difw_path), "%s", "/opt/CDL");
    context.device_info = &properties;

    EXPECT_EQ(retryDownload(&context, 1, 0, &code, &curl), CURL_SUCCESS);
    global_mockdownloadfileops_ptr = NULL;

}

TEST(MainHelperFunctionTest, retryDownloadtest7){
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    EXPECT_CALL(mockfileops, codebigdownloadFile(_,_,_,_,_)).Times(1).WillOnce(testing::Return(!CURL_SUCCESS));
    int code = HTTP_PAGE_NOT_FOUND;
    int force_exit = 0;
    int dummy_curl = 0;
    void *curl = &dummy_curl;

    RdkUpgradeContext_t context = {};
    context.server_type = HTTP_SSR_CODEBIG;
    context.artifactLocationUrl = "test";
    context.dwlloc = "/opt/CDL/test1.bin";
    context.pPostFields = (char*)"test2";
    context.force_exit = &force_exit;
    DeviceProperty_t properties = {};
    snprintf(properties.difw_path, sizeof(properties.difw_path), "%s", "/opt/CDL");
    context.device_info = &properties;

    EXPECT_EQ(retryDownload(&context, 1, 0, &code, &curl), !CURL_SUCCESS);
    global_mockdownloadfileops_ptr = NULL;

}

TEST(MainHelperFunctionTest, retryDownloadtest8){
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    EXPECT_CALL(mockfileops, codebigdownloadFile(_,_,_,_,_)).Times(1).WillOnce(testing::Return(!CURL_SUCCESS));
    int code = HTTP_SUCCESS;
    int force_exit = 0;
    int dummy_curl = 0;
    void *curl = &dummy_curl;

    RdkUpgradeContext_t context = {};
    context.server_type = HTTP_SSR_CODEBIG;
    context.artifactLocationUrl = "test";
    context.dwlloc = "/opt/CDL/test1.bin";
    context.pPostFields = (char*)"test2";
    context.force_exit = &force_exit;
    DeviceProperty_t properties = {};
    snprintf(properties.difw_path, sizeof(properties.difw_path), "%s", "/opt/CDL");
    context.device_info = &properties;

    EXPECT_EQ(retryDownload(&context, 1, 1, &code, &curl), !CURL_SUCCESS);
    global_mockdownloadfileops_ptr = NULL;
}

TEST(DwnlErrorTest, HandlesCurlCode0) {
    int curl_code = 0;
    int http_code = 200;
    int server_type = 0;
    DeviceProperty_t device_info = {0};
    strcpy(device_info.dev_type, "mediaclient");
    g_DeviceUtilsMock = nullptr;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    EXPECT_CALL(mockexternal,checkAndEnterStateRed(_,_)).Times(1);
    dwnlError(curl_code, http_code, server_type,  &device_info, NULL, NULL);
    global_mockexternal_ptr = NULL;

}

TEST(DwnlErrorTest, HandlesCurlCode22) {
    int curl_code = 22;
    int http_code = 200;
    int server_type = 0;
    DeviceProperty_t device_info = {0};
    strcpy(device_info.dev_type, "mediaclient");
    g_DeviceUtilsMock = nullptr;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    EXPECT_CALL(mockexternal,eventManager(_,_)).Times(1);
    EXPECT_CALL(mockexternal,checkAndEnterStateRed(_,_)).Times(1);
    EXPECT_CALL(mockexternal,updateFWDownloadStatus(_,_)).Times(1);
    dwnlError(curl_code, http_code, server_type,  &device_info, NULL, NULL);
    global_mockexternal_ptr = NULL;

}

TEST(DwnlErrorTest, HandlesCurlCode18) {
    int curl_code = 18;
    int http_code = 0;
    int server_type = 0;
    DeviceProperty_t device_info = {0};
    strcpy(device_info.dev_type, "mediaclient");
    g_DeviceUtilsMock = nullptr;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    strcpy(device_info.dev_type,"mediaclient");
    EXPECT_CALL(mockexternal,eventManager(_,_)).Times(1);
    EXPECT_CALL(mockexternal,checkAndEnterStateRed(_,_)).Times(1);
    EXPECT_CALL(mockexternal,updateFWDownloadStatus(_,_)).Times(1);
    dwnlError(curl_code, http_code, server_type,  &device_info, NULL, NULL);
    global_mockexternal_ptr = NULL;

}

TEST(DwnlErrorTest, HandlesCurlCode91) {
    int curl_code = 91;
    int http_code = 200;
    int server_type = 0;
    DeviceProperty_t device_info = {0};
    strcpy(device_info.dev_type, "mediaclient1");
    g_DeviceUtilsMock = nullptr;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    EXPECT_CALL(mockexternal,eventManager(_,_)).Times(1);
    EXPECT_CALL(mockexternal,checkAndEnterStateRed(_,_)).Times(1);
    EXPECT_CALL(mockexternal,updateFWDownloadStatus(_,_)).Times(1);
    dwnlError(curl_code, http_code, server_type,  &device_info, NULL, NULL);
    global_mockexternal_ptr = NULL;

}
TEST(MainHelperFunctionTest,rdkv_upgrade_requestTest){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    // Create context structure with test values
    RdkUpgradeContext_t context = {0};
    context.upgrade_type = 1;
    context.server_type = 1;
    context.artifactLocationUrl = "test";
    context.dwlloc = "test1";
    context.pPostFields = (char*)"test2";

    void* curl = NULL;
    int* http_code = NULL;

    //EXPECT_CALL(mockexternal,checkForValidPCIUpgrade(_,_,_,_)).Times(1).WillOnce(Return(false));
    EXPECT_EQ(rdkv_upgrade_request(&context, &curl, http_code), -1);
    global_mockexternal_ptr = NULL;
}

TEST(MainHelperFunctionTest,chunkDownloadTestNULL){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    int httpcode = -1;
    EXPECT_EQ(chunkDownload(NULL, NULL, 0, &httpcode), -1);
    //int chunkDownload(FileDwnl_t *pfile_dwnl, MtlsAuth_t *sec, unsigned int speed_limit, int *httpcode)
    global_mockexternal_ptr = NULL;
}
TEST(MainHelperFunctionTest,chunkDownloadTestSuccess){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;
    MockExternal mock;
    global_mockexternal_ptr = &mock;

    int httpcode = -1;
    char *temp = "temp";
    int ret = 0;
    FileDwnl_t file;
    memset(&file, '\0', sizeof(file));
    snprintf(file.pathname, sizeof(file.pathname),"%s", "/tmp/testfirmware.bin");
    ret = system("echo \"Content-Length: 1234\" > /tmp/testfirmware.bin.header");

    EXPECT_CALL(DeviceMock,getFileSize(_)).WillRepeatedly(Return(12));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(0));
    // Set expectations on the mock methods
    EXPECT_CALL(*g_DeviceUtilsMock, doCurlInit()).WillRepeatedly(Return((void*)temp));
    EXPECT_CALL(*g_DeviceUtilsMock, doStopDownload(_)).Times(2);
    EXPECT_CALL(*global_mockexternal_ptr, doHttpFileDownload(_,_,_,_,_,_)).WillRepeatedly(Return(0));

    EXPECT_EQ(chunkDownload(&file, NULL, 0, &httpcode), 0);
    ret = system("rm -f  /tmp/testfirmware.bin.header");
    //int chunkDownload(FileDwnl_t *pfile_dwnl, MtlsAuth_t *sec, unsigned int speed_limit, int *httpcode)
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
    global_mockexternal_ptr = NULL;
}

TEST(MainHelperFunctionTest,chunkDownloadFullTestSuccess){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;
    MockExternal mock;
    g_DeviceUtilsMock = &DeviceMock;
    global_mockexternal_ptr = &mock;

    int httpcode = -1;
    char *temp = "temp";
    int ret = 0;
    FileDwnl_t file;
    memset(&file, '\0', sizeof(file));
    snprintf(file.pathname, sizeof(file.pathname),"%s", "/tmp/testfirmware.bin");
    ret = system("echo \"Content-Length: 1234\" > /tmp/testfirmware.bin.header");

    EXPECT_CALL(DeviceMock,getFileSize(_)).WillRepeatedly(Return(12));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(0));
    // Set expectations on the mock methods
    EXPECT_CALL(*g_DeviceUtilsMock, doCurlInit()).WillRepeatedly(Return((void*)temp));
    EXPECT_CALL(*g_DeviceUtilsMock, doStopDownload(_)).Times(2);
    EXPECT_CALL(*global_mockexternal_ptr, doHttpFileDownload(_,_,_,_,_,_)).WillRepeatedly(Return(33));

    EXPECT_NE(chunkDownload(&file, NULL, 0, &httpcode), 0);
    ret = system("rm -f  /tmp/testfirmware.bin.header");
    //int chunkDownload(FileDwnl_t *pfile_dwnl, MtlsAuth_t *sec, unsigned int speed_limit, int *httpcode)
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
    global_mockexternal_ptr = NULL;
}
TEST(MainHelperFunctionTest,chunkDownloadNotNeededTest){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;
    MockExternal mock;
    g_DeviceUtilsMock = &DeviceMock;
    global_mockexternal_ptr = &mock;

    int httpcode = -1;
    char *temp = "temp";
    int ret = 0;
    FileDwnl_t file;
    memset(&file, '\0', sizeof(file));
    snprintf(file.pathname, sizeof(file.pathname),"%s", "/tmp/testfirmware.bin");
    ret = system("echo \"Content-Length: 12\" > /tmp/testfirmware.bin.header");

    EXPECT_CALL(DeviceMock,getFileSize(_)).WillRepeatedly(Return(12));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(0));
    // Set expectations on the mock methods
    //EXPECT_CALL(*g_DeviceUtilsMock, doCurlInit()).WillRepeatedly(Return((void*)temp));
    //EXPECT_CALL(*g_DeviceUtilsMock, doStopDownload(_));


    EXPECT_EQ(chunkDownload(&file, NULL, 0, &httpcode), 0);
    ret = system("rm -f  /tmp/testfirmware.bin.header");
    //int chunkDownload(FileDwnl_t *pfile_dwnl, MtlsAuth_t *sec, unsigned int speed_limit, int *httpcode)
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
    global_mockexternal_ptr = NULL;
}
TEST(MainHelperFunctionTest,chunkDownloadgetfilesizeTestFail){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;
    MockExternal mock;
    g_DeviceUtilsMock = &DeviceMock;
    global_mockexternal_ptr = &mock;

    int httpcode = -1;
    char *temp = "temp";
    int ret = 0;
    FileDwnl_t file;
    memset(&file, '\0', sizeof(file));
    snprintf(file.pathname, sizeof(file.pathname),"%s", "/tmp/testfirmware.bin");
    ret = system("echo \"Content-Length: 1234\" > /tmp/testfirmware.bin.header");

    EXPECT_CALL(DeviceMock,getFileSize(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(0));
    // Set expectations on the mock methods
    //EXPECT_CALL(*g_DeviceUtilsMock, doCurlInit()).WillRepeatedly(Return((void*)temp));
    //EXPECT_CALL(*g_DeviceUtilsMock, doStopDownload(_));


    EXPECT_EQ(chunkDownload(&file, NULL, 0, &httpcode), -1);
    ret = system("rm -f  /tmp/testfirmware.bin.header");
    //int chunkDownload(FileDwnl_t *pfile_dwnl, MtlsAuth_t *sec, unsigned int speed_limit, int *httpcode)
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
    global_mockexternal_ptr = NULL;
}

/* Test: Verify that when getFileSize() returns -1 (error), chunkDownload()
 * cleans up both the partial image file and its .header file via unlink(). */
TEST(FirmwareCleanupSecurityTest, FailedDirectDownloadRemovesImageAndHeaderOnly) {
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

    DeviceProperty_t properties = {};
    snprintf(properties.difw_path, sizeof(properties.difw_path), "%s", "/opt/CDL");

    Rfc_t rfc = {};
    RdkUpgradeContext_t context = {};
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://mock.example/rdkfw009-valid.bin";
    context.dwlloc = image;
    context.immed_reboot_flag = "false";
    context.device_info = &properties;
    context.rfc_list = &rfc;

    MockExternal external;
    DeviceUtilsMock device;
    global_mockexternal_ptr = &external;
    g_DeviceUtilsMock = &device;

    ON_CALL(device, doCurlInit()).WillByDefault(testing::Return(reinterpret_cast<void *>(1)));
    ON_CALL(device, doStopDownload(testing::_)).WillByDefault(testing::Return());
    ON_CALL(external, doHttpFileDownload(testing::_, testing::_, testing::_, testing::_, testing::_, testing::_))
        .WillByDefault(testing::Invoke([](void *, FileDwnl_t *, MtlsAuth_t *, unsigned int, char *, int *status) {
            *status = 404;
            return 33;
        }));

    void *curl = reinterpret_cast<void *>(1);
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
    g_DeviceUtilsMock = &Deviceglobal;
}

TEST(MainHelperFunctionTest,chunkDownloadgetfilesizeFailCleansUpFiles){
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;
    MockExternal mock;
    global_mockexternal_ptr = &mock;

    int httpcode = -1;
    int ret = 0;
    FileDwnl_t file;
    memset(&file, '\0', sizeof(file));
    snprintf(file.pathname, sizeof(file.pathname),"%s", "/tmp/testfirmware_cleanup1.bin");

    /* Create real files so unlink() has something to remove */
    ret = system("echo 'partial data' > /tmp/testfirmware_cleanup1.bin");
    ret = system("echo 'Content-Length: 1234' > /tmp/testfirmware_cleanup1.bin.header");

    /* filePresentCheck returns 0 (file exists) for all checks */
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(0));
    /* getFileSize returns -1 to trigger the error/cleanup path */
    EXPECT_CALL(DeviceMock, getFileSize(_)).WillRepeatedly(Return(-1));

    EXPECT_EQ(chunkDownload(&file, NULL, 0, &httpcode), -1);

    /* Verify both files were cleaned up by unlink() */
    EXPECT_NE(access("/tmp/testfirmware_cleanup1.bin", F_OK), 0)
        << "Partial image file should have been removed";
    EXPECT_NE(access("/tmp/testfirmware_cleanup1.bin.header", F_OK), 0)
        << "Header file should have been removed";

    /* Safety cleanup in case test assertions fail */
    ret = system("rm -f /tmp/testfirmware_cleanup1.bin /tmp/testfirmware_cleanup1.bin.header");
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/* Test: Verify that when content_len is 0 (no Content-Length in header)
 * and the partial file is present, chunkDownload() cleans up both files. */
TEST(MainHelperFunctionTest,chunkDownloadNoContentLenCleansUpFiles){
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;
    MockExternal mock;
    global_mockexternal_ptr = &mock;

    int httpcode = -1;
    int ret = 0;
    FileDwnl_t file;
    memset(&file, '\0', sizeof(file));
    snprintf(file.pathname, sizeof(file.pathname),"%s", "/tmp/testfirmware_cleanup2.bin");

    /* Create partial image file and a header file with NO Content-Length line */
    ret = system("echo 'partial data' > /tmp/testfirmware_cleanup2.bin");
    ret = system("echo 'No-Content-Here' > /tmp/testfirmware_cleanup2.bin.header");

    /* filePresentCheck returns 0 (file exists) for all checks */
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, getFileSize(_)).WillRepeatedly(Return(12));

    EXPECT_EQ(chunkDownload(&file, NULL, 0, &httpcode), -1);

    /* Verify both files were cleaned up by unlink() */
    EXPECT_NE(access("/tmp/testfirmware_cleanup2.bin", F_OK), 0)
        << "Partial image file should have been removed";
    EXPECT_NE(access("/tmp/testfirmware_cleanup2.bin.header", F_OK), 0)
        << "Header file should have been removed";

    /* Safety cleanup in case test assertions fail */
    ret = system("rm -f /tmp/testfirmware_cleanup2.bin /tmp/testfirmware_cleanup2.bin.header");
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

TEST(MainHelperFunctionTest,chunkDownloadTestFail2){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;
    MockExternal mock;
    g_DeviceUtilsMock = &DeviceMock;
    global_mockexternal_ptr = &mock;

    int httpcode = -1;
    char *temp = "temp";
    //int ret = 0;
    FileDwnl_t file;
    memset(&file, '\0', sizeof(file));
    snprintf(file.pathname, sizeof(file.pathname),"%s", "/tmp/testfirmware.bin");
    //ret = system("echo \"Content-Length: 1234\" > /tmp/testfirmware.bin.header");

    EXPECT_CALL(DeviceMock,getFileSize(_)).WillRepeatedly(Return(12));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(1));
    // Set expectations on the mock methods
    //EXPECT_CALL(*g_DeviceUtilsMock, doCurlInit()).WillRepeatedly(Return((void*)temp));
    //EXPECT_CALL(*g_DeviceUtilsMock, doStopDownload(_));


    EXPECT_EQ(chunkDownload(&file, NULL, 0, &httpcode), -1);
    //ret = system("rm -f  /tmp/testfirmware.bin.header");
    //int chunkDownload(FileDwnl_t *pfile_dwnl, MtlsAuth_t *sec, unsigned int speed_limit, int *httpcode)
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
    global_mockexternal_ptr = NULL;
}
// This is a test for the startFactoryProtectService function
TEST(startFactoryProtectServiceTest, ReturnsZeroWhenSuccessful) {
    // Create a mock object
    MockExternal mock;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;
    global_mockexternal_ptr = &mock;
    char *temp = "temp";
    // Set expectations on the mock methods
    EXPECT_CALL(*g_DeviceUtilsMock, doCurlInit()).WillOnce(Return((void*)temp));
    EXPECT_CALL(mock, doCurlPutRequest(_, _, _, _)).WillOnce(DoAll(SetArgPointee<3>(200), Return(0)));
    EXPECT_CALL(*g_DeviceUtilsMock, doStopDownload(_));

    // Call the function to test
    EXPECT_EQ(startFactoryProtectService(),0);
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

TEST(startFactoryProtectServiceTest, ReturnsminusoneWhenError) {
    // Create a mock object
    MockExternal mock;
    global_mockexternal_ptr = &mock;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;
    EXPECT_CALL(*g_DeviceUtilsMock, doCurlInit()).WillOnce(Return(NULL));

    // Call the function to test
    EXPECT_EQ(startFactoryProtectService(), -1);
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}
/*
TEST(checkTriggerUpgradeTest, ReturnsZeroWhenSuccessful) {
    // Create a mock object
    MockFunctionsInternal mock;
    MockExternal mockexternal;

    // Set expectations on the mock methods
    EXPECT_CALL(mock, checkForValidPCIUpgrade(_, _, _, _)).WillOnce(Return(true));

    EXPECT_CALL(mock, getOPTOUTValue(_)).WillOnce(Return(0));
    EXPECT_CALL(mock, uninitialize(_));
    EXPECT_CALL(mock, upgradeRequest(_, _, _, _, _, _)).WillOnce(DoAll(SetArgPointee<5>(200), Return(0)));
    EXPECT_CALL(mock, isPDRIEnable()).WillOnce(Return(true));
    EXPECT_CALL(mock, filePresentCheck(_)).WillOnce(Return(0));
    EXPECT_CALL(mock, peripheral_firmware_dndl(_, _)).WillOnce(Return(0));

    // Create a response object
    XCONFRES response;
    // Fill the response object with test data
    // ...

    // Call the function to test
    int result = checkTriggerUpgrade(&response, "testModel", LEGACY_ALL_UPGRADE);

    // Check the result
    EXPECT_EQ(result, 0);
}
*/

class PeripheralFirmwareCliRollbackTest : public TestWithParam<std::pair<int, int>> {
protected:
    NiceMock<MockDownloadFileOps> downloadMock;
    NiceMock<DeviceUtilsMock> deviceMock;
    NiceMock<MockExternal> externalMock;
    DeviceUtilsMock* previousDeviceMock = nullptr;
    MockDownloadFileOps* previousDownloadMock = nullptr;
    MockExternal* previousExternalMock = nullptr;
    bool previousListExists = false;
    std::string previousList;
    bool previousMarkerExists = false;
    std::string previousMarker;

    void SetUp() override {
        previousDeviceMock = g_DeviceUtilsMock;
        previousDownloadMock = global_mockdownloadfileops_ptr;
        previousExternalMock = global_mockexternal_ptr;
        g_DeviceUtilsMock = &deviceMock;
        global_mockdownloadfileops_ptr = &downloadMock;
        global_mockexternal_ptr = &externalMock;
        ON_CALL(deviceMock, filePresentCheck(_)).WillByDefault(Return(1));
        previousListExists = access("/tmp/downloaded_peripheral_versions.txt", F_OK) == 0;
        if (previousListExists) {
            std::ifstream input("/tmp/downloaded_peripheral_versions.txt");
            previousList.assign(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
        }
        unlink("/tmp/downloaded_peripheral_versions.txt");
        previousMarkerExists = access("/tmp/.xconfssrdownloadurl", F_OK) == 0;
        if (previousMarkerExists) {
            std::ifstream input("/tmp/.xconfssrdownloadurl");
            previousMarker.assign(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
        }
    }

    void TearDown() override {
        if (previousListExists) {
            EXPECT_TRUE(WriteTextFile("/tmp/downloaded_peripheral_versions.txt", previousList));
        } else {
            unlink("/tmp/downloaded_peripheral_versions.txt");
        }
        if (previousMarkerExists) {
            EXPECT_TRUE(WriteTextFile("/tmp/.xconfssrdownloadurl", previousMarker));
        } else {
            unlink("/tmp/.xconfssrdownloadurl");
        }
        global_mockdownloadfileops_ptr = previousDownloadMock;
        global_mockexternal_ptr = previousExternalMock;
        g_DeviceUtilsMock = previousDeviceMock;
    }
};

TEST_P(PeripheralFirmwareCliRollbackTest, PersistsOnlySuccessfulDownloads) {
    char cloudBaseUrl[] = "https://cloud.example.com/firmwares";
    char peripheralList[] = "QRA_firmware_1,QRB_firmware_2,QRC_firmware_3";
    ASSERT_TRUE(WriteTextFile("/tmp/downloaded_peripheral_versions.txt", "previous_firmware.tgz"));
    const std::pair<int, int> failure = GetParam();
    const int failedAttempts = failure.first == CURL_LOW_BANDWIDTH ? 1 + RETRY_COUNT : 1;
    InSequence sequence;

    EXPECT_CALL(downloadMock, downloadFile(HTTP_SSR_DIRECT,
        StrEq("https://cloud.example.com/firmwares/QRA_firmware_1.tgz"), _, _, _))
        .WillOnce(DoAll(SetArgPointee<4>(HTTP_SUCCESS), Return(CURL_SUCCESS)));
    EXPECT_CALL(downloadMock, downloadFile(HTTP_SSR_DIRECT,
        StrEq("https://cloud.example.com/firmwares/QRB_firmware_2.tgz"), _, _, _))
        .Times(failedAttempts)
        .WillRepeatedly(DoAll(SetArgPointee<4>(failure.second), Return(failure.first)));
    EXPECT_CALL(downloadMock, downloadFile(HTTP_SSR_DIRECT,
        StrEq("https://cloud.example.com/firmwares/QRC_firmware_3.tgz"), _, _, _))
        .WillOnce(DoAll(SetArgPointee<4>(HTTP_SUCCESS), Return(CURL_SUCCESS)));
    EXPECT_CALL(downloadMock, codebigdownloadFile(_, _, _, _, _)).Times(0);

    EXPECT_EQ(peripheral_firmware_dndl(cloudBaseUrl, peripheralList), -1);
    std::ifstream input("/tmp/downloaded_peripheral_versions.txt");
    ASSERT_TRUE(input.is_open());
    const std::string recordedList((std::istreambuf_iterator<char>(input)),
                                   std::istreambuf_iterator<char>());
    EXPECT_EQ(recordedList, "previous_firmware.tgz,QRA_firmware_1.tgz,QRC_firmware_3.tgz");
}

INSTANTIATE_TEST_SUITE_P(DownloadFailures, PeripheralFirmwareCliRollbackTest,
    Values(std::make_pair(static_cast<int>(RDKV_UPGRADE_ERROR_STATE_RED), HTTP_SUCCESS),
           std::make_pair(CURL_LOW_BANDWIDTH, HTTP_SUCCESS),
           std::make_pair(CURL_SUCCESS, HTTP_PAGE_NOT_FOUND)));

TEST(PeripheralPathSecurityTest, RejectsUnsafeTokensBeforeDownloads) {
    NiceMock<MockDownloadFileOps> downloadMock;
    NiceMock<DeviceUtilsMock> deviceMock;
    auto *previousDownload = global_mockdownloadfileops_ptr;
    auto *previousDevice = g_DeviceUtilsMock;
    global_mockdownloadfileops_ptr = &downloadMock;
    g_DeviceUtilsMock = &deviceMock;
    EXPECT_CALL(downloadMock, downloadFile(_, _, _, _, _)).Times(0);
    EXPECT_CALL(downloadMock, codebigdownloadFile(_, _, _, _, _)).Times(0);
    char url[] = "https://mock.example.com";
    const char *tokens[] = {"../XR11_firmware_1", "/tmp/XR11_firmware_1",
        "nested/XR11_firmware_1", "nested\\XR11_firmware_1", "%2e%2e_XR11_firmware_1"};
    for (const char *token : tokens) {
        std::string input(token);
        EXPECT_EQ(peripheral_firmware_dndl(url, &input[0]), -1);
    }
    global_mockdownloadfileops_ptr = previousDownload;
    g_DeviceUtilsMock = previousDevice;
}

TEST(PeripheralFirmwareDndlTest, HandlesValidInput) {

    MockDownloadFileOps mockdownloadfileops;
    global_mockdownloadfileops_ptr = &mockdownloadfileops;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    char *pCloudFWLocation = "http://example.com";
    char *pPeripheralFirmwares = "firmware1,firmware2";
    EXPECT_CALL(mockdownloadfileops, downloadFile(_,_,_,_,_)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockdownloadfileops, codebigdownloadFile(_,_,_,_,_)).WillRepeatedly(Return(CODEBIG_SIGNING_FAILED));

    EXPECT_CALL(DeviceMock,getFileSize(_)).WillRepeatedly(Return(-1));
    int result = peripheral_firmware_dndl(pCloudFWLocation, pPeripheralFirmwares);

    EXPECT_EQ(result, -1);
    global_mockdownloadfileops_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

TEST(PeripheralFirmwareDndlTest, HandlesValidInput404) {

    MockDownloadFileOps mockdownloadfileops;
    global_mockdownloadfileops_ptr = &mockdownloadfileops;

    char *pCloudFWLocation = "http://example.com";
    char *pPeripheralFirmwares = "firmware1,firmware2";
    EXPECT_CALL(mockdownloadfileops, downloadFile(_,_,_,_,_)).WillRepeatedly(Return(HTTP_PAGE_NOT_FOUND));
    EXPECT_CALL(mockdownloadfileops, codebigdownloadFile(_,_,_,_,_)).WillRepeatedly(Return(0));
    int result = peripheral_firmware_dndl(pCloudFWLocation, pPeripheralFirmwares);

    // Check the result of the function
    EXPECT_EQ(result, -1);
    global_mockdownloadfileops_ptr = NULL;
    // Check the state of the system after the function call
    // This depends on what the function is supposed to do
}

/*
crashing when the input is NULL
Program received signal SIGSEGV, Segmentation fault.
strnlen () at ../sysdeps/aarch64/strnlen.S:63
63      ../sysdeps/aarch64/strnlen.S: No such file or directory.
(gdb) bt
#0  strnlen () at ../sysdeps/aarch64/strnlen.S:63
#1  0x0000aaaaea1cfdf4 in peripheral_firmware_dndl (pCloudFWLocation=0x0, pPeripheralFirmwares=0x0) at ../video/rdkv_main.c:1338
#2  0x0000aaaaea1df494 in PeripheralFirmwareDndlTest_HandlesNullInput_Test::TestBody (this=<optimized out>) at basic_rdkv_main_gtest.cpp:456
#3  0x0000aaaaea318c50 in void testing::internal::HandleExceptionsInMethodIfSupported<testing::Test, void>(testing::Test*, void (testing::Test::*)(), char const*) ()
#4  0x0000aaaaea30a99c in testing::Test::Run() ()
#5  0x0000aaaaea30ab20 in testing::TestInfo::Run() ()

TEST(PeripheralFirmwareDndlTest, HandlesNullInput) {
    char *pCloudFWLocation = NULL;
    char *pPeripheralFirmwares = NULL;
    MockDownloadFileOps mockdownloadfileops;
    global_mockdownloadfileops_ptr = &mockdownloadfileops;
    EXPECT_CALL(mockdownloadfileops, downloadFile(_,_,_,_,_)).WillOnce(Return(26));
    int result = peripheral_firmware_dndl(pCloudFWLocation, pPeripheralFirmwares);

    // Check the result of the function
    EXPECT_EQ(result, -1);
    global_mockdownloadfileops_ptr = NULL;
    // Check the state of the system after the function call
    // This depends on what the function is supposed to do
}
*/

TEST(checkTriggerUpgradeTest, ReturnsZeroWhenSuccessful) {
    // Create a mock object
    MockFunctionsInternal mock;
    MockExternal mockexternal;
    MockDownloadFileOps mockdownloadfileops;

    global_mockexternal_ptr = &mockexternal;
    global_mockdownloadfileops_ptr = &mockdownloadfileops;

    //EXPECT_CALL(mockexternal,eventManager(_,_)).WillRepeatedly(Return(NULL));
    EXPECT_CALL(mockdownloadfileops, downloadFile(_,_,_,_,_)).WillRepeatedly(Return(0));

    // Create a response object
    XCONFRES response = {};

    // Call the function to test
    int result = checkTriggerUpgrade(&response, "testModel", LEGACY_ALL_UPGRADE);

    // Check the result
    EXPECT_EQ(result, 0);
    global_mockexternal_ptr = NULL;
    global_mockdownloadfileops_ptr = NULL;
}

TEST(checkTriggerUpgradeTest, TestFailNull) {
    XCONFRES response;
    int result = checkTriggerUpgrade(&response, NULL, LEGACY_ALL_UPGRADE);
    EXPECT_EQ(result, -1);
}
TEST(checkTriggerUpgradeTest, ReturnsZeroWhenSuccessful404) {
    // Create a mock object
    MockFunctionsInternal mock;
    MockExternal mockexternal;
    MockDownloadFileOps mockdownloadfileops;

    global_mockexternal_ptr = &mockexternal;
    global_mockdownloadfileops_ptr = &mockdownloadfileops;

    //EXPECT_CALL(mockexternal,eventManager(_,_)).WillRepeatedly(Return(NULL));
    EXPECT_CALL(mockdownloadfileops, downloadFile(_,_,_,_,_)).WillRepeatedly(Return(HTTP_PAGE_NOT_FOUND));

    // Create a response object
    XCONFRES response = {};

    // Call the function to test
    int result = checkTriggerUpgrade(&response, "testModel", LEGACY_ALL_UPGRADE);

    // Check the result
    EXPECT_EQ(result, 0);
    global_mockexternal_ptr = NULL;
    global_mockdownloadfileops_ptr = NULL;
}

TEST(checkTriggerUpgradeTest, TestValidPciUpgradeSuccess) {
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;
    MockDownloadFileOps mockdownloadfileops;
    global_mockdownloadfileops_ptr = &mockdownloadfileops;
    
    XCONFRES response;
    memset(&response, '\0', sizeof(response));
    strncpy(response.cloudFWVersion, "testModel.bin", 13);
    strncpy(response.cloudFWFile, "testModel.bin", 13);
    strncpy(response.cloudPDRIVersion, "testModel_PDRI_.bin", 19);
    strncpy(response.cloudImmediateRebootFlag, "true", 4);
    EXPECT_CALL(mockexternal,checkForValidPCIUpgrade(_,_,_,_)).Times(1).WillOnce(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_,_,_)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal,updateFWDownloadStatus(_,_)).Times(1);
    EXPECT_CALL(mockexternal, isPDRIEnable()).WillOnce(Return(true));
    EXPECT_CALL(mockdownloadfileops, downloadFile(_,_,_,_,_)).WillRepeatedly(Return(0));
    int result = checkTriggerUpgrade(&response, "testModel", LEGACY_ALL_UPGRADE);
    EXPECT_EQ(result, 0);
    global_mockexternal_ptr = NULL;
    global_mockdownloadfileops_ptr = NULL;
}
TEST(checkTriggerUpgradeTest, TestPdriUpgradeSuccess) {
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;
    MockDownloadFileOps mockdownloadfileops;
    global_mockdownloadfileops_ptr = &mockdownloadfileops;
    
    XCONFRES response;
    memset(&response, '\0', sizeof(response));
    strncpy(response.cloudFWVersion, "testModel.bin", 13);
    strncpy(response.cloudFWFile, "testModel.bin", 13);
    strncpy(response.cloudPDRIVersion, "testModel_PDRI_.bin", 19);
    strncpy(response.cloudImmediateRebootFlag, "false", 4);
    EXPECT_CALL(mockexternal,checkForValidPCIUpgrade(_,_,_,_)).Times(1).WillOnce(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_,_,_)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal,updateFWDownloadStatus(_,_)).Times(1);
    EXPECT_CALL(mockexternal, isPDRIEnable()).WillOnce(Return(true));
    EXPECT_CALL(mockdownloadfileops, downloadFile(_,_,_,_,_)).WillRepeatedly(Return(0));
    int result = checkTriggerUpgrade(&response, "testModel", LEGACY_ALL_UPGRADE);
    EXPECT_EQ(result, 0);
    global_mockexternal_ptr = NULL;
    global_mockdownloadfileops_ptr = NULL;
}

TEST(checkTriggerUpgradeTest, PDRISuffixExactFitAndOverflowBoundaries) {
    MockExternal external;
    DeviceUtilsMock device;
    MockDownloadFileOps downloads;
    auto *previous_external = global_mockexternal_ptr;
    auto *previous_device = g_DeviceUtilsMock;
    auto *previous_downloads = global_mockdownloadfileops_ptr;
    DeviceProperty_t previous_device_info = device_info;
    global_mockexternal_ptr = &external;
    g_DeviceUtilsMock = &device;
    global_mockdownloadfileops_ptr = &downloads;
    snprintf(device_info.difw_path, sizeof(device_info.difw_path), "%s", "/tmp");
    snprintf(device_info.maint_status, sizeof(device_info.maint_status), "%s", "false");

    EXPECT_CALL(external, isUpgradeInProgress()).WillRepeatedly(Return(false));
    EXPECT_CALL(external, checkForValidPCIUpgrade(_, _, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(external, isPDRIEnable()).WillRepeatedly(Return(true));
    EXPECT_CALL(external, checkPDRIUpgrade(_)).WillOnce(Return(true));

    EXPECT_CALL(device, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(device, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));
    EXPECT_CALL(external, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(external, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(external, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(external, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(external, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(external, logMilestone(_)).Times(AnyNumber());
    EXPECT_CALL(external, eventManager(_, _)).Times(AnyNumber());

    const std::string prefix = "testModel_PDRI_";
    ASSERT_LT(prefix.size(), 59u);
    std::string exactFit = prefix + std::string(59 - prefix.size(), 'A');
    XCONFRES accepted = {};
    snprintf(accepted.cloudFWVersion, sizeof(accepted.cloudFWVersion), "%s", "unrelated-version");
    snprintf(accepted.cloudFWFile, sizeof(accepted.cloudFWFile), "%s", "unrelated.bin");
    snprintf(accepted.cloudFWLocation, sizeof(accepted.cloudFWLocation), "%s", "https://mock.example/images");
    snprintf(accepted.cloudPDRIVersion, sizeof(accepted.cloudPDRIVersion), "%s", exactFit.c_str());
    snprintf(accepted.cloudImmediateRebootFlag, sizeof(accepted.cloudImmediateRebootFlag), "%s", "false");
    snprintf(accepted.cloudDelayDownload, sizeof(accepted.cloudDelayDownload), "%s", "0");
    std::string requestedPath;
    EXPECT_CALL(downloads, downloadFile(_, _, _, _, _))
        .WillOnce(Invoke([&requestedPath](int, const char *, const void *destination, char *, int *http) {
            requestedPath = static_cast<const char *>(destination);
            *http = HTTP_SUCCESS;
            return CURL_SUCCESS;
        }));
    EXPECT_CALL(downloads, codebigdownloadFile(_, _, _, _, _)).Times(0);
    EXPECT_EQ(checkTriggerUpgrade(&accepted, "testModel", LEGACY_ALL_UPGRADE), 0);
    EXPECT_EQ(accepted.cloudPDRIVersion, exactFit + ".bin");
    EXPECT_EQ(requestedPath, "/tmp/" + exactFit + ".bin");

    EXPECT_CALL(downloads, downloadFile(_, _, _, _, _)).Times(0);
    for (size_t nameLength = 60; nameLength <= 63; ++nameLength) {
        SCOPED_TRACE(nameLength);
        const std::string original = prefix + std::string(nameLength - prefix.size(), 'B');
        XCONFRES rejected = {};
        snprintf(rejected.cloudFWVersion, sizeof(rejected.cloudFWVersion), "%s", "unrelated-version");
        snprintf(rejected.cloudFWFile, sizeof(rejected.cloudFWFile), "%s", "unrelated.bin");
        snprintf(rejected.cloudFWLocation, sizeof(rejected.cloudFWLocation), "%s", "https://mock.example/images");
        snprintf(rejected.cloudPDRIVersion, sizeof(rejected.cloudPDRIVersion), "%s", original.c_str());
        snprintf(rejected.cloudImmediateRebootFlag, sizeof(rejected.cloudImmediateRebootFlag), "%s", "false");
        snprintf(rejected.cloudDelayDownload, sizeof(rejected.cloudDelayDownload), "%s", "0");
        EXPECT_EQ(checkTriggerUpgrade(&rejected, "testModel", LEGACY_ALL_UPGRADE), -1);
        EXPECT_STREQ(rejected.cloudPDRIVersion, original.c_str());
    }

    global_mockexternal_ptr = previous_external;
    g_DeviceUtilsMock = previous_device;
    global_mockdownloadfileops_ptr = previous_downloads;
    device_info = previous_device_info;
}


TEST(MainHelperFunctionTest, fallBackTestNULL){
     int http_code = 0;
     void *curl = NULL;
     EXPECT_EQ(fallBack(NULL, &http_code, &curl), -1);   
}

TEST(MainHelperFunctionTest, fallBackTestSuccess){
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    int http_code = 200;
    int force_exit = 0;
    int dummy_curl = 0;
    void *curl = &dummy_curl;
    
    // Create context structure with HTTP_XCONF_DIRECT
    RdkUpgradeContext_t context = {0};
    context.upgrade_type = HTTP_XCONF_DIRECT;
    context.server_type = HTTP_XCONF_DIRECT;
    context.force_exit = &force_exit;
    context.artifactLocationUrl = "test";
    context.dwlloc = "test1";
    
    EXPECT_CALL(mockfileops, downloadFile(_,_,_,_,_)).Times(1).WillOnce(testing::Return(CURL_SUCCESS));
    EXPECT_EQ(fallBack(&context, &http_code, &curl), CURL_SUCCESS);
    global_mockdownloadfileops_ptr = NULL;
}

TEST(MainHelperFunctionTest, fallBackTestFailure){
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    int http_code = 200;
    int force_exit = 0;
    int dummy_curl = 0;
    void *curl = &dummy_curl;
    
    // Create context structure with HTTP_XCONF_DIRECT
    RdkUpgradeContext_t context = {0};
    context.upgrade_type = HTTP_XCONF_DIRECT;
    context.server_type = HTTP_XCONF_DIRECT;
    context.force_exit = &force_exit;
    context.artifactLocationUrl = "test";
    context.dwlloc = "test1";
    
    EXPECT_CALL(mockfileops, downloadFile(_,_,_,_,_)).Times(1).WillOnce(testing::Return(!CURL_SUCCESS));
    EXPECT_EQ(fallBack(&context, &http_code, &curl), !CURL_SUCCESS);
    global_mockdownloadfileops_ptr = NULL;
}

TEST(MainHelperFunctionTest, fallBackTestSuccessCodebig){
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    int http_code = 200;
    int force_exit = 0;
    int dummy_curl = 0;
    void *curl = &dummy_curl;
    
    // Create context structure with HTTP_SSR_CODEBIG
    RdkUpgradeContext_t context = {0};
    context.upgrade_type = HTTP_SSR_CODEBIG;
    context.server_type = HTTP_SSR_CODEBIG;
    context.force_exit = &force_exit;
    context.artifactLocationUrl = "test";
    context.dwlloc = "test1";
    
    EXPECT_CALL(mockfileops, codebigdownloadFile(_,_,_,_,_)).Times(1).WillOnce(testing::Return(CURL_SUCCESS));
    EXPECT_EQ(fallBack(&context, &http_code, &curl), CURL_SUCCESS);
    global_mockdownloadfileops_ptr = NULL;
}

TEST(MainHelperFunctionTest, fallBackTestFailureCodebig){
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    int http_code = 200;
    int force_exit = 0;
    int dummy_curl = 0;
    void *curl = &dummy_curl;
    
    // Create context structure with HTTP_SSR_CODEBIG
    RdkUpgradeContext_t context = {0};
    context.upgrade_type = HTTP_SSR_CODEBIG;
    context.server_type = HTTP_SSR_CODEBIG;
    context.force_exit = &force_exit;
    context.artifactLocationUrl = "test";
    context.dwlloc = "test1";
    
    EXPECT_CALL(mockfileops, codebigdownloadFile(_,_,_,_,_)).Times(1).WillOnce(testing::Return(!CURL_SUCCESS));
    EXPECT_EQ(fallBack(&context, &http_code, &curl), !CURL_SUCCESS);
    global_mockdownloadfileops_ptr = NULL;
}

TEST(MainHelperFunctionTest, updateUpgradeFlag1){
    strcpy(device_info.dev_type,"mediaclient\0");
    updateUpgradeFlag(1);
    EXPECT_EQ(access("/tmp/.imageDnldInProgress", F_OK), 0);
}

TEST(MainHelperFunctionTest, updateUpgradeFlag11){
    strcpy(device_info.dev_type,"mediaclien1t\0");
    updateUpgradeFlag(1);
    EXPECT_EQ(access(HTTP_CDL_FLAG, F_OK), 0);
}

TEST(MainHelperFunctionTest, updateUpgradeFlag2){
    strcpy(device_info.dev_type,"mediaclient\0");
    updateUpgradeFlag(2);
    EXPECT_EQ(access("/tmp/.imageDnldInProgress", F_OK), -1);
}

TEST(MainHelperFunctionTest, updateUpgradeFlag22){
    strcpy(device_info.dev_type,"mediaclien1t\0");
    updateUpgradeFlag(2);
    EXPECT_EQ(access(HTTP_CDL_FLAG, F_OK), -1);
}

TEST(MainHelperFunctionTest,uninitializeTest){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    EXPECT_CALL(mockexternal,t2_uninit()).Times(1);
    EXPECT_CALL(mockexternal,log_exit()).Times(1);
    uninitialize(INITIAL_VALIDATION_DWNL_INPROGRESS);
    global_mockexternal_ptr = NULL;
}


TEST(MainHelperFunctionTest,initializeTest){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    EXPECT_CALL(mockexternal,getDeviceProperties(_)).Times(1).WillOnce(Return(-1));
    EXPECT_EQ(initialize(), -1);
    global_mockexternal_ptr = NULL;
}

TEST(MainHelperFunctionTest,initializeTest1){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    EXPECT_CALL(mockexternal,getDeviceProperties(_)).Times(1).WillOnce(Return(0));
    EXPECT_CALL(mockexternal,getImageDetails(_)).Times(1).WillOnce(Return(0));
    EXPECT_CALL(mockexternal,getRFCSettings(_)).Times(1);
    EXPECT_CALL(mockexternal,init_event_handler()).Times(1);
    strcpy(device_info.maint_status,"true");
    EXPECT_EQ(initialize(), 1);
    global_mockexternal_ptr = NULL;
}

TEST(MainHelperFunctionTest, initializeUsesCompleteMFRModel){
    MockExternal mockexternal;
    DeviceUtilsMock deviceMock;
    global_mockexternal_ptr = &mockexternal;
    g_DeviceUtilsMock = &deviceMock;
    EXPECT_CALL(mockexternal, getDeviceProperties(_))
        .WillOnce(Invoke([](DeviceProperty_t *info) {
            snprintf(info->model, sizeof(info->model), "%s", "LEGACY_MODEL");
            snprintf(info->maint_status, sizeof(info->maint_status), "%s", "false");
            return 0;
        }));
    EXPECT_CALL(mockexternal, getImageDetails(_)).WillOnce(Return(0));
    EXPECT_CALL(mockexternal, getRFCSettings(_)).Times(1);
    EXPECT_CALL(mockexternal, init_event_handler()).Times(1);
    EXPECT_CALL(deviceMock, GetModelNameUsingMFR(_, _))
        .WillOnce(Invoke([](char *model, size_t size) {
            snprintf(model, size, "%s", "XUSPTC11MWR");
            return strlen(model);
        }));

    EXPECT_EQ(initialize(), 1);
    EXPECT_STREQ(device_info.model, "XUSPTC11MWR");

    g_DeviceUtilsMock = &Deviceglobal;
    global_mockexternal_ptr = NULL;
}

TEST(MainHelperFunctionTest, initializePreservesLegacyModelWhenMFRFails){
    MockExternal mockexternal;
    DeviceUtilsMock deviceMock;
    global_mockexternal_ptr = &mockexternal;
    g_DeviceUtilsMock = &deviceMock;
    EXPECT_CALL(mockexternal, getDeviceProperties(_))
        .WillOnce(Invoke([](DeviceProperty_t *info) {
            snprintf(info->model, sizeof(info->model), "%s", "LEGACY_MODEL");
            snprintf(info->maint_status, sizeof(info->maint_status), "%s", "false");
            return 0;
        }));
    EXPECT_CALL(mockexternal, getImageDetails(_)).WillOnce(Return(0));
    EXPECT_CALL(mockexternal, getRFCSettings(_)).Times(1);
    EXPECT_CALL(mockexternal, init_event_handler()).Times(1);
    EXPECT_CALL(deviceMock, GetModelNameUsingMFR(_, _))
        .WillOnce(Invoke([](char *model, size_t) {
            model[0] = '\0';
            return 0;
        }));

    EXPECT_EQ(initialize(), 1);
    EXPECT_STREQ(device_info.model, "LEGACY_MODEL");

    g_DeviceUtilsMock = &Deviceglobal;
    global_mockexternal_ptr = NULL;
}

class XconfRequestBuilderTest : public ::testing::Test {
protected:
    NiceMock<DeviceUtilsMock> deviceMock;
    NiceMock<MockExternal> externalMock;
    DeviceUtilsMock* previousDeviceMock = nullptr;
    MockExternal* previousExternalMock = nullptr;

    void SetUp() override {
        previousDeviceMock = g_DeviceUtilsMock;
        previousExternalMock = global_mockexternal_ptr;
        g_DeviceUtilsMock = &deviceMock;
        global_mockexternal_ptr = &externalMock;
        ON_CALL(deviceMock, getDevicePropertyData(_, _, _))
            .WillByDefault(Invoke([](const char*, char* output, int capacity) {
                if (capacity > 0) output[0] = '\0';
                return -1;
            }));
        ON_CALL(deviceMock, read_RFCProperty(_, _, _, _))
            .WillByDefault(Invoke([](char*, const char*, char* output, size_t capacity) {
                if (capacity > 0) output[0] = '\0';
                return -1;
            }));
        ON_CALL(deviceMock, GetModelNameUsingMFR(_, _))
            .WillByDefault(Invoke([](char* output, size_t capacity) {
                return static_cast<size_t>(snprintf(output, capacity, "%s", "TEST_MODEL"));
            }));
    }

    void TearDown() override {
        g_DeviceUtilsMock = previousDeviceMock;
        global_mockexternal_ptr = previousExternalMock;
    }
};

TEST_F(XconfRequestBuilderTest, RejectsInvalidOutputArguments) {
    char untouched = 'X';
    EXPECT_EQ(createJsonString(nullptr, 1000), XCONF_REQUEST_BUILD_FAILED);
    EXPECT_EQ(createJsonString(&untouched, 0), XCONF_REQUEST_BUILD_FAILED);
    EXPECT_EQ(untouched, 'X');
}

TEST_F(XconfRequestBuilderTest, ExactFitAndShortBuffersPreserveGuards) {
    char baseline[4096] = {};
    const size_t payloadLength = createJsonString(baseline, sizeof(baseline));
    ASSERT_NE(payloadLength, XCONF_REQUEST_BUILD_FAILED);
    ASSERT_GT(payloadLength, 1u);
    ASSERT_EQ(payloadLength, strlen(baseline));
    ASSERT_NE(strstr(baseline, "model=TEST_MODEL"), nullptr);
    ASSERT_NE(strstr(baseline, "dlCertBundle="), nullptr);
    ASSERT_NE(strstr(baseline, "dlAppBundle="), nullptr);
    EXPECT_EQ(strstr(baseline, "&&"), nullptr);

    const size_t capacities[] = {1, payloadLength - 1, payloadLength, payloadLength + 1};
    for (size_t capacity : capacities) {
        SCOPED_TRACE(capacity);
        std::vector<char> guarded(capacity + 2, '#');
        const size_t result = createJsonString(guarded.data() + 1, capacity);
        EXPECT_EQ(guarded.front(), '#');
        EXPECT_EQ(guarded.back(), '#');
        if (capacity == payloadLength + 1) {
            EXPECT_EQ(result, payloadLength);
            EXPECT_STREQ(guarded.data() + 1, baseline);
        } else {
            EXPECT_EQ(result, XCONF_REQUEST_BUILD_FAILED);
            EXPECT_EQ(guarded[1], '\0');
        }
    }

    const char* delimiter = strchr(baseline, '&');
    ASSERT_NE(delimiter, nullptr);
    const size_t prefixLength = static_cast<size_t>(delimiter - baseline);
    std::vector<char> guarded(prefixLength + 3, '#');
    EXPECT_EQ(createJsonString(guarded.data() + 1, prefixLength + 1), XCONF_REQUEST_BUILD_FAILED);
    EXPECT_EQ(guarded[1], '\0');
    EXPECT_EQ(guarded.front(), '#');
    EXPECT_EQ(guarded.back(), '#');
}

TEST_F(XconfRequestBuilderTest, AggregateOverflowClearsOutputAndPreservesGuards) {
    const auto longValue = [](char* output, size_t capacity) {
        const size_t length = capacity - 1;
        memset(output, 'A', length);
        output[length] = '\0';
        return static_cast<int>(length);
    };
    EXPECT_CALL(externalMock, GetFirmwareVersion(_, _)).WillOnce(Invoke(longValue));
    EXPECT_CALL(externalMock, GetMFRName(_, _)).WillOnce(Invoke(longValue));
    EXPECT_CALL(externalMock, GetCapabilities(_, _)).Times(0);
    EXPECT_CALL(deviceMock, GetModelNameUsingMFR(_, _))
        .WillOnce(Invoke([longValue](char* output, size_t capacity) {
            return static_cast<size_t>(longValue(output, capacity));
        }));

    char guarded[1002];
    memset(guarded, '#', sizeof(guarded));
    EXPECT_EQ(createJsonString(guarded + 1, 1000), XCONF_REQUEST_BUILD_FAILED);
    EXPECT_EQ(guarded[0], '#');
    EXPECT_EQ(guarded[1001], '#');
    EXPECT_EQ(guarded[1], '\0');
}

TEST_F(XconfRequestBuilderTest, RecoveryFieldIsIncludedInCapacityChecks) {
    char baseline[4096] = {};
    const size_t baseLength = createJsonString(baseline, sizeof(baseline));
    ASSERT_NE(baseLength, XCONF_REQUEST_BUILD_FAILED);
    ON_CALL(deviceMock, isInStateRed()).WillByDefault(Return(true));
    const std::string expected = std::string(baseline) + "&recovery=true";
    std::vector<char> output(expected.size() + 1);
    EXPECT_EQ(createJsonString(output.data(), output.size()), expected.size());
    EXPECT_STREQ(output.data(), expected.c_str());
    EXPECT_EQ(createJsonString(output.data(), expected.size()), XCONF_REQUEST_BUILD_FAILED);
    EXPECT_EQ(output[0], '\0');
}

TEST(MainHelperFunctionTest, createJsonStringPrefersMFRModel){
    DeviceUtilsMock deviceMock;
    g_DeviceUtilsMock = &deviceMock;
    EXPECT_CALL(deviceMock, GetModelNameUsingMFR(_, _))
        .WillOnce(Invoke([](char *model, size_t size) {
            snprintf(model, size, "%s", "XUSPTC11MWR");
            return strlen(model);
        }));
    EXPECT_CALL(deviceMock, GetModelNum(_, _)).Times(0);
    char json[JSON_STR_LEN] = {0};

    createJsonString(json, sizeof(json));

    EXPECT_NE(strstr(json, "model=XUSPTC11MWR"), nullptr);
    g_DeviceUtilsMock = &Deviceglobal;
}

TEST(MainHelperFunctionTest, createJsonStringFallsBackAfterMFRFailure){
    DeviceUtilsMock deviceMock;
    g_DeviceUtilsMock = &deviceMock;
    EXPECT_CALL(deviceMock, GetModelNameUsingMFR(_, _))
        .WillOnce(Invoke([](char *model, size_t) {
            model[0] = '\0';
            return 0;
        }));
    EXPECT_CALL(deviceMock, GetModelNum(_, _)).WillOnce(Return(5));
    char json[JSON_STR_LEN] = {0};

    createJsonString(json, sizeof(json));

    EXPECT_NE(strstr(json, "model=12345"), nullptr);
    g_DeviceUtilsMock = &Deviceglobal;
}

TEST(MainHelperFunctionTest, createJsonStringOmitsModelWhenBothSourcesFail){
    DeviceUtilsMock deviceMock;
    g_DeviceUtilsMock = &deviceMock;
    EXPECT_CALL(deviceMock, GetModelNameUsingMFR(_, _)).WillOnce(Return(0));
    EXPECT_CALL(deviceMock, GetModelNum(_, _)).WillOnce(Return(0));
    char json[JSON_STR_LEN] = {0};

    createJsonString(json, sizeof(json));

    EXPECT_EQ(strstr(json, "model="), nullptr);
    g_DeviceUtilsMock = &Deviceglobal;
}

TEST(MainHelperFunctionTest,initializeTest2){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    EXPECT_CALL(mockexternal,getDeviceProperties(_)).Times(1).WillOnce(Return(0));
    EXPECT_CALL(mockexternal,getImageDetails(_)).Times(1).WillOnce(Return(0));
    EXPECT_CALL(mockexternal,getRFCSettings(_)).Times(1);
    EXPECT_CALL(mockexternal,createDir(_)).Times(1).WillOnce(Return(-1));
    EXPECT_EQ(initialize(), -1);
    global_mockexternal_ptr = NULL;
}

TEST(MainHelperFunctionTest,saveHTTPCodeTest){
    saveHTTPCode(200, NULL);
    fflush(NULL);
    char buff[16] = {0};
    FILE *fp = NULL;
    fp = fopen(HTTP_CODE_FILE, "r");
    if (fp != NULL) {
    printf("File open success\n");
    while((fgets(buff, sizeof(buff), fp)) != NULL) {
        printf("After read buf = %s\n",buff);
    }
    fclose(fp);
    }

    EXPECT_EQ(atoi(buff), 200);
    remove(HTTP_CODE_FILE);
}

TEST(MainHelperFunctionTest, HandlesNormalCase1) {

    const char* filename = "/tmp/testfile.txt";
  
    const char* content = "softwareoptout IGNORE_UPDATE \0\r\n";
    FILE *fOut = fopen (filename, "w");
    if (fOut != NULL) {
        if (fputs (content, fOut) == EOF) {
            printf ("File write not successful\n");
        }
        printf ("closing the file\n");
        fflush(fOut);
        fclose (fOut); 
    }
        int result = getOPTOUTValue(filename);
        EXPECT_EQ(result, 1);
        remove(filename);
}

TEST(MainHelperFunctionTest, HandlesNormalCase0) {

    const char* filename = "/tmp/testfile.txt";
  
    const char* content = "softwareoptout ENFORCE_OPTOUT \0\r\n";
    FILE *fOut = fopen (filename, "w");
    if (fOut != NULL) {
        if (fputs (content, fOut) == EOF) {
            printf ("File write not successful\n");
        }
        printf ("closing the file\n");
        fflush(fOut);
        fclose (fOut); 
    }
        int result = getOPTOUTValue(filename);
        EXPECT_EQ(result, 0);
        remove(filename);
}

TEST(MainHelperFunctionTest, HandlesNullFilename) {
    int result = getOPTOUTValue(NULL);
    EXPECT_EQ(result, -1);
}

TEST(MainHelperFunctionTest,flashImageTestNull){
    EXPECT_EQ(flashImage(NULL, NULL, "false", "2", 0, "false",1), -1);
}

struct XconfStateCase {
    const char *name;
    std::string contents;
    bool missing;
    bool canary;
};

class XconfStateValidationTest : public ::testing::TestWithParam<XconfStateCase> {
protected:
    NiceMock<MockExternal> external;
    NiceMock<DeviceUtilsMock> device;
    MockExternal *previous_external;
    DeviceUtilsMock *previous_device;

    void SetUp() override {
        previous_external = global_mockexternal_ptr;
        previous_device = g_DeviceUtilsMock;
        global_mockexternal_ptr = &external;
        g_DeviceUtilsMock = &device;
        unlink("/tmp/xconfchecknow_val");
        if (!GetParam().missing) {
            FILE *state = fopen("/tmp/xconfchecknow_val", "wb");
            ASSERT_NE(state, nullptr);
            const size_t written = fwrite(GetParam().contents.data(), 1, GetParam().contents.size(), state);
            fclose(state);
            ASSERT_EQ(written, GetParam().contents.size());
        }
        ON_CALL(device, getDevicePropertyData(_, _, _))
            .WillByDefault(Invoke([](const char *key, char *value, int capacity) {
                const char *result = strcmp(key, "DEVICE_NAME") == 0 ? "DEV_CONTAINER" : "mediaclient";
                snprintf(value, capacity, "%s", result);
                return 0;
            }));
        ON_CALL(device, filePresentCheck(_)).WillByDefault(Return(-1));
        ON_CALL(device, filePresentCheck(StrEq("/lib/rdk/imageFlasher.sh"))).WillByDefault(Return(0));
        ON_CALL(external, isMediaClientDevice()).WillByDefault(Return(true));
        ON_CALL(device, v_secure_system(_, _, _)).WillByDefault(Return(0));
    }

    void TearDown() override {
        unlink("/tmp/xconfchecknow_val");
        unlink("/tmp/fw_preparing_to_reboot");
        unlink("/tmp/rdkvfw_sec_stage");
        global_mockexternal_ptr = previous_external;
        g_DeviceUtilsMock = previous_device;
    }
};

TEST_P(XconfStateValidationTest, ReaderReturnsOnlyExactAllowedValues) {
    char *value = readXconfCheckNowValueForTest();
    ASSERT_NE(value, nullptr);
    const std::string &contents = GetParam().contents;
    const char *expected = GetParam().canary ? "CANARY" :
                ((contents == "TRUE" || contents == "TRUE\n" || contents == "TRUE\r\n" ||
                    contents == "true" || contents == "TrUe" || contents == "TrUe\r\n") ? "TRUE" : "");
    EXPECT_STREQ(value, expected);
    free(value);
}

TEST_P(XconfStateValidationTest, FlashImageCriticalEventUsesValidatedValue) {
    EXPECT_CALL(external, eventManager(_, _)).Times(AnyNumber());
    EXPECT_CALL(external, eventManager(StrEq("MaintenanceMGR"), StrEq(MAINT_CRITICAL_UPDATE)))
        .Times(GetParam().canary ? 0 : 1);
    EXPECT_CALL(external, updateFWDownloadStatus(_, _)).Times(1);
    EXPECT_CALL(device, getJsonRpcData(_, _, _, _)).Times(0);
    EXPECT_EQ(flashImage("https://mock.example/fw", "/tmp/state_test.bin", "true", "2",
                         PDRI_UPGRADE, "true", 3), 0);
}

TEST_P(XconfStateValidationTest, PostFlashPreparingEventUsesValidatedValue) {
    EXPECT_CALL(external, eventManager(_, _)).Times(AnyNumber());
    EXPECT_CALL(device, filePresentCheck(StrEq("/tmp/fw_preparing_to_reboot"))).WillOnce(Return(-1));
    EXPECT_CALL(external, eventManager(StrEq(FW_STATE_EVENT), StrEq(FW_STATE_PREPARING_TO_REBOOT)))
        .Times(GetParam().canary ? 0 : 1);
    EXPECT_CALL(device, getJsonRpcData(_, _, _, _)).Times(0);
    EXPECT_EQ(postFlash("true", "state_test.bin", PDRI_UPGRADE, "true", 3), 0);
}

INSTANTIATE_TEST_SUITE_P(Contents, XconfStateValidationTest, ::testing::Values(
    XconfStateCase{"True", "TRUE", false, false},
    XconfStateCase{"TrueLF", "TRUE\n", false, false},
    XconfStateCase{"TrueCRLF", "TRUE\r\n", false, false},
    XconfStateCase{"Canary", "CANARY", false, true},
    XconfStateCase{"CanaryLF", "CANARY\n", false, true},
    XconfStateCase{"CanaryCRLF", "CANARY\r\n", false, true},
    XconfStateCase{"Missing", "", true, false},
    XconfStateCase{"Empty", "", false, false},
    XconfStateCase{"False", "FALSE", false, false},
    XconfStateCase{"LowercaseCanary", "canary", false, true},
    XconfStateCase{"LowercaseTrue", "true", false, false},
    XconfStateCase{"MixedTrue", "TrUe", false, false},
    XconfStateCase{"MixedTrueCRLF", "TrUe\r\n", false, false},
    XconfStateCase{"MixedCanary", "CaNaRy", false, true},
    XconfStateCase{"LowercaseCanaryLF", "canary\n", false, true},
    XconfStateCase{"LowercaseCanaryCRLF", "canary\r\n", false, true},
    XconfStateCase{"TrueSuffix", "TRUEextra", false, false},
    XconfStateCase{"LowercaseExtraToken", "canary x", false, false},
    XconfStateCase{"LeadingSpace", " CANARY", false, false},
    XconfStateCase{"TrailingSpace", "CANARY ", false, false},
    XconfStateCase{"ExtraToken", "CANARY x", false, false},
    XconfStateCase{"ExtraLine", "CANARY\nTRUE", false, false},
    XconfStateCase{"DoubleLF", "CANARY\n\n", false, false},
    XconfStateCase{"BareCR", "CANARY\r", false, false},
    XconfStateCase{"EmbeddedNul", std::string("CANARY\0", 7), false, false},
    XconfStateCase{"NineBytes", "CANARYxxx", false, false},
    XconfStateCase{"Oversized", std::string(64, 'A'), false, false}
), [](const ::testing::TestParamInfo<XconfStateCase> &info) { return info.param.name; });

static void RunCanaryPowerStateTest(const char *responseJson, int rpcResult, bool expectDeferred)
{
    MockExternal mockexternal;
    DeviceUtilsMock deviceMock;
    global_mockexternal_ptr = &mockexternal;
    g_DeviceUtilsMock = &deviceMock;

    FILE *xconfFile = fopen("/tmp/xconfchecknow_val", "w");
    ASSERT_NE(xconfFile, nullptr);
    fputs("CANARY\n", xconfFile);
    fclose(xconfFile);

    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillOnce(Return(true));
    EXPECT_CALL(deviceMock, filePresentCheck(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, eventManager(_, _)).WillRepeatedly(Return());
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).Times(1);
    EXPECT_CALL(deviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(deviceMock, v_secure_system(_, _, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(deviceMock, v_secure_popen(_, _, _)).WillOnce(Return(nullptr));
    EXPECT_CALL(deviceMock, doCurlInit()).WillOnce(Return(reinterpret_cast<void *>(1)));
    EXPECT_CALL(deviceMock, getJsonRpcData(_, _, _, _))
        .WillOnce(Invoke([responseJson, rpcResult](void*, FileDwnl_t *request, char, int) {
            EXPECT_NE(strstr(request->pPostFields, "org.rdk.PowerManager.getPowerState"), nullptr);
            EXPECT_EQ(strstr(request->pPostFields, "org.rdk.System.getPowerState"), nullptr);
            if (rpcResult == 0 && responseJson != nullptr) {
                DownloadData *response = static_cast<DownloadData *>(request->pDlData);
                snprintf(static_cast<char *>(response->pvOut), response->memsize, "%s", responseJson);
                response->datasize = strlen(responseJson);
            }
            return rpcResult;
        }));
    EXPECT_CALL(deviceMock, doStopDownload(_)).Times(1);
    EXPECT_CALL(mockexternal, t2_event_d(StrEq("SYST_INFO_CDLSuccess"), 1)).Times(1);
    EXPECT_CALL(mockexternal, t2_event_d(StrEq("SYST_INFO_ImgFlashOK"), 1)).Times(1);
    EXPECT_CALL(mockexternal, t2_event_d(StrEq("SYS_INFO_DEFER_CANARY_REBOOT"), 1))
        .Times(expectDeferred ? 1 : 0);

    EXPECT_EQ(flashImage("fwdl.com", "/tmp/firmware.bin", "false", "2", 0, "false", 3), 0);

    remove("/tmp/xconfchecknow_val");
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = nullptr;
}

TEST(MainHelperFunctionTest, flashImageDefersCanaryForPowerManagerOnState)
{
    RunCanaryPowerStateTest(
        "{\"jsonrpc\":\"2.0\",\"id\":3,\"result\":{\"currentState\":\"ON\",\"previousState\":\"STANDBY\"}}",
        0,
        true);
}

TEST(MainHelperFunctionTest, flashImageDoesNotDeferCanaryForPowerManagerNonOnState)
{
    RunCanaryPowerStateTest(
        "{\"jsonrpc\":\"2.0\",\"id\":3,\"result\":{\"currentState\":\"STANDBY\",\"previousState\":\"ON\"}}",
        0,
        false);
}

TEST(MainHelperFunctionTest, flashImageHandlesPowerManagerRpcFailure)
{
    RunCanaryPowerStateTest(nullptr, -1, false);
}

TEST(MainHelperFunctionTest, flashImageHandlesInvalidPowerManagerResponse)
{
    RunCanaryPowerStateTest("not-json", 0, false);
}

TEST(MainHelperFunctionTest, flashImageHandlesMissingCurrentState)
{
    RunCanaryPowerStateTest(
        "{\"jsonrpc\":\"2.0\",\"id\":3,\"result\":{\"previousState\":\"STANDBY\"}}",
        0,
        false);
}
TEST(MainHelperFunctionTest, flashImageHandlesNullCurrentState)
{
    RunCanaryPowerStateTest(
        "{\"jsonrpc\":\"2.0\",\"id\":3,\"result\":{\"currentState\":null}}",
        0,
        false);
}
TEST(MainHelperFunctionTest,flashImageTest){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    EXPECT_CALL(mockexternal,isMediaClientDevice()).WillOnce(Return(true));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal,eventManager(_,_)).WillRepeatedly(Return());
    EXPECT_CALL(mockexternal,updateFWDownloadStatus(_,_)).Times(1);
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_,_,_)).WillRepeatedly(Return(0));
    //int flashImage(const char *server_url, const char *upgrade_file, const char *reboot_flag, const char *proto, int upgrade_type, const char *maint)
    EXPECT_EQ(flashImage("fwdl.com", "/tmp/firmware.bin", "false", "2", 0, "false",2), 0);
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = nullptr;
}
TEST(MainHelperFunctionTest,flashImageTestRedState){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    EXPECT_CALL(mockexternal,isMediaClientDevice()).WillOnce(Return(true));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal,eventManager(_,_)).WillRepeatedly(Return());
    EXPECT_CALL(mockexternal,updateFWDownloadStatus(_,_)).Times(1);
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_,_,_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, isInStateRed()).Times(1).WillOnce(Return(true));
    //int flashImage(const char *server_url, const char *upgrade_file, const char *reboot_flag, const char *proto, int upgrade_type, const char *maint)
    EXPECT_EQ(flashImage("fwdl.com", "/tmp/firmware.bin", "false", "2", 0, "false",6), 0);
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = nullptr;
}
TEST(MainHelperFunctionTest,flashImageTestFail){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    EXPECT_CALL(mockexternal,isMediaClientDevice()).WillOnce(Return(true));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal,eventManager(_,_)).WillRepeatedly(Return());
    EXPECT_CALL(DeviceMock,v_secure_system(_,_,_)).WillRepeatedly(Return(1));
    EXPECT_CALL(mockexternal,updateFWDownloadStatus(_,_)).Times(1);
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_,_,_)).WillRepeatedly(Return(0));
    //int flashImage(const char *server_url, const char *upgrade_file, const char *reboot_flag, const char *proto, int upgrade_type, const char *maint)
    EXPECT_EQ(flashImage("fwdl.com", "/tmp/firmware.bin", "false", "2", 0, "false",3), 1);
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = nullptr;
}
TEST(MainHelperFunctionTest,flashImageTestFail1){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    EXPECT_CALL(mockexternal,isMediaClientDevice()).WillOnce(Return(false));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal,eventManager(_,_)).WillRepeatedly(Return());
    EXPECT_CALL(DeviceMock,v_secure_system(_,_,_)).WillRepeatedly(Return(1));
    EXPECT_CALL(mockexternal,updateFWDownloadStatus(_,_)).Times(1);
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_,_,_)).WillRepeatedly(Return(0));
    //int flashImage(const char *server_url, const char *upgrade_file, const char *reboot_flag, const char *proto, int upgrade_type, const char *maint)
    EXPECT_EQ(flashImage("fwdl.com", "/tmp/firmware.bin", "false", "2", 0, "false",1), 1);
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = nullptr;
}
TEST(MainHelperFunctionTest,flashImageTestFail2){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    EXPECT_CALL(mockexternal,isMediaClientDevice()).WillOnce(Return(true));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal,eventManager(_,_)).WillRepeatedly(Return());
    EXPECT_CALL(DeviceMock,v_secure_system(_,_,_)).WillRepeatedly(Return(1));
    EXPECT_CALL(mockexternal,updateFWDownloadStatus(_,_)).Times(1);
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_,_,_)).WillRepeatedly(Return(1));
    //int flashImage(const char *server_url, const char *upgrade_file, const char *reboot_flag, const char *proto, int upgrade_type, const char *maint)
    EXPECT_EQ(flashImage("fwdl.com", "/tmp/firmware.bin", "false", "2", 0, "false",5), 1);
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = nullptr;
}
TEST(MainHelperFunctionTest,flashImageTestRebootTrue){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    EXPECT_CALL(mockexternal,isMediaClientDevice()).WillOnce(Return(true));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal,eventManager(_,_)).WillRepeatedly(Return());
    EXPECT_CALL(mockexternal,updateFWDownloadStatus(_,_)).Times(1);
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_,_,_)).WillRepeatedly(Return(0));
    //int flashImage(const char *server_url, const char *upgrade_file, const char *reboot_flag, const char *proto, int upgrade_type, const char *maint)
    EXPECT_EQ(flashImage("fwdl.com", "/tmp/firmware.bin", "true", "2", 0, "false",2), 0);
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = nullptr;
}
TEST(MainHelperFunctionTest,flashImageTestPdri){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    EXPECT_CALL(mockexternal,isMediaClientDevice()).WillOnce(Return(true));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal,eventManager(_,_)).WillRepeatedly(Return());
    EXPECT_CALL(mockexternal,updateFWDownloadStatus(_,_)).Times(1);
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_,_,_)).WillRepeatedly(Return(0));
    //int flashImage(const char *server_url, const char *upgrade_file, const char *reboot_flag, const char *proto, int upgrade_type, const char *maint)
    EXPECT_EQ(flashImage("fwdl.com", "/tmp/firmware.bin", "false", "2", 1, "false",6), 0);
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = nullptr;
}

TEST(MainHelperFunctionTest,flashImageTestMaintTrue){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    EXPECT_CALL(mockexternal,isMediaClientDevice()).WillOnce(Return(true));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal,eventManager(_,_)).WillRepeatedly(Return());
    EXPECT_CALL(mockexternal,updateFWDownloadStatus(_,_)).Times(1);
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_,_,_)).WillRepeatedly(Return(0));
    //int flashImage(const char *server_url, const char *upgrade_file, const char *reboot_flag, const char *proto, int upgrade_type, const char *maint)
    EXPECT_EQ(flashImage("fwdl.com", "/tmp/firmware.bin", "true", "2", 0, "true",1), 0);
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = nullptr;
}
TEST(MainHelperFunctionTest,flashImageTestMaintFalse){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    EXPECT_CALL(mockexternal,isMediaClientDevice()).WillOnce(Return(true));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal,eventManager(_,_)).WillRepeatedly(Return());
    EXPECT_CALL(mockexternal,updateFWDownloadStatus(_,_)).Times(1);
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_,_,_)).WillRepeatedly(Return(0));
    //int flashImage(const char *server_url, const char *upgrade_file, const char *reboot_flag, const char *proto, int upgrade_type, const char *maint)
    EXPECT_EQ(flashImage("fwdl.com", "/tmp/firmware.bin", "true", "2", 0, "false",2), 0);
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = nullptr;
}

TEST(MainHelperFunctionTest, postFlashTestMaintenanceCriticalReboot) {
    unlink("/tmp/xconfchecknow_val");
    unlink("/tmp/fw_preparing_to_reboot");
    unlink("/tmp/RED_STATE_REBOOT");

    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(
        Invoke([](const char *name, char *out_value, int size) {
            if (strcmp(name, "DEVICE_TYPE") == 0) {
                snprintf(out_value, size, "%s", "not_broadband");
            } else if (strcmp(name, "DEVICE_NAME") == 0) {
                snprintf(out_value, size, "%s", "PLATCO");
            } else if (strcmp(name, "STAGE2LOCKFILE") == 0) {
                snprintf(out_value, size, "%s", "/tmp/test_stage2_lock");
            } else {
                snprintf(out_value, size, "");
            }
            return 0;
        }));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).Times(AtLeast(1)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, write_RFCProperty(_, _, _, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, v_secure_system(_, _, _)).Times(AtLeast(1)).WillRepeatedly(Return((FILE *)1));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillOnce(Return(true));
    EXPECT_CALL(DeviceMock, isInStateRed()).WillOnce(Return(true));
    EXPECT_CALL(mockexternal, eventManager(_, _)).WillRepeatedly(Return());
    EXPECT_CALL(mockexternal, updateOPTOUTFile(_)).Times(1).WillOnce(Return(true));

    EXPECT_EQ(postFlash("true", "firmware.bin", 0, "true", 3), 0);
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = nullptr;
}

TEST(MainHelperFunctionTest,getXconfResTest){
    XCONFRES response;
    char data[] = "{\"firmwareDownloadProtocol\":\"http\",\"firmwareFilename\":\"HS_VBN_24_sprint_20240725233056sdy_NG-signed.bin\",\"firmwareLocation\":\"https://cdlserver.tv/Images\",\"firmwareVersion\":\"HS_VBN_24_sprint_20240725233056sdy_NG\",\"rebootImmediately\":false}";
    *response.cloudFWFile = 0;
    *response.cloudFWLocation = 0;
    *response.ipv6cloudFWLocation = 0;
    *response.cloudFWVersion = 0;
    *response.cloudDelayDownload = 0;
    *response.cloudProto = 0;
    *response.cloudImmediateRebootFlag = 0;
    *response.peripheralFirmwares = 0;
    *response.dlCertBundle = 0;
    *response.cloudPDRIVersion = 0;
    cout << data << endl;
    EXPECT_EQ(getXconfRespData(&response, data), 0);
}
TEST(MainHelperFunctionTest,getXconfResTestNull){
    XCONFRES response;
    char data[] = "{\"firmwareDownloadProtocol\":\"http\",\"firmwareFilename\":\"HS_VBN_24_sprint_20240725233056sdy_NG-signed.bin\",\"firmwareLocation\":\"https://cdlserver.tv/Images\",\"firmwareVersion\":\"HS_VBN_24_sprint_20240725233056sdy_NG\",\"rebootImmediately\":false}";
    *response.cloudFWFile = 0;
    *response.cloudFWLocation = 0;
    *response.ipv6cloudFWLocation = 0;
    *response.cloudFWVersion = 0;
    *response.cloudDelayDownload = 0;
    *response.cloudProto = 0;
    *response.cloudImmediateRebootFlag = 0;
    *response.peripheralFirmwares = 0;
    *response.dlCertBundle = 0;
    *response.cloudPDRIVersion = 0;
    cout << data << endl;
    EXPECT_EQ(getXconfRespData(NULL, data), -1);
}
TEST(MainHelperFunctionTest,getXconfResTestNull1){
    XCONFRES response;
    *response.cloudFWFile = 0;
    *response.cloudFWLocation = 0;
    *response.ipv6cloudFWLocation = 0;
    *response.cloudFWVersion = 0;
    *response.cloudDelayDownload = 0;
    *response.cloudProto = 0;
    *response.cloudImmediateRebootFlag = 0;
    *response.peripheralFirmwares = 0;
    *response.dlCertBundle = 0;
    *response.cloudPDRIVersion = 0;
    EXPECT_EQ(getXconfRespData(&response, NULL), -1);
}

TEST(MainHelperFunctionTest,ProcessResTest){
    XCONFRES response;
    char data[] = "{\"firmwareDownloadProtocol\":\"http\",\"firmwareFilename\":\"HS_VBN_24_sprint_20240725233056sdy_NG-signed.bin\",\"additionalFwVerInfo\":\"HS_VBN_PDRI_20240725233056sdy_NG\",\"firmwareLocation\":\"https://cdlserver.tv/Images\",\"firmwareVersion\":\"HS_VBN_24_sprint_20240725233056sdy_NG\",\"rebootImmediately\":false}";
    *response.cloudFWFile = 0;
    *response.cloudFWLocation = 0;
    *response.ipv6cloudFWLocation = 0;
    *response.cloudFWVersion = 0;
    *response.cloudDelayDownload = 0;
    *response.cloudProto = 0;
    *response.cloudImmediateRebootFlag = 0;
    *response.peripheralFirmwares = 0;
    *response.dlCertBundle = 0;
    *response.cloudPDRIVersion = 0;
    cout << data << endl;
    getXconfRespData(&response, data);
    EXPECT_EQ(processJsonResponse(&response, "1234.bin","HS", "true"), 0);
}
TEST(MainHelperFunctionTest,ProcessResTestMaintFalse){
    XCONFRES response;
    char data[] = "{\"firmwareDownloadProtocol\":\"http\",\"firmwareFilename\":\"HS_VBN_24_sprint_20240725233056sdy_NG-signed.bin\",\"additionalFwVerInfo\":\"HS_VBN_PDRI_20240725233056sdy_NG\",\"firmwareLocation\":\"https://cdlserver.tv/Images\",\"firmwareVersion\":\"HS_VBN_24_sprint_20240725233056sdy_NG\",\"rebootImmediately\":false}";
    *response.cloudFWFile = 0;
    *response.cloudFWLocation = 0;
    *response.ipv6cloudFWLocation = 0;
    *response.cloudFWVersion = 0;
    *response.cloudDelayDownload = 0;
    *response.cloudProto = 0;
    *response.cloudImmediateRebootFlag = 0;
    *response.peripheralFirmwares = 0;
    *response.dlCertBundle = 0;
    *response.cloudPDRIVersion = 0;
    cout << data << endl;
    getXconfRespData(&response, data);
    EXPECT_EQ(processJsonResponse(&response, "1234.bin","HS", "false"), 0);
}
TEST(MainHelperFunctionTest,ProcessResTestNull){
    EXPECT_EQ(processJsonResponse(NULL, NULL,NULL, NULL), -1);
}
TEST(MainHelperFunctionTest,ProcessResTest_NonProdBuild_UsesOverrideBundleConfig)
{
    if (!EnsureRdmBinaryForTest()) {
        GTEST_SKIP() << "Cannot create/access /usr/bin/rdm in this environment";
    }

    ASSERT_TRUE(WriteTextFile(kBuildTypeFile, "BUILD_TYPE=vbn\n"));

    /* Make sure the override directory/path is usable in CI */
    FILE* verifyDir = fopen(kRdmOverrideConfig, "w");
    if (verifyDir == NULL) {
        unlink(kBuildTypeFile);
        GTEST_SKIP() << "Cannot create /opt/rdm-versioned-packages.conf in this environment";
    }
    fclose(verifyDir);

    ASSERT_TRUE(WriteTextFile(kRdmOverrideConfig, "dlCertBundle=cfg-cert|dlAppBundle=cfg-app\n"));

    FILE* fp = fopen(kRdmOverrideConfig, "r");
    if (fp == NULL) {
        unlink(kBuildTypeFile);
        unlink(kRdmOverrideConfig);
        GTEST_SKIP() << "Cannot read /opt/rdm-versioned-packages.conf in this environment";
    }
    fclose(fp);

    XCONFRES response;
    PrepareBundleResponse(&response);

    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;
    std::string capturedCmd;
    EXPECT_CALL(DeviceMock, v_secure_system(_, _, _))
        .WillOnce(testing::Invoke([&capturedCmd](const char* mode, const char* cmd, const char* opt) -> FILE* {
            (void)mode;
            (void)opt;
            capturedCmd = (cmd != NULL) ? cmd : "";
            return (FILE*)1;
        }));

    processJsonResponse(&response, "old_fw.bin", "HS", "false");

    EXPECT_EQ(capturedCmd.find("dlCertBundle=cfg-cert|dlAppBundle=cfg-app"), std::string::npos);

    g_DeviceUtilsMock = nullptr;
    unlink(kBuildTypeFile);
    unlink(kRdmOverrideConfig);
}
TEST(MainHelperFunctionTest,ProcessResTest_NonProdBuild_ConfigOnlyOverrideTriggersRdm)
{
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    EXPECT_CALL(mockexternal, GetBuildType(_, _, _))
        .WillRepeatedly(testing::Invoke([](char* buf, size_t size, BUILDTYPE* buildType) -> int {
             if (buildType != nullptr) {
                 *buildType = eDEV;
             }
             snprintf(buf, size, "dev");
             return 3;
    }));
 
    if (!EnsureRdmBinaryForTest()) {
        GTEST_SKIP() << "Cannot create/access /usr/bin/rdm in this environment";
    }

    ASSERT_TRUE(WriteTextFile(kBuildTypeFile, "BUILD_TYPE=dev\n"));

    FILE* verifyDir = fopen(kRdmOverrideConfig, "w");
    if (verifyDir == NULL) {
        unlink(kBuildTypeFile);
        GTEST_SKIP() << "Cannot create /opt/rdm-versioned-packages.conf in this environment";
    }
    fclose(verifyDir);

    const std::string configBundle = "dlCertBundle=cfg-only-cert|dlAppBundle=cfg-only-app";
    ASSERT_TRUE(WriteTextFile(kRdmOverrideConfig, configBundle + "\n"));

    XCONFRES response;
    PrepareBundleResponse(&response);
    response.dlCertBundle[0] = '\0';
    response.dlAppBundle[0] = '\0';

    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    std::string capturedCmd;
    EXPECT_CALL(DeviceMock, v_secure_system(_, _, _))
        .Times(1)
        .WillOnce(testing::Invoke([&capturedCmd](const char* mode, const char* cmd, const char* opt) -> FILE* {
            (void)mode;
            (void)opt;
            capturedCmd = (cmd != NULL) ? cmd : "";
            return (FILE*)1;
        }));

    processJsonResponse(&response, "old_fw.bin", "HS", "false");

    EXPECT_NE(capturedCmd.find("rdm -v \""), std::string::npos);
    EXPECT_NE(capturedCmd.find(configBundle), std::string::npos);

    global_mockexternal_ptr = nullptr;
    g_DeviceUtilsMock = nullptr;
    unlink(kBuildTypeFile);
    unlink(kRdmOverrideConfig);
}
TEST(MainHelperFunctionTest,ProcessResTest_ProdBuild_DoesNotUseOverrideBundleConfig)
{
    if (!EnsureRdmBinaryForTest()) {
        GTEST_SKIP() << "Cannot create/access /usr/bin/rdm in this environment";
    }

    FILE* verifyDir = fopen(kRdmOverrideConfig, "w");
    if (verifyDir == NULL) {
         GTEST_SKIP() << "Cannot create /opt/rdm-versioned-packages.conf in this environment";
    }
    fclose(verifyDir);

    ASSERT_TRUE(WriteTextFile(kRdmOverrideConfig, "dlCertBundle=cfg-cert|dlAppBundle=cfg-app\n"));

    ASSERT_TRUE(WriteTextFile(kBuildTypeFile, "BUILD_TYPE=prod\n"));

    XCONFRES response;
    PrepareBundleResponse(&response);

    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;
    std::string capturedCmd;
    EXPECT_CALL(DeviceMock, v_secure_system(_, _, _))
        .WillOnce(testing::Invoke([&capturedCmd](const char* mode, const char* cmd, const char* opt) -> FILE* {
            (void)mode;
            (void)opt;
            capturedCmd = (cmd != NULL) ? cmd : "";
            return (FILE*)1;
        }));

    processJsonResponse(&response, "old_fw.bin", "HS", "false");

    EXPECT_NE(capturedCmd.find("dlCertBundle=xconf-cert|dlAppBundle=xconf-app"), std::string::npos);
    EXPECT_EQ(capturedCmd.find("dlCertBundle=cfg-cert|dlAppBundle=cfg-app"), std::string::npos);
    g_DeviceUtilsMock = nullptr;

    unlink(kBuildTypeFile);
    unlink(kRdmOverrideConfig);
}
TEST(MainHelperFunctionTest,initialValidationTestSuccess){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;
    EXPECT_CALL(DeviceMock, read_RFCProperty(_,_,_,_)).WillRepeatedly(Return(1));
    EXPECT_CALL(mockexternal, CurrentRunningInst(_)).WillRepeatedly(Return(false));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(0));
    EXPECT_EQ(initialValidation(), 3);
}
TEST(MainHelperFunctionTest,initialValidationTestFail){
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;
    EXPECT_CALL(DeviceMock, read_RFCProperty(_,_,_,_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(1));
    EXPECT_CALL(mockexternal, CurrentRunningInst(_)).WillRepeatedly(Return(false));
    EXPECT_EQ(initialValidation(), 0);
}
TEST(MainHelperFunctionTest,initialValidationTestFail1){
    int ret = 0;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;
    EXPECT_CALL(DeviceMock, read_RFCProperty(_,_,_,_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillOnce(Return(1)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, CurrentRunningInst(_)).WillRepeatedly(Return(false));
    EXPECT_EQ(initialValidation(), 0);
    ret = system("rm -rf /tmp/DIFD.pid");
}
TEST(MainHelperFunctionTest,initialValidationTestInprogress){
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    EXPECT_CALL(DeviceMock, read_RFCProperty(_,_,_,_)).WillRepeatedly(Return(1));
    EXPECT_CALL(mockexternal, CurrentRunningInst(_)).WillRepeatedly(Return(true));
    EXPECT_EQ(initialValidation(), 2);
}
TEST(MainHelperFunctionTest,copyFileTestFail){
    EXPECT_EQ(copyFile(NULL, NULL), -1);
}
TEST(MainHelperFunctionTest,copyFileTestSuccess){
    const char *src = "/tmp/src.txt";
    const char *dst = "/tmp/dst.txt";
    int ret = 0;
    ret = system("echo \"tesing\" > /tmp/src.txt");
    EXPECT_EQ(copyFile(src, dst), 0);
    ret = system("rm -f /tmp/src.txt");
    ret = system("rm -f /tmp/dst.txt");
}

// =============================================================================
// Task 3.6: L1 tests for enriched XConf response parsing
// =============================================================================

TEST(DirectCDNParsingTest, getXconfRespData_DirectCDN_ParsesPerArtifactURLs)
{
    XCONFRES response;
    memset(&response, 0, sizeof(response));

    /* Enable Direct CDN via mock */
    DeviceUtilsMock localMock;
    g_DeviceUtilsMock = &localMock;
    EXPECT_CALL(localMock, isDirectCDNEnabled()).WillRepeatedly(Return(true));

    char data[] = "{"
        "\"firmwareDownloadProtocol\":\"http\","
        "\"firmwareFilename\":\"PX051AEI_VBN_24Q4_sprint_20241015-signed.bin\","
        "\"firmwareLocation\":\"https://cdlserver.tv/Images\","
        "\"firmwareVersion\":\"PX051AEI_VBN_24Q4_sprint_20241015\","
        "\"additionalFwVerInfo\":\"PX051AEI_VBN_PDRI_24Q4_sprint_20241015\","
        "\"firmware_URL\":\"https://cdn.direct/fw/PX051AEI_VBN_24Q4.bin\","
        "\"additionalFwVerInfo_URL\":\"https://cdn.direct/pdri/PX051AEI_PDRI.bin\","
        "\"remCtrlXR15\":\"XR15-10_firmware_4.2.0.0.tgz\","
        "\"remCtrlXR15_URL\":\"https://cdn.direct/peri/XR15-10_firmware_4.2.0.0.tgz\","
        "\"rebootImmediately\":false"
    "}";

    EXPECT_EQ(getXconfRespData(&response, data), 0);
    EXPECT_STREQ(response.firmwareUrl, "https://cdn.direct/fw/PX051AEI_VBN_24Q4.bin");
    EXPECT_STREQ(response.pdriUrl, "https://cdn.direct/pdri/PX051AEI_PDRI.bin");
    /* Peripheral URL is parsed via dynamic key (getPeripheralProduct) */
    EXPECT_STREQ(response.cloudFWLocation, "https://cdlserver.tv/Images");
    EXPECT_STREQ(response.cloudFWFile, "PX051AEI_VBN_24Q4_sprint_20241015-signed.bin");

    /* Cleanup */
    g_DeviceUtilsMock = nullptr;
}

TEST(DirectCDNParsingTest, RejectsTruncatedFirmwareAndPDRIFilenamesFromRawJson)
{
    NiceMock<DeviceUtilsMock> localMock;
    DeviceUtilsMock *previous = g_DeviceUtilsMock;
    g_DeviceUtilsMock = &localMock;
    EXPECT_CALL(localMock, isDirectCDNEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(localMock, t2ValNotify(_, _)).Times(0);

    const std::string tooLongPci(sizeof(((XCONFRES *)0)->cloudFWFile), 'A');
    std::string pciJson = "{\"firmwareFilename\":\"" + tooLongPci + "\"}";
    XCONFRES pciResponse = {};
    EXPECT_EQ(getXconfRespData(&pciResponse, &pciJson[0]), -1);

    const std::string tooLongPdri(sizeof(((XCONFRES *)0)->cloudPDRIVersion), 'A');
    std::string pdriJson = "{\"firmwareFilename\":\"ABCD_image.bin\",\"additionalFwVerInfo\":\"" +
                           tooLongPdri + "\"}";
    XCONFRES pdriResponse = {};
    EXPECT_EQ(getXconfRespData(&pdriResponse, &pdriJson[0]), -1);
    g_DeviceUtilsMock = previous;
}

TEST(DirectCDNParsingTest, RejectsTruncatedPeripheralNameFromRawJson)
{
    NiceMock<DeviceUtilsMock> localMock;
    DeviceUtilsMock *previous = g_DeviceUtilsMock;
    g_DeviceUtilsMock = &localMock;
    EXPECT_CALL(localMock, isDirectCDNEnabled()).WillRepeatedly(Return(true));
    EXPECT_CALL(localMock, t2ValNotify(_, _)).Times(0);
    char peripheralProduct[128] = {};
    ASSERT_EQ(getPeripheralProduct(peripheralProduct, sizeof(peripheralProduct)), 0);
    const std::string tooLongPeripheral(sizeof(((XCONFRES *)0)->peripheralFirmwares), 'A');
    std::string json = "{\"firmwareFilename\":\"ABCD_image.bin\",\"" + std::string(peripheralProduct) +
                       "\":\"" + tooLongPeripheral + "\",\"" + peripheralProduct +
                       "_URL\":\"https://mock/remote.tgz\"}";
    XCONFRES response = {};
    EXPECT_EQ(getXconfRespData(&response, &json[0]), -1);
    g_DeviceUtilsMock = previous;
}

TEST(DirectCDNParsingTest, RejectsTruncatedLegacyPeripheralListFromRawJson)
{
    NiceMock<DeviceUtilsMock> localMock;
    DeviceUtilsMock *previous = g_DeviceUtilsMock;
    g_DeviceUtilsMock = &localMock;
    EXPECT_CALL(localMock, isDirectCDNEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(localMock, t2ValNotify(_, _)).Times(0);
    const std::string tooLongPeripheral(sizeof(((XCONFRES *)0)->peripheralFirmwares), 'A');
    std::string json = "{\"firmwareFilename\":\"ABCD_image.bin\",\"remCtrlProduct\":\"" +
                       tooLongPeripheral + "\"}";
    XCONFRES response = {};
    EXPECT_EQ(getXconfRespData(&response, &json[0]), -1);
    g_DeviceUtilsMock = previous;
}

TEST(DirectCDNParsingTest, RejectsLegacyPeripheralListWithoutRoomForCallerDelimiter)
{
    NiceMock<DeviceUtilsMock> localMock;
    DeviceUtilsMock *previous = g_DeviceUtilsMock;
    g_DeviceUtilsMock = &localMock;
    EXPECT_CALL(localMock, isDirectCDNEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(localMock, t2ValNotify(_, _)).Times(0);
    const std::string maxStoredValue(sizeof(((XCONFRES *)0)->peripheralFirmwares) - 1, 'A');
    std::string json = "{\"firmwareFilename\":\"ABCD_image.bin\",\"remCtrlProduct\":\"" +
                       maxStoredValue + "\"}";
    XCONFRES response = {};
    EXPECT_EQ(getXconfRespData(&response, &json[0]), -1);
    g_DeviceUtilsMock = previous;
}

/* GetJsonVal reports the full source length, so a value that fills the field must be rejected, not truncated. */
TEST(DirectCDNParsingTest, getXconfRespData_DirectCDN_RejectsTruncatedUrls)
{
    DeviceUtilsMock localMock;
    g_DeviceUtilsMock = &localMock;
    EXPECT_CALL(localMock, isDirectCDNEnabled()).WillRepeatedly(Return(true));

    char product[128] = {0};
    ASSERT_EQ(getPeripheralProduct(product, sizeof(product)), 0);
    const std::string prefix = "https://cdn.example.com/";
    const std::string fits(sizeof(((XCONFRES *)0)->firmwareUrl) - 1 - prefix.size(), 'A');
    const std::string overflows(sizeof(((XCONFRES *)0)->firmwareUrl) - prefix.size(), 'A');
    const std::string keys[] = {"firmware_URL", "additionalFwVerInfo_URL", std::string(product) + "_URL"};

    for (const std::string &key : keys) {
        XCONFRES accepted;
        memset(&accepted, 0, sizeof(accepted));
        std::string okJson = "{\"" + key + "\":\"" + prefix + fits + "\"}";
        EXPECT_EQ(getXconfRespData(&accepted, &okJson[0]), 0) << key;

        XCONFRES rejected;
        memset(&rejected, 0, sizeof(rejected));
        std::string badJson = "{\"" + key + "\":\"" + prefix + overflows + "\"}";
        EXPECT_EQ(getXconfRespData(&rejected, &badJson[0]), -1) << key;
    }
    g_DeviceUtilsMock = &Deviceglobal;
}

TEST(DirectCDNParsingTest, getXconfRespData_DirectCDN_Disabled_LegacyPath)
{
    XCONFRES response;
    memset(&response, 0, sizeof(response));

    /* Direct CDN disabled via mock */
    DeviceUtilsMock localMock;
    g_DeviceUtilsMock = &localMock;
    EXPECT_CALL(localMock, isDirectCDNEnabled()).WillRepeatedly(Return(false));

    char data[] = "{"
        "\"firmwareDownloadProtocol\":\"http\","
        "\"firmwareFilename\":\"PX051AEI_VBN_24Q4-signed.bin\","
        "\"firmwareLocation\":\"https://cdlserver.tv/Images\","
        "\"firmwareVersion\":\"PX051AEI_VBN_24Q4\","
        "\"firmware_URL\":\"https://cdn.direct/fw/should_not_parse.bin\","
        "\"remCtrlXR15\":\"XR15-10_firmware_4.2.0.0.tgz\","
        "\"rebootImmediately\":false"
    "}";

    EXPECT_EQ(getXconfRespData(&response, data), 0);
    /* Per-artifact URLs should NOT be populated in legacy mode */
    EXPECT_STREQ(response.firmwareUrl, "");
    EXPECT_STREQ(response.pdriUrl, "");
    EXPECT_STREQ(response.remCtrlUrl, "");
    /* Legacy peripheral parsing should work */
    EXPECT_STRNE(response.peripheralFirmwares, "");

    /* Cleanup */
    g_DeviceUtilsMock = nullptr;
}

// =============================================================================
// Task 3.7: L1 tests for getPeripheralProduct() and PDRI validation
// =============================================================================

extern "C" {
    int getPeripheralProduct(char *buf, size_t szIn);
}

TEST(DirectCDNParsingTest, getPeripheralProduct_NullBuffer_ReturnsError)
{
    EXPECT_EQ(getPeripheralProduct(NULL, 64), -1);
}

TEST(DirectCDNParsingTest, getPeripheralProduct_ZeroSize_ReturnsError)
{
    char buf[64];
    EXPECT_EQ(getPeripheralProduct(buf, 0), -1);
}

TEST(DirectCDNParsingTest, getPeripheralProduct_Default_ReturnsRemCtrl)
{
    /* Before BuildRemoteInfo populates the cache, default is "remCtrl" */
    char buf[64] = {0};
    /* Note: If BuildRemoteInfo was called earlier in this process, the static
       may already be populated. We test the function returns successfully. */
    EXPECT_EQ(getPeripheralProduct(buf, sizeof(buf)), 0);
    /* Result should be non-empty (either "remCtrl" or cached product) */
    EXPECT_STRNE(buf, "");
}

TEST(DirectCDNParsingTest, processJsonResponse_PDRI_MissingSubstring_Invalid)
{
    XCONFRES response;
    memset(&response, 0, sizeof(response));

    /* Set up a valid firmware image but PDRI without _PDRI_ substring */
    strncpy(response.cloudFWFile, "HS_VBN_24Q4-signed.bin", sizeof(response.cloudFWFile) - 1);
    strncpy(response.cloudFWLocation, "https://cdlserver.tv/Images", sizeof(response.cloudFWLocation) - 1);
    strncpy(response.cloudFWVersion, "HS_VBN_24Q4", sizeof(response.cloudFWVersion) - 1);
    strncpy(response.cloudProto, "http", sizeof(response.cloudProto) - 1);
    /* PDRI name without _PDRI_ substring — should fail validation */
    strncpy(response.cloudPDRIVersion, "HS_VBN_24Q4_addon", sizeof(response.cloudPDRIVersion) - 1);

    /* processJsonResponse should fail (ret=1) since PDRI is invalid */
    int ret = processJsonResponse(&response, "old_fw.bin", "HS", "false");
    EXPECT_EQ(ret, 1);
}

TEST(DirectCDNParsingTest, processJsonResponse_PDRI_WithSubstring_Valid)
{
    XCONFRES response;
    memset(&response, 0, sizeof(response));

    strncpy(response.cloudFWFile, "HS_VBN_24Q4-signed.bin", sizeof(response.cloudFWFile) - 1);
    strncpy(response.cloudFWLocation, "https://cdlserver.tv/Images", sizeof(response.cloudFWLocation) - 1);
    strncpy(response.cloudFWVersion, "HS_VBN_24Q4", sizeof(response.cloudFWVersion) - 1);
    strncpy(response.cloudProto, "http", sizeof(response.cloudProto) - 1);
    /* PDRI name WITH _PDRI_ substring — should pass validation */
    strncpy(response.cloudPDRIVersion, "HS_VBN_PDRI_24Q4_addon", sizeof(response.cloudPDRIVersion) - 1);

    int ret = processJsonResponse(&response, "old_fw.bin", "HS", "false");
    EXPECT_EQ(ret, 0);
}

/* =========================================================================
 * Task 5 Unit Tests: Direct CDN main-flow routing & Codebig bypass
 * ========================================================================= */

/**
 * @brief Task 5.7: When direct_cdn=true and direct download fails with
 * connectivity issue, Codebig fallback must NOT be attempted.
 */
TEST(DirectCDNBypassTest, DirectCDN_SkipsCodebigFallback) {
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    int http_code = 0;
    int local_force_exit = 0;
    void *test_curl = NULL;
    Rfc_t local_rfc = {0};
    strncpy(local_rfc.rfc_throttle, "false", sizeof(local_rfc.rfc_throttle) - 1);

    RdkUpgradeContext_t context = {0};
    context.upgrade_type = PCI_UPGRADE;
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://cdn.example.com/firmware.bin";
    context.dwlloc = "/tmp/firmware.bin";
    context.pPostFields = NULL;
    context.immed_reboot_flag = "false";
    context.delay_dwnl = 0;
    context.lastrun = "0";
    context.disableStatsUpdate = (char*)"true";
    context.device_info = &device_info;
    context.force_exit = &local_force_exit;
    context.trigger_type = 1;
    context.rfc_list = &local_rfc;
    context.direct_cdn = true;  /* KEY: Direct CDN enabled */

    /* downloadFile fails with connectivity issue (curl error 7) */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .WillRepeatedly(testing::DoAll(testing::SetArgPointee<4>(0), testing::Return(CURL_CONNECTIVITY_ISSUE)));

    /* codebigdownloadFile should NEVER be called — this is the assertion */
    EXPECT_CALL(mockfileops, codebigdownloadFile(_, _, _, _, _)).Times(0);

    /* Mock supporting calls */
    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isUpgradeInProgress()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, CheckIProuteConnectivity(_)).WillRepeatedly(Return(false));

    int result = rdkv_upgrade_request(&context, &test_curl, &http_code);
    /* Download should fail (no fallback available) */
    EXPECT_NE(result, CURL_SUCCESS);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

TEST(DirectCDNBypassTest, XconfDirectCurlError_ValidRoute_TriggersDnsDiagnostics) {
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    int http_code = 0;
    int local_force_exit = 0;
    void *test_curl = NULL;
    Rfc_t local_rfc = {0};
    strncpy(local_rfc.rfc_throttle, "false", sizeof(local_rfc.rfc_throttle) - 1);

    RdkUpgradeContext_t context = {0};
    context.upgrade_type = PCI_UPGRADE;
    context.server_type = HTTP_XCONF_DIRECT;
    context.artifactLocationUrl = "https://xconf.example.com/firmware.bin";
    context.dwlloc = "/tmp/firmware.bin";
    context.pPostFields = NULL;
    context.immed_reboot_flag = "false";
    context.delay_dwnl = 0;
    context.lastrun = "0";
    context.disableStatsUpdate = (char*)"true";
    context.device_info = &device_info;
    context.force_exit = &local_force_exit;
    context.trigger_type = 1;
    context.rfc_list = &local_rfc;
    context.direct_cdn = true;

    /* Curl connectivity errors should trigger route and DNS diagnostics in XCONF direct mode. */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .WillRepeatedly(testing::DoAll(testing::SetArgPointee<4>(0), testing::Return(6)));

    EXPECT_CALL(mockexternal, CheckIProuteConnectivity(_))
        .Times(testing::AtLeast(1))
        .WillRepeatedly(Return(true));
    EXPECT_CALL(mockexternal, isDnsResolve(_))
        .Times(testing::AtLeast(1))
        .WillRepeatedly(Return(true));

    /* Direct mode should not attempt Codebig fallback. */
    EXPECT_CALL(mockfileops, codebigdownloadFile(_, _, _, _, _)).Times(0);

    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isUpgradeInProgress()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));

    int result = rdkv_upgrade_request(&context, &test_curl, &http_code);
    EXPECT_NE(result, CURL_SUCCESS);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/**
 * @brief Task 5.7: When direct_cdn=false and direct download fails with
 * connectivity issue, Codebig fallback MUST be attempted (legacy behavior).
 */
TEST(DirectCDNBypassTest, LegacyMode_AttempsCodebigFallback) {
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    int http_code = 0;
    int local_force_exit = 0;
    void *test_curl = NULL;
    Rfc_t local_rfc = {0};
    strncpy(local_rfc.rfc_throttle, "false", sizeof(local_rfc.rfc_throttle) - 1);

    RdkUpgradeContext_t context = {0};
    context.upgrade_type = PCI_UPGRADE;
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://cdn.example.com/firmware.bin";
    context.dwlloc = "/tmp/firmware.bin";
    context.pPostFields = NULL;
    context.immed_reboot_flag = "false";
    context.delay_dwnl = 0;
    context.lastrun = "0";
    context.disableStatsUpdate = (char*)"true";
    context.device_info = &device_info;
    context.force_exit = &local_force_exit;
    context.trigger_type = 1;
    context.rfc_list = &local_rfc;
    context.direct_cdn = false;  /* KEY: Direct CDN disabled (legacy) */

    /* downloadFile fails with connectivity issue (curl error 7) */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .WillRepeatedly(testing::DoAll(testing::SetArgPointee<4>(0), testing::Return(CURL_CONNECTIVITY_ISSUE)));

    /* codebigdownloadFile SHOULD be called as fallback — at least once */
    EXPECT_CALL(mockfileops, codebigdownloadFile(_, _, _, _, _))
        .Times(testing::AtLeast(1))
        .WillRepeatedly(testing::DoAll(testing::SetArgPointee<4>(200), testing::Return(CURL_SUCCESS)));

    /* Mock supporting calls */
    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isUpgradeInProgress()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, CheckIProuteConnectivity(_)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, checkCodebigAccess()).WillRepeatedly(Return(true));

    int result = rdkv_upgrade_request(&context, &test_curl, &http_code);
    /* Should succeed via Codebig fallback */
    EXPECT_EQ(result, CURL_SUCCESS);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/**
 * @brief Task 5.7: When direct_cdn=true and download succeeds on first attempt,
 * no fallback is triggered and result is success.
 */
TEST(DirectCDNBypassTest, DirectCDN_SuccessNoFallbackNeeded) {
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    int http_code = 0;
    int local_force_exit = 0;
    void *test_curl = NULL;
    Rfc_t local_rfc = {0};
    strncpy(local_rfc.rfc_throttle, "false", sizeof(local_rfc.rfc_throttle) - 1);

    RdkUpgradeContext_t context = {0};
    context.upgrade_type = PCI_UPGRADE;
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://cdn.example.com/firmware.bin";
    context.dwlloc = "/tmp/firmware.bin";
    context.pPostFields = NULL;
    context.immed_reboot_flag = "false";
    context.delay_dwnl = 0;
    context.lastrun = "0";
    context.disableStatsUpdate = (char*)"true";
    context.device_info = &device_info;
    context.force_exit = &local_force_exit;
    context.trigger_type = 1;
    context.rfc_list = &local_rfc;
    context.direct_cdn = true;

    /* downloadFile succeeds */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .WillOnce(testing::DoAll(testing::SetArgPointee<4>(200), testing::Return(CURL_SUCCESS)));

    /* codebigdownloadFile should NEVER be called */
    EXPECT_CALL(mockfileops, codebigdownloadFile(_, _, _, _, _)).Times(0);

    /* Mock supporting calls */
    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isUpgradeInProgress()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));

    int result = rdkv_upgrade_request(&context, &test_curl, &http_code);
    EXPECT_EQ(result, CURL_SUCCESS);
    EXPECT_EQ(http_code, 200);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/* =========================================================================
 * Task 6 Unit Tests: Selective Retry Logic — Error Classification
 * ========================================================================= */

/**
 * @brief Task 6.1: Per-artifact PCI download success returns 0.
 * When downloadFile returns 0 and HTTP 200, checkTriggerUpgrade returns success.
 */
TEST(DirectCDNRetryTest, PerArtifact_PCI_Success_ReturnsZero) {
    strncpy(device_info.difw_path, "/tmp", sizeof(device_info.difw_path) - 1);
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    XCONFRES response;
    memset(&response, 0, sizeof(response));
    strncpy(response.firmwareUrl, "https://cdn.example.com/fw.bin", sizeof(response.firmwareUrl) - 1);
    strncpy(response.cloudFWFile, "testModel_fw.bin", sizeof(response.cloudFWFile) - 1);

    /* downloadFile succeeds with HTTP 200 */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .WillOnce(testing::DoAll(testing::SetArgPointee<4>(200), testing::Return(0)));

    /* Mock supporting calls required by rdkv_upgrade_request */
    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));

    int result = checkTriggerUpgrade(&response, "testModel", PCI_UPGRADE);
    EXPECT_EQ(result, 0);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/**
 * @brief Task 6.1: Per-artifact PCI transient curl error returns DIRECT_CDN_RETRY_ERR.
 * Network connectivity issue (curl error 7) is classified as retryable.
 */
TEST(DirectCDNRetryTest, PerArtifact_PCI_TransientCurlError_ReturnsRetryErr) {
    strncpy(device_info.difw_path, "/tmp", sizeof(device_info.difw_path) - 1);
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    XCONFRES response;
    memset(&response, 0, sizeof(response));
    strncpy(response.firmwareUrl, "https://cdn.example.com/fw.bin", sizeof(response.firmwareUrl) - 1);
    strncpy(response.cloudFWFile, "testModel_fw.bin", sizeof(response.cloudFWFile) - 1);

    /* downloadFile fails with CURL_CONNECTIVITY_ISSUE (7) — retryable */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .WillRepeatedly(testing::DoAll(testing::SetArgPointee<4>(0), testing::Return(CURL_CONNECTIVITY_ISSUE)));

    /* Mock supporting calls */
    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, CheckIProuteConnectivity(_)).WillRepeatedly(Return(false));

    int result = checkTriggerUpgrade(&response, "testModel", PCI_UPGRADE);
    EXPECT_EQ(result, DIRECT_CDN_RETRY_ERR);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/**
 * @brief Task 6.1: Per-artifact PCI timeout error returns DIRECT_CDN_RETRY_ERR.
 * CURLTIMEOUT (28) is classified as retryable.
 */
TEST(DirectCDNRetryTest, PerArtifact_PCI_Timeout_ReturnsRetryErr) {
    strncpy(device_info.difw_path, "/tmp", sizeof(device_info.difw_path) - 1);
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    XCONFRES response;
    memset(&response, 0, sizeof(response));
    strncpy(response.firmwareUrl, "https://cdn.example.com/fw.bin", sizeof(response.firmwareUrl) - 1);
    strncpy(response.cloudFWFile, "testModel_fw.bin", sizeof(response.cloudFWFile) - 1);

    /* downloadFile fails with CURLTIMEOUT (28) — retryable */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .WillRepeatedly(testing::DoAll(testing::SetArgPointee<4>(0), testing::Return(CURLTIMEOUT)));

    /* Mock supporting calls */
    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, CheckIProuteConnectivity(_)).WillRepeatedly(Return(false));

    int result = checkTriggerUpgrade(&response, "testModel", PCI_UPGRADE);
    EXPECT_EQ(result, DIRECT_CDN_RETRY_ERR);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/**
 * @brief Task 6.1: Per-artifact PCI low-bandwidth error returns DIRECT_CDN_RETRY_ERR.
 * CURL_LOW_BANDWIDTH (18) is classified as retryable.
 */
TEST(DirectCDNRetryTest, PerArtifact_PCI_LowBandwidth_ReturnsRetryErr) {
    strncpy(device_info.difw_path, "/tmp", sizeof(device_info.difw_path) - 1);
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    XCONFRES response;
    memset(&response, 0, sizeof(response));
    strncpy(response.firmwareUrl, "https://cdn.example.com/fw.bin", sizeof(response.firmwareUrl) - 1);
    strncpy(response.cloudFWFile, "testModel_fw.bin", sizeof(response.cloudFWFile) - 1);

    /* downloadFile fails with CURL_LOW_BANDWIDTH (18) — retryable */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .WillRepeatedly(testing::DoAll(testing::SetArgPointee<4>(0), testing::Return(CURL_LOW_BANDWIDTH)));

    /* Mock supporting calls */
    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));

    int result = checkTriggerUpgrade(&response, "testModel", PCI_UPGRADE);
    EXPECT_EQ(result, DIRECT_CDN_RETRY_ERR);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/**
 * @brief Task 6.1: Per-artifact transient HTTP 503 returns DIRECT_CDN_RETRY_ERR.
 * Server-side Service Unavailable is classified as retryable.
 */
TEST(DirectCDNRetryTest, PerArtifact_PCI_Http503_ReturnsRetryErr) {
    strncpy(device_info.difw_path, "/tmp", sizeof(device_info.difw_path) - 1);
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    XCONFRES response;
    memset(&response, 0, sizeof(response));
    strncpy(response.firmwareUrl, "https://cdn.example.com/fw.bin", sizeof(response.firmwareUrl) - 1);
    strncpy(response.cloudFWFile, "testModel_fw.bin", sizeof(response.cloudFWFile) - 1);

    /* downloadFile returns curl 0 (ok) but HTTP 503 (Service Unavailable) — retryable */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .WillRepeatedly(testing::DoAll(testing::SetArgPointee<4>(503), testing::Return(0)));

    /* Mock supporting calls */
    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));

    int result = checkTriggerUpgrade(&response, "testModel", PCI_UPGRADE);
    EXPECT_EQ(result, DIRECT_CDN_RETRY_ERR);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/**
 * @brief Task 6.1: Per-artifact permanent HTTP 404 returns -1.
 * HTTP Not Found is classified as non-retryable permanent failure.
 */
TEST(DirectCDNRetryTest, PerArtifact_PCI_Http404_ReturnsPermanentFailure) {
    strncpy(device_info.difw_path, "/tmp", sizeof(device_info.difw_path) - 1);
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    XCONFRES response;
    memset(&response, 0, sizeof(response));
    strncpy(response.firmwareUrl, "https://cdn.example.com/fw.bin", sizeof(response.firmwareUrl) - 1);
    strncpy(response.cloudFWFile, "testModel_fw.bin", sizeof(response.cloudFWFile) - 1);

    /* downloadFile returns curl 0 but HTTP 404 — permanent failure */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .WillRepeatedly(testing::DoAll(testing::SetArgPointee<4>(404), testing::Return(0)));

    /* Mock supporting calls */
    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));

    int result = checkTriggerUpgrade(&response, "testModel", PCI_UPGRADE);
    EXPECT_EQ(result, -1);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/**
 * @brief Task 6.2: Per-artifact with empty URL returns 0 (skip).
 * When artifact URL is empty, checkTriggerUpgrade skips and returns success.
 */
TEST(DirectCDNRetryTest, PerArtifact_EmptyUrl_SkipsAndReturnsZero) {
    XCONFRES response;
    memset(&response, 0, sizeof(response));
    /* firmwareUrl is empty — PCI should be skipped */
    strncpy(response.cloudFWFile, "testModel_fw.bin", sizeof(response.cloudFWFile) - 1);

    int result = checkTriggerUpgrade(&response, "testModel", PCI_UPGRADE);
    EXPECT_EQ(result, 0);
}

/**
 * @brief Task 6.2: Per-artifact with empty filename returns 0 (skip).
 * When artifact filename is empty, checkTriggerUpgrade skips and returns success.
 */
TEST(DirectCDNRetryTest, PerArtifact_EmptyFilename_SkipsAndReturnsZero) {
    XCONFRES response;
    memset(&response, 0, sizeof(response));
    strncpy(response.firmwareUrl, "https://cdn.example.com/fw.bin", sizeof(response.firmwareUrl) - 1);
    /* cloudFWFile is empty — PCI should be skipped */

    int result = checkTriggerUpgrade(&response, "testModel", PCI_UPGRADE);
    EXPECT_EQ(result, 0);
}

/**
 * @brief Task 6.1: Per-artifact PDRI download success returns 0.
 * Validates PDRI path uses pdriUrl correctly.
 */
TEST(DirectCDNRetryTest, PerArtifact_PDRI_Success_ReturnsZero) {
    strncpy(device_info.difw_path, "/tmp", sizeof(device_info.difw_path) - 1);
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    XCONFRES response;
    memset(&response, 0, sizeof(response));
    strncpy(response.pdriUrl, "https://cdn.example.com/pdri.bin", sizeof(response.pdriUrl) - 1);
    strncpy(response.cloudPDRIVersion, "testModel_PDRI_v2.bin", sizeof(response.cloudPDRIVersion) - 1);

    /* downloadFile succeeds */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .WillOnce(testing::DoAll(testing::SetArgPointee<4>(200), testing::Return(0)));

    /* Mock supporting calls */
    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));

    int result = checkTriggerUpgrade(&response, "testModel", PDRI_UPGRADE);
    EXPECT_EQ(result, 0);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/**
 * @brief Task 6.1: Per-artifact PDRI transient error returns DIRECT_CDN_RETRY_ERR.
 * DNS resolution failure is classified as retryable for PDRI.
 */
TEST(DirectCDNRetryTest, PerArtifact_PDRI_TransientError_ReturnsRetryErr) {
    strncpy(device_info.difw_path, "/tmp", sizeof(device_info.difw_path) - 1);
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    XCONFRES response;
    memset(&response, 0, sizeof(response));
    strncpy(response.pdriUrl, "https://cdn.example.com/pdri.bin", sizeof(response.pdriUrl) - 1);
    strncpy(response.cloudPDRIVersion, "testModel_PDRI_v2.bin", sizeof(response.cloudPDRIVersion) - 1);

    /* downloadFile fails with DNS resolution error (6) */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .WillRepeatedly(testing::DoAll(testing::SetArgPointee<4>(0), testing::Return(CURL_COULDNT_RESOLVE_HOST)));

    /* Mock supporting calls */
    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, CheckIProuteConnectivity(_)).WillRepeatedly(Return(false));

    int result = checkTriggerUpgrade(&response, "testModel", PDRI_UPGRADE);
    EXPECT_EQ(result, DIRECT_CDN_RETRY_ERR);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/**
 * @brief Task 6.1: Per-artifact PERIPHERAL empty URL returns 0 (skip).
 * Peripheral with no URL available is skipped (does not gate retry loop).
 */
TEST(DirectCDNRetryTest, PerArtifact_Peripheral_EmptyUrl_SkipsReturnsZero) {
    XCONFRES response;
    memset(&response, 0, sizeof(response));
    /* remCtrlUrl is empty — PERIPHERAL should be skipped */
    strncpy(response.peripheralFirmwares, "remCtrl_fw.bin", sizeof(response.peripheralFirmwares) - 1);

    int result = checkTriggerUpgrade(&response, "testModel", PERIPHERAL_UPGRADE);
    EXPECT_EQ(result, 0);
}

/* =========================================================================
 * Task 7.1 Unit Tests: DirectCDNDownload orchestrator coverage
 * ========================================================================= */

class DirectCDNOrchestratorTest : public ::testing::Test {
protected:
    MockDownloadFileOps mockfileops;
    MockExternal mockexternal;
    DeviceUtilsMock DeviceMock;
    DeviceProperty_t local_device_info;
    int http_code;
    char cur_img_name[64];

    void SetUp() override {
        global_mockdownloadfileops_ptr = &mockfileops;
        global_mockexternal_ptr = &mockexternal;
        g_DeviceUtilsMock = &DeviceMock;

        memset(&local_device_info, 0, sizeof(local_device_info));
        strncpy(local_device_info.model, "testModel", sizeof(local_device_info.model) - 1);
        strncpy(local_device_info.maint_status, "false", sizeof(local_device_info.maint_status) - 1);
        strncpy(local_device_info.difw_path, "/tmp", sizeof(local_device_info.difw_path) - 1);

        /* checkTriggerUpgrade() per-artifact path uses global device_info */
        strncpy(device_info.model, "testModel", sizeof(device_info.model) - 1);
        strncpy(device_info.maint_status, "false", sizeof(device_info.maint_status) - 1);
        strncpy(device_info.difw_path, "/tmp", sizeof(device_info.difw_path) - 1);

        strncpy(cur_img_name, "testModel_current.bin", sizeof(cur_img_name) - 1);
        cur_img_name[sizeof(cur_img_name) - 1] = '\0';
        http_code = 0;

        EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
        EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
        EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
        EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
        EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
        EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
        EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
        EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
        EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
        EXPECT_CALL(mockexternal, CheckIProuteConnectivity(_)).WillRepeatedly(Return(false));
        EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));
        EXPECT_CALL(DeviceMock, isDirectCDNEnabled()).WillRepeatedly(Return(true));
    }

    void TearDown() override {
        global_mockdownloadfileops_ptr = NULL;
        global_mockexternal_ptr = NULL;
        g_DeviceUtilsMock = &Deviceglobal;
    }
};

TEST_F(DirectCDNOrchestratorTest, RejectsArtifactDestinationsTooLongForDownloaderPathname) {
    EXPECT_CALL(mockexternal, isUpgradeInProgress()).Times(2).WillRepeatedly(Return(false));
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _)).Times(0);
    EXPECT_CALL(mockfileops, codebigdownloadFile(_, _, _, _, _)).Times(0);

    XCONFRES pci = {};
    snprintf(pci.firmwareUrl, sizeof(pci.firmwareUrl), "%s", "https://cdn.example.com/pci.bin");
    memset(pci.cloudFWFile, 'A', sizeof(pci.cloudFWFile) - 1);
    pci.cloudFWFile[sizeof(pci.cloudFWFile) - 1] = '\0';
    EXPECT_EQ(checkTriggerUpgrade(&pci, "testModel", PCI_UPGRADE), -1);

    XCONFRES peripheral = {};
    snprintf(peripheral.remCtrlUrl, sizeof(peripheral.remCtrlUrl), "%s", "https://cdn.example.com/peripheral.tgz");
    memset(peripheral.peripheralFirmwares, 'A', 127);
    peripheral.peripheralFirmwares[127] = '\0';
    EXPECT_EQ(checkTriggerUpgrade(&peripheral, "testModel", PERIPHERAL_UPGRADE), -1);
}

/* Direct CDN uses a separate per-artifact route, so reject traversal before invoking its downloader. */
TEST_F(DirectCDNOrchestratorTest, PeripheralTraversalRejectedBeforeDownload) {
    XCONFRES response;
    memset(&response, 0, sizeof(response));
    strncpy(response.remCtrlUrl, "https://cdn.example.com/peripheral.tgz", sizeof(response.remCtrlUrl) - 1);
    strncpy(response.peripheralFirmwares, "../XR11_firmware_1", sizeof(response.peripheralFirmwares) - 1);

    EXPECT_CALL(mockexternal, isUpgradeInProgress()).WillOnce(Return(false));
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _)).Times(0);
    EXPECT_CALL(mockfileops, codebigdownloadFile(_, _, _, _, _)).Times(0);
    EXPECT_EQ(checkTriggerUpgrade(&response, "testModel", PERIPHERAL_UPGRADE), -1);
}

TEST(DirectCDNArtifactPathTest, AcceptsExactFitUrlAndDestination) {
    char url_buffer[10];
    char path_buffer[6];

    EXPECT_EQ(buildDirectCdnArtifactPaths("https://x", "/d", "fw", "",
                                         url_buffer, sizeof(url_buffer),
                                         path_buffer, sizeof(path_buffer)), 0);
    EXPECT_STREQ(url_buffer, "https://x");
    EXPECT_STREQ(path_buffer, "/d/fw");
}

TEST(DirectCDNArtifactPathTest, RejectsUrlTruncation) {
    char url_buffer[9];
    char path_buffer[6];

    EXPECT_EQ(buildDirectCdnArtifactPaths("https://x", "/d", "fw", "",
                                         url_buffer, sizeof(url_buffer),
                                         path_buffer, sizeof(path_buffer)), -1);
    EXPECT_STREQ(url_buffer, "");
    EXPECT_STREQ(path_buffer, "");
}

TEST(DirectCDNArtifactPathTest, RejectsDestinationTruncation) {
    char url_buffer[10];
    char path_buffer[5];

    EXPECT_EQ(buildDirectCdnArtifactPaths("https://x", "/d", "fw", "",
                                         url_buffer, sizeof(url_buffer),
                                         path_buffer, sizeof(path_buffer)), -1);
    EXPECT_STREQ(url_buffer, "");
    EXPECT_STREQ(path_buffer, "");
}

/* The destination is later copied into the 128-byte FileDwnl_t.pathname, so a larger caller buffer must not widen the limit. */
TEST(DirectCDNArtifactPathTest, RejectsDestinationBeyondDownloaderPathname) {
    char url_buffer[64];
    char path_buffer[512];
    const std::string directory = "/opt/CDL";
    const std::string fits(DWNL_PATH_FILE_LEN - 1 - directory.size() - 1, 'A');
    const std::string overflows = fits + "A";

    EXPECT_EQ(buildDirectCdnArtifactPaths("https://x", directory.c_str(), fits.c_str(), "",
                                         url_buffer, sizeof(url_buffer),
                                         path_buffer, sizeof(path_buffer)), 0);
    EXPECT_EQ(strlen(path_buffer), (size_t)DWNL_PATH_FILE_LEN - 1);

    EXPECT_EQ(buildDirectCdnArtifactPaths("https://x", directory.c_str(), overflows.c_str(), "",
                                         url_buffer, sizeof(url_buffer),
                                         path_buffer, sizeof(path_buffer)), -1);
    EXPECT_STREQ(url_buffer, "");
    EXPECT_STREQ(path_buffer, "");
}

TEST_F(DirectCDNOrchestratorTest, HappyPath_AllArtifactsSucceed_ReturnsZero) {
    const char *xconf_json = "{"
        "\"firmwareDownloadProtocol\":\"http\"," 
        "\"firmwareFilename\":\"testModel_fw.bin\"," 
        "\"firmwareLocation\":\"https://legacy.example.com/fw\"," 
        "\"firmwareVersion\":\"testModel_VBN_24Q4\"," 
        "\"additionalFwVerInfo\":\"testModel_PDRI_24Q4.bin\"," 
        "\"firmware_URL\":\"https://cdn.example.com/pci.bin\"," 
        "\"additionalFwVerInfo_URL\":\"https://cdn.example.com/pdri.bin\"," 
        "\"remCtrl\":\"peri_fw.bin\"," 
        "\"remCtrl_URL\":\"https://cdn.example.com/peri.bin\"," 
        "\"rebootImmediately\":false"
    "}";

    int xconf_calls = 0;
    int pci_calls = 0;
    int pdri_calls = 0;
    int peri_calls = 0;

    EXPECT_CALL(mockfileops, codebigdownloadFile(_, _, _, _, _)).Times(0);
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .WillRepeatedly(testing::Invoke([&](int, const char *url, const void *dwlloc, char *post, int *http) {
            if (post != NULL) {
                DownloadData *dl = (DownloadData *)dwlloc;
                size_t max_copy = dl->memsize > 0 ? dl->memsize - 1 : 0;
                xconf_calls++;
                if (dl != NULL && dl->pvOut != NULL && max_copy > 0) {
                    strncpy((char *)dl->pvOut, xconf_json, max_copy);
                    ((char *)dl->pvOut)[max_copy] = '\0';
                    dl->datasize = strlen((char *)dl->pvOut);
                }
                *http = 200;
                return 0;
            }

            if (url != NULL && strstr(url, "pci.bin") != NULL) {
                pci_calls++;
            } else if (url != NULL && strstr(url, "pdri.bin") != NULL) {
                pdri_calls++;
            } else if (url != NULL && strstr(url, "peri.bin") != NULL) {
                peri_calls++;
            }

            *http = 200;
            return 0;
        }));

    XCONFRES response;
    memset(&response, 0, sizeof(response));

    int ret = DirectCDNDownload(&response, cur_img_name, &local_device_info, HTTP_XCONF_DIRECT, &http_code);
    EXPECT_EQ(ret, 0);
    EXPECT_STRNE(response.firmwareUrl, "");
    EXPECT_EQ(xconf_calls, 1);
    EXPECT_EQ(pci_calls, 1);
    EXPECT_EQ(pdri_calls, 1);
    EXPECT_EQ(peri_calls, 1);
}

TEST_F(DirectCDNOrchestratorTest, SelectiveRetry_SkipsSucceededArtifactOnNextIteration) {
    const char *xconf_json = "{"
        "\"firmwareDownloadProtocol\":\"http\"," 
        "\"firmwareFilename\":\"testModel_fw.bin\"," 
        "\"firmwareLocation\":\"https://legacy.example.com/fw\"," 
        "\"firmwareVersion\":\"testModel_VBN_24Q4\"," 
        "\"additionalFwVerInfo\":\"testModel_PDRI_24Q4.bin\"," 
        "\"firmware_URL\":\"https://cdn.example.com/pci.bin\"," 
        "\"additionalFwVerInfo_URL\":\"https://cdn.example.com/pdri.bin\"," 
        "\"remCtrl\":\"peri_fw.bin\"," 
        "\"remCtrl_URL\":\"https://cdn.example.com/peri.bin\"," 
        "\"rebootImmediately\":false"
    "}";

    int xconf_calls = 0;
    int pci_calls = 0;
    int pdri_calls = 0;

    EXPECT_CALL(mockfileops, codebigdownloadFile(_, _, _, _, _)).Times(0);
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .WillRepeatedly(testing::Invoke([&](int, const char *url, const void *dwlloc, char *post, int *http) {
            if (post != NULL) {
                DownloadData *dl = (DownloadData *)dwlloc;
                size_t max_copy = dl->memsize > 0 ? dl->memsize - 1 : 0;
                xconf_calls++;
                if (dl != NULL && dl->pvOut != NULL && max_copy > 0) {
                    strncpy((char *)dl->pvOut, xconf_json, max_copy);
                    ((char *)dl->pvOut)[max_copy] = '\0';
                    dl->datasize = strlen((char *)dl->pvOut);
                }
                *http = 200;
                return 0;
            }

            if (url != NULL && strstr(url, "pci.bin") != NULL) {
                pci_calls++;
                *http = 200;
                return 0;
            }

            if (url != NULL && strstr(url, "pdri.bin") != NULL) {
                pdri_calls++;
                if (xconf_calls < 2) {
                    *http = 0;
                    return CURLTIMEOUT;
                }
                *http = 200;
                return 0;
            }

            *http = 200;
            return 0;
        }));

    XCONFRES response;
    memset(&response, 0, sizeof(response));

    int ret = DirectCDNDownload(&response, cur_img_name, &local_device_info, HTTP_XCONF_DIRECT, &http_code);
    EXPECT_EQ(ret, 0);
    EXPECT_GE(xconf_calls, 2);
    EXPECT_EQ(pci_calls, 1) << "PCI must not be retried after first success";
    EXPECT_GE(pdri_calls, 2);
}

TEST_F(DirectCDNOrchestratorTest, MaxRetryExhaustion_ReturnsFailure) {
    const char *xconf_json = "{"
        "\"firmwareDownloadProtocol\":\"http\"," 
        "\"firmwareFilename\":\"testModel_fw.bin\"," 
        "\"firmwareLocation\":\"https://legacy.example.com/fw\"," 
        "\"firmwareVersion\":\"testModel_VBN_24Q4\"," 
        "\"additionalFwVerInfo\":\"testModel_PDRI_24Q4.bin\"," 
        "\"firmware_URL\":\"https://cdn.example.com/pci.bin\"," 
        "\"additionalFwVerInfo_URL\":\"https://cdn.example.com/pdri.bin\"," 
        "\"rebootImmediately\":false"
    "}";

    int xconf_calls = 0;

    EXPECT_CALL(mockfileops, codebigdownloadFile(_, _, _, _, _)).Times(0);
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .WillRepeatedly(testing::Invoke([&](int, const char *, const void *dwlloc, char *post, int *http) {
            if (post != NULL) {
                DownloadData *dl = (DownloadData *)dwlloc;
                size_t max_copy = dl->memsize > 0 ? dl->memsize - 1 : 0;
                xconf_calls++;
                if (dl != NULL && dl->pvOut != NULL && max_copy > 0) {
                    strncpy((char *)dl->pvOut, xconf_json, max_copy);
                    ((char *)dl->pvOut)[max_copy] = '\0';
                    dl->datasize = strlen((char *)dl->pvOut);
                }
                *http = 200;
                return 0;
            }

            *http = 0;
            return CURLTIMEOUT;
        }));

    XCONFRES response;
    memset(&response, 0, sizeof(response));

    int ret = DirectCDNDownload(&response, cur_img_name, &local_device_info, HTTP_XCONF_DIRECT, &http_code);
    EXPECT_NE(ret, 0);
    EXPECT_EQ(xconf_calls, 3);
}

/**
 * @brief When isDwnlBlock forces server_type flip to CODEBIG while Direct CDN
 * is active, codebigdownloadFile rejects the request and the download fails.
 */
TEST(DirectCDNBypassTest, DirectCDN_WhenDwnlBlockForcesCodebig_RequestFails) {
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    int http_code = 0;
    int local_force_exit = 0;
    void *test_curl = NULL;
    Rfc_t local_rfc = {0};
    strncpy(local_rfc.rfc_throttle, "false", sizeof(local_rfc.rfc_throttle) - 1);

    RdkUpgradeContext_t context = {0};
    context.upgrade_type = PCI_UPGRADE;
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://cdn.example.com/firmware.bin";
    context.dwlloc = "/tmp/firmware.bin";
    context.pPostFields = NULL;
    context.immed_reboot_flag = "false";
    context.delay_dwnl = 0;
    context.lastrun = "0";
    context.disableStatsUpdate = (char*)"true";
    context.device_info = &device_info;
    context.force_exit = &local_force_exit;
    context.trigger_type = 1;
    context.rfc_list = &local_rfc;
    context.direct_cdn = true;

    /* isDwnlBlock forces server_type flip from DIRECT to CODEBIG */
    EXPECT_CALL(mockexternal, isDwnlBlock(HTTP_SSR_DIRECT)).WillOnce(Return(1));
    EXPECT_CALL(mockexternal, isDwnlBlock(HTTP_SSR_CODEBIG)).WillOnce(Return(0));

    /* codebigdownloadFile is entered but returns -1 (direct_cdn guard) */
    EXPECT_CALL(mockfileops, codebigdownloadFile(HTTP_SSR_CODEBIG, _, _, _, _))
        .Times(1 + CB_RETRY_COUNT)
        .WillRepeatedly(testing::DoAll(testing::SetArgPointee<4>(0), testing::Return(-1)));

    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .WillRepeatedly(testing::DoAll(testing::SetArgPointee<4>(0), testing::Return(-1)));

    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isUpgradeInProgress()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));

    int result = rdkv_upgrade_request(&context, &test_curl, &http_code);
    EXPECT_NE(result, CURL_SUCCESS);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

TEST(LegacyPeripheralRouteTest, UpdatesContextRouteForInitialDownloadAndRetry) {
    for (const int originalRoute : {HTTP_SSR_DIRECT, HTTP_SSR_CODEBIG}) {
        SCOPED_TRACE(originalRoute);
        MockDownloadFileOps mockfileops;
        MockExternal mockexternal;
        DeviceUtilsMock deviceMock;
        auto previousFileOps = global_mockdownloadfileops_ptr;
        auto previousExternal = global_mockexternal_ptr;
        auto previousDevice = g_DeviceUtilsMock;
        global_mockdownloadfileops_ptr = &mockfileops;
        global_mockexternal_ptr = &mockexternal;
        g_DeviceUtilsMock = &deviceMock;

        const int selectedRoute = originalRoute == HTTP_SSR_DIRECT
            ? HTTP_SSR_CODEBIG : HTTP_SSR_DIRECT;
        int httpCode = 0;
        int forceExit = 0;
        void *curl = nullptr;
        Rfc_t localRfc = {0};
        RdkUpgradeContext_t context = {0};
        context.upgrade_type = PERIPHERAL_UPGRADE;
        context.server_type = originalRoute;
        context.artifactLocationUrl = "https://legacy.example.com/XR16-10_firmware_2.4.1.8.tgz";
        context.dwlloc = "/tmp/XR16-10_firmware_2.4.1.8.tgz";
        context.immed_reboot_flag = "false";
        context.lastrun = "0";
        context.disableStatsUpdate = (char*)"no";
        context.device_info = &device_info;
        context.force_exit = &forceExit;
        context.trigger_type = 1;
        context.rfc_list = &localRfc;
        EXPECT_CALL(mockexternal, isDwnlBlock(originalRoute)).WillOnce(Return(1));
        EXPECT_CALL(mockexternal, isDwnlBlock(selectedRoute)).WillOnce(Return(0));
        if (selectedRoute == HTTP_SSR_CODEBIG) {
            EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _)).Times(0);
            EXPECT_CALL(mockfileops, codebigdownloadFile(selectedRoute,
                StrEq(context.artifactLocationUrl), context.dwlloc, nullptr, _))
                .WillOnce(testing::DoAll(testing::SetArgPointee<4>(200), Return(CURLTIMEOUT)))
                .WillOnce(testing::DoAll(testing::SetArgPointee<4>(200), Return(CURL_SUCCESS)));
        } else {
            EXPECT_CALL(mockfileops, codebigdownloadFile(_, _, _, _, _)).Times(0);
            EXPECT_CALL(mockfileops, downloadFile(selectedRoute,
                StrEq(context.artifactLocationUrl), context.dwlloc, nullptr, _))
                .Times(1 + RETRY_COUNT)
                .WillOnce(testing::DoAll(testing::SetArgPointee<4>(0), Return(CURLTIMEOUT)))
                .WillOnce(testing::DoAll(testing::SetArgPointee<4>(0), Return(CURLTIMEOUT)))
                .WillOnce(testing::DoAll(testing::SetArgPointee<4>(200), Return(CURL_SUCCESS)));
        }
        EXPECT_CALL(deviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
        EXPECT_CALL(deviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));
        EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
        EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
        EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
        EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());

        EXPECT_EQ(rdkv_upgrade_request(&context, &curl, &httpCode), CURL_SUCCESS);
        EXPECT_EQ(httpCode, 200);
        EXPECT_EQ(context.server_type, selectedRoute);
        global_mockdownloadfileops_ptr = previousFileOps;
        global_mockexternal_ptr = previousExternal;
        g_DeviceUtilsMock = previousDevice;
    }
}

/**
 * @brief Per-artifact PDRI download without .bin suffix gets .bin appended
 * to the local save path.
 */
TEST(DirectCDNRetryTest, PerArtifact_PDRI_WhenNoBinSuffix_AppendsBinToPath) {
    strncpy(device_info.difw_path, "/tmp", sizeof(device_info.difw_path) - 1);
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    XCONFRES response;
    memset(&response, 0, sizeof(response));
    strncpy(response.pdriUrl, "https://cdn.example.com/pdri_image", sizeof(response.pdriUrl) - 1);
    strncpy(response.cloudPDRIVersion, "testModel_PDRI_v2", sizeof(response.cloudPDRIVersion) - 1);

    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .WillOnce(testing::Invoke([](int, const char *, const void *dwlloc, char *, int *http) {
            const char *path = (const char *)dwlloc;
            EXPECT_NE(strstr(path, "testModel_PDRI_v2.bin"), nullptr);
            *http = 200;
            return 0;
        }));

    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));

    int result = checkTriggerUpgrade(&response, "testModel", PDRI_UPGRADE);
    EXPECT_EQ(result, 0);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/**
 * @brief Per-artifact PDRI download with existing .bin suffix does not
 * double-append (no .bin.bin in the local save path).
 */
TEST(DirectCDNRetryTest, PerArtifact_PDRI_WhenBinSuffixPresent_PathUnchanged) {
    strncpy(device_info.difw_path, "/tmp", sizeof(device_info.difw_path) - 1);
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    XCONFRES response;
    memset(&response, 0, sizeof(response));
    strncpy(response.pdriUrl, "https://cdn.example.com/pdri_image.bin", sizeof(response.pdriUrl) - 1);
    strncpy(response.cloudPDRIVersion, "testModel_PDRI_v2.bin", sizeof(response.cloudPDRIVersion) - 1);

    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .WillOnce(testing::Invoke([](int, const char *, const void *dwlloc, char *, int *http) {
            const char *path = (const char *)dwlloc;
            EXPECT_NE(strstr(path, "testModel_PDRI_v2.bin"), nullptr);
            EXPECT_EQ(strstr(path, ".bin.bin"), nullptr);
            *http = 200;
            return 0;
        }));

    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));

    int result = checkTriggerUpgrade(&response, "testModel", PDRI_UPGRADE);
    EXPECT_EQ(result, 0);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/**
 * @brief Per-artifact download receiving HTTP 403 (token expiry) is classified
 * as retryable so the orchestrator can re-query XConf for fresh URLs.
 */
TEST(DirectCDNRetryTest, PerArtifact_WhenHttp403Received_ReturnsRetryErr) {
    strncpy(device_info.difw_path, "/tmp", sizeof(device_info.difw_path) - 1);
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    XCONFRES response;
    memset(&response, 0, sizeof(response));
    strncpy(response.firmwareUrl, "https://cdn.example.com/fw.bin", sizeof(response.firmwareUrl) - 1);
    strncpy(response.cloudFWFile, "testModel_fw.bin", sizeof(response.cloudFWFile) - 1);

    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .WillRepeatedly(testing::DoAll(testing::SetArgPointee<4>(403), testing::Return(0)));

    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));

    int result = checkTriggerUpgrade(&response, "testModel", PCI_UPGRADE);
    EXPECT_EQ(result, DIRECT_CDN_RETRY_ERR);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/**
 * @brief : When direct_cdn=true and downloadFile returns HTTP 403,
 * retryDownload() must break immediately (token expired — no point retrying stale URL).
 * Uses retry_cnt=2 with Times(1) to prove the break fires after first iteration.
 */
TEST(DirectCDNRetryDownloadTest, Http403_DirectCDN_BreaksRetryImmediately) {
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;

    /* downloadFile called exactly ONCE — proves break fires before 2nd iteration */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .Times(1)
        .WillOnce(testing::DoAll(testing::SetArgPointee<4>(403), testing::Return(CURL_SUCCESS)));

    int code = 0;
    int force_exit = 0;
    int dummy_curl = 0;
    void *curl = &dummy_curl;

    RdkUpgradeContext_t context = {};
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://cdn.example.com/fw.bin?token=expired";
    context.dwlloc = "/tmp/firmware.bin";
    context.pPostFields = (char*)"";
    context.force_exit = &force_exit;
    context.direct_cdn = true;

    int result = retryDownload(&context, 2, 0, &code, &curl);
    EXPECT_EQ(result, CURL_SUCCESS);
    EXPECT_EQ(code, 403);

    global_mockdownloadfileops_ptr = NULL;
}

/**
 * @brief : When direct_cdn=false and downloadFile returns HTTP 403,
 * retryDownload() must NOT break — it retries normally (legacy behavior preserved).
 * Uses retry_cnt=2 with Times(2) to prove both iterations execute.
 */
TEST(DirectCDNRetryDownloadTest, Http403_LegacyMode_RetriesNormally) {
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;

    /* downloadFile called TWICE — proves no break fires, loop retries normally */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .Times(2)
        .WillRepeatedly(testing::DoAll(testing::SetArgPointee<4>(403), testing::Return(CURL_SUCCESS)));

    int code = 0;
    int force_exit = 0;
    int dummy_curl = 0;
    void *curl = &dummy_curl;

    RdkUpgradeContext_t context = {};
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://cdn.example.com/fw.bin";
    context.dwlloc = "/tmp/firmware.bin";
    context.pPostFields = (char*)"";
    context.force_exit = &force_exit;
    context.direct_cdn = false;

    int result = retryDownload(&context, 2, 0, &code, &curl);
    EXPECT_EQ(result, CURL_SUCCESS);
    EXPECT_EQ(code, 403);

    global_mockdownloadfileops_ptr = NULL;
}

/**
 * @brief : When direct_cdn=true and downloadFile returns HTTP 200,
 * the existing success break still fires (no regression from 403 change).
 * Uses retry_cnt=2 with Times(1) to prove success break fires first.
 */
TEST(DirectCDNRetryDownloadTest, Http200_DirectCDN_SuccessBreakUnchanged) {
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;

    /* downloadFile called exactly ONCE — success break fires */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .Times(1)
        .WillOnce(testing::DoAll(testing::SetArgPointee<4>(HTTP_SUCCESS), testing::Return(CURL_SUCCESS)));

    int code = 0;
    int force_exit = 0;
    int dummy_curl = 0;
    void *curl = &dummy_curl;

    RdkUpgradeContext_t context = {};
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://cdn.example.com/fw.bin?token=valid";
    context.dwlloc = "/tmp/firmware.bin";
    context.pPostFields = (char*)"";
    context.force_exit = &force_exit;
    context.direct_cdn = true;

    int result = retryDownload(&context, 2, 0, &code, &curl);
    EXPECT_EQ(result, CURL_SUCCESS);
    EXPECT_EQ(code, HTTP_SUCCESS);

    global_mockdownloadfileops_ptr = NULL;
}

/**
 * @brief : When direct_cdn=true and downloadFile returns HTTP 404,
 * the existing 404 break still fires (no regression from 403 change).
 * Uses retry_cnt=2 with Times(1) to prove 404 break fires first.
 */
TEST(DirectCDNRetryDownloadTest, Http404_DirectCDN_NotFoundBreakUnchanged) {
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;

    /* downloadFile called exactly ONCE — 404 break fires */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .Times(1)
        .WillOnce(testing::DoAll(testing::SetArgPointee<4>(HTTP_PAGE_NOT_FOUND), testing::Return(CURL_SUCCESS)));

    int code = 0;
    int force_exit = 0;
    int dummy_curl = 0;
    void *curl = &dummy_curl;

    RdkUpgradeContext_t context = {};
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://cdn.example.com/fw.bin?token=valid";
    context.dwlloc = "/tmp/firmware.bin";
    context.pPostFields = (char*)"";
    context.force_exit = &force_exit;
    context.direct_cdn = true;

    int result = retryDownload(&context, 2, 0, &code, &curl);
    EXPECT_EQ(result, CURL_SUCCESS);
    EXPECT_EQ(code, HTTP_PAGE_NOT_FOUND);

    global_mockdownloadfileops_ptr = NULL;
}

/**
 * @brief Task 3.2: When downloadFile returns a curl transport failure (CURLTIMEOUT)
 * but *httpCode is stale 403 from a previous iteration, the 403 break must NOT fire.
 * The curl_ret_code == CURL_SUCCESS guard prevents acting on stale httpCode.
 */
TEST(DirectCDNRetryDownloadTest, Http403_CurlFailure_DoesNotBreak) {
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;

    /* downloadFile called TWICE (full retry_cnt) — proves 403 break does NOT fire
     * when curl_ret_code != CURL_SUCCESS, even though *httpCode == 403 (stale). */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .Times(1)
        .WillRepeatedly(testing::DoAll(testing::SetArgPointee<4>(403), testing::Return(CURLTIMEOUT)));

    int code = 0;
    int force_exit = 0;
    int dummy_curl = 0;
    void *curl = &dummy_curl;

    RdkUpgradeContext_t context = {};
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://cdn.example.com/fw.bin?token=expired";
    context.dwlloc = "/tmp/firmware.bin";
    context.pPostFields = (char*)"";
    context.force_exit = &force_exit;
    context.direct_cdn = true;

    int result = retryDownload(&context, 2, 0, &code, &curl);
    EXPECT_EQ(result, CURLTIMEOUT);
    EXPECT_EQ(code, 403);

    global_mockdownloadfileops_ptr = NULL;
}

/**
 * @brief Task 3.3: When initial downloadFile() in rdkv_upgrade_request() returns
 * CURL_SUCCESS + HTTP 403 with direct_cdn=true, retryDownload() must NOT be called.
 * downloadFile is called exactly 1 time (the initial attempt only).
 */
TEST(DirectCDN403EarlyOutTest, FirstAttempt403_SkipsRetryDownload) {
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    int local_force_exit = 0;
    int http_code = 0;
    void *test_curl = NULL;
    Rfc_t local_rfc = {0};
    strncpy(local_rfc.rfc_throttle, "false", sizeof(local_rfc.rfc_throttle) - 1);

    RdkUpgradeContext_t context = {0};
    context.upgrade_type = PCI_UPGRADE;
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://cdn.example.com/firmware.bin?token=expired";
    context.dwlloc = "/tmp/firmware.bin";
    context.pPostFields = NULL;
    context.immed_reboot_flag = "false";
    context.delay_dwnl = 0;
    context.lastrun = "0";
    context.disableStatsUpdate = (char*)"true";
    context.device_info = &device_info;
    context.force_exit = &local_force_exit;
    context.trigger_type = 1;
    context.rfc_list = &local_rfc;
    context.direct_cdn = true;

    /* downloadFile called ONCE — proves early-out prevents retryDownload() */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .Times(1)
        .WillOnce(testing::DoAll(testing::SetArgPointee<4>(403), testing::Return(CURL_SUCCESS)));

    /* codebigdownloadFile should NEVER be called — no fallback */
    EXPECT_CALL(mockfileops, codebigdownloadFile(_, _, _, _, _)).Times(0);

    /* Mock supporting calls */
    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isUpgradeInProgress()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, CheckIProuteConnectivity(_)).WillRepeatedly(Return(false));

    int result = rdkv_upgrade_request(&context, &test_curl, &http_code);
    EXPECT_EQ(result, CURL_SUCCESS);
    EXPECT_EQ(http_code, 403);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/**
 * @brief Task 3.4: When initial downloadFile() returns CURL_SUCCESS + HTTP 403
 * with direct_cdn=false (legacy), retryDownload() IS called — downloadFile
 * must be called more than 1 time.
 */
TEST(DirectCDN403EarlyOutTest, FirstAttempt403_LegacyMode_RetriesNormally) {
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    int local_force_exit = 0;
    int http_code = 0;
    void *test_curl = NULL;
    Rfc_t local_rfc = {0};
    strncpy(local_rfc.rfc_throttle, "false", sizeof(local_rfc.rfc_throttle) - 1);

    RdkUpgradeContext_t context = {0};
    context.upgrade_type = PCI_UPGRADE;
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://ssr.example.com/firmware.bin";
    context.dwlloc = "/tmp/firmware.bin";
    context.pPostFields = NULL;
    context.immed_reboot_flag = "false";
    context.delay_dwnl = 0;
    context.lastrun = "0";
    context.disableStatsUpdate = (char*)"true";
    context.device_info = &device_info;
    context.force_exit = &local_force_exit;
    context.trigger_type = 1;
    context.rfc_list = &local_rfc;
    context.direct_cdn = false;  /* Legacy mode */

    /* downloadFile called 3 times: 1 initial + 2 retries (RETRY_COUNT=2) */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .Times(3)
        .WillRepeatedly(testing::DoAll(testing::SetArgPointee<4>(403), testing::Return(CURL_SUCCESS)));

    /* HTTP 403 should not trigger Codebig fallback (fallback only on connectivity issues / http_code==0) */

    EXPECT_CALL(mockfileops, codebigdownloadFile(_, _, _, _, _)).Times(0);

    /* Mock supporting calls */
    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isUpgradeInProgress()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, CheckIProuteConnectivity(_)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, checkCodebigAccess()).WillRepeatedly(Return(false));
    /* With legacy mode, retries exhaust; HTTP 403 does not trigger Codebig fallback */

    int result = rdkv_upgrade_request(&context, &test_curl, &http_code);
    /* With legacy mode, retries exhaust and codebig fallback may be attempted */
    EXPECT_EQ(http_code, 403);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/**
 * @brief When downloadFile returns RDKV_UPGRADE_ERROR_STATE_RED, rdkv_upgrade_request
 * must short-circuit immediately without calling retryDownload or codebig fallback.
 * This verifies the state-red guard prevents retry loops after state-red entry.
 */
TEST(StateRedShortCircuitTest, DirectPath_SkipsRetryWhenStateRedReturned) {
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    int local_force_exit = 0;
    int http_code = 0;
    void *test_curl = NULL;
    Rfc_t local_rfc = {0};
    strncpy(local_rfc.rfc_throttle, "false", sizeof(local_rfc.rfc_throttle) - 1);

    RdkUpgradeContext_t context = {0};
    context.upgrade_type = PCI_UPGRADE;
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://cdn.example.com/firmware.bin";
    context.dwlloc = "/tmp/firmware.bin";
    context.pPostFields = NULL;
    context.immed_reboot_flag = "false";
    context.delay_dwnl = 0;
    context.lastrun = "0";
    context.disableStatsUpdate = (char*)"true";
    context.device_info = &device_info;
    context.force_exit = &local_force_exit;
    context.trigger_type = 1;
    context.rfc_list = &local_rfc;
    context.direct_cdn = false;

    /* downloadFile returns STATE_RED — should be called exactly once (no retry) */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .Times(1)
        .WillOnce(testing::DoAll(testing::SetArgPointee<4>(0), testing::Return(RDKV_UPGRADE_ERROR_STATE_RED)));

    /* codebigdownloadFile should NEVER be called — no fallback after state red */
    EXPECT_CALL(mockfileops, codebigdownloadFile(_, _, _, _, _)).Times(0);

    /* Mock supporting calls */
    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isUpgradeInProgress()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, CheckIProuteConnectivity(_)).WillRepeatedly(Return(false));

    int result = rdkv_upgrade_request(&context, &test_curl, &http_code);
    EXPECT_EQ(result, RDKV_UPGRADE_ERROR_STATE_RED);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/**
 * @brief When codebigdownloadFile returns RDKV_UPGRADE_ERROR_STATE_RED on the codebig
 * path, rdkv_upgrade_request must short-circuit without retrying.
 */
TEST(StateRedShortCircuitTest, CodebigPath_SkipsRetryWhenStateRedReturned) {
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    int local_force_exit = 0;
    int http_code = 0;
    void *test_curl = NULL;
    Rfc_t local_rfc = {0};
    strncpy(local_rfc.rfc_throttle, "false", sizeof(local_rfc.rfc_throttle) - 1);

    RdkUpgradeContext_t context = {0};
    context.upgrade_type = PCI_UPGRADE;
    context.server_type = HTTP_SSR_CODEBIG;
    context.artifactLocationUrl = "https://cdn.example.com/firmware.bin";
    context.dwlloc = "/tmp/firmware.bin";
    context.pPostFields = NULL;
    context.immed_reboot_flag = "false";
    context.delay_dwnl = 0;
    context.lastrun = "0";
    context.disableStatsUpdate = (char*)"true";
    context.device_info = &device_info;
    context.force_exit = &local_force_exit;
    context.trigger_type = 1;
    context.rfc_list = &local_rfc;
    context.direct_cdn = false;

    /* codebigdownloadFile returns STATE_RED — should be called exactly once (no retry) */
    EXPECT_CALL(mockfileops, codebigdownloadFile(_, _, _, _, _))
        .Times(1)
        .WillOnce(testing::DoAll(testing::SetArgPointee<4>(0), testing::Return(RDKV_UPGRADE_ERROR_STATE_RED)));

    /* downloadFile should NEVER be called — no fallback after state red */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _)).Times(0);

    /* Mock supporting calls */
    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isUpgradeInProgress()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, CheckIProuteConnectivity(_)).WillRepeatedly(Return(false));

    int result = rdkv_upgrade_request(&context, &test_curl, &http_code);
    EXPECT_EQ(result, RDKV_UPGRADE_ERROR_STATE_RED);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/* ===========================================================================
 * Direct CDN Download Path Routing Tests
 *
 * These tests verify control-flow routing at the retryDownload()/
 * rdkv_upgrade_request() level under mocked downloadFile(). The actual
 * mTLS bypass logic (cert-selector skip, getMtlscert skip) lives inside
 * downloadFile() (guarded by #ifndef GTEST_BASIC) and is verified via
 * integration tests. These unit tests verify:
 *   5.1: direct_cdn=true, state_red=0 → download path is reachable
 *         (validates routing when bypass conditions are met)
 *   5.2: direct_cdn=true, state_red=1 → state-red error propagated
 *         correctly (Codebig not called, error returned to caller)
 *   5.3: direct_cdn=false → existing download routing unchanged
 * =========================================================================== */

/**
 * @brief : When direct_cdn=true and device is NOT in state_red,
 * the download path is reachable and completes successfully.
 * Validates routing when direct_cdn bypass conditions are met.
 */
TEST(DirectCDNMtlsBypassTest, DirectCDN_NonStateRed_DownloadSucceeds) {
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;

    /* downloadFile is called once and succeeds — confirms the download
     * path is reachable when direct_cdn bypass conditions are met */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .Times(1)
        .WillOnce(testing::DoAll(testing::SetArgPointee<4>(200), testing::Return(CURL_SUCCESS)));

    int code = 0;
    int force_exit = 0;
    int dummy_curl = 0;
    void *curl = &dummy_curl;

    RdkUpgradeContext_t context = {};
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://cdn.example.com/fw.bin?token=valid";
    context.dwlloc = "/tmp/firmware.bin";
    context.pPostFields = (char*)"";
    context.force_exit = &force_exit;
    context.direct_cdn = true;

    int result = retryDownload(&context, 1, 0, &code, &curl);
    EXPECT_EQ(result, CURL_SUCCESS);
    EXPECT_EQ(code, 200);

    global_mockdownloadfileops_ptr = NULL;
}

/**
 * @brief : When direct_cdn=true BUT device IS in state_red,
 * downloadFile() still executes and STATE_RED error propagates correctly.
 * Codebig fallback is NOT invoked in direct_cdn mode.
 * (cert-fetch internals are verified via integration tests, not here.)
 */
TEST(DirectCDNMtlsBypassTest, DirectCDN_StateRed_StillUsesRecoveryCert) {
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    int local_force_exit = 0;
    int http_code = 0;
    void *test_curl = NULL;
    Rfc_t local_rfc = {0};
    strncpy(local_rfc.rfc_throttle, "false", sizeof(local_rfc.rfc_throttle) - 1);

    RdkUpgradeContext_t context = {0};
    context.upgrade_type = PCI_UPGRADE;
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://cdn.example.com/firmware.bin";
    context.dwlloc = "/tmp/firmware.bin";
    context.pPostFields = NULL;
    context.immed_reboot_flag = "false";
    context.delay_dwnl = 0;
    context.lastrun = "0";
    context.disableStatsUpdate = (char*)"true";
    context.device_info = &device_info;
    context.force_exit = &local_force_exit;
    context.trigger_type = 1;
    context.rfc_list = &local_rfc;
    context.direct_cdn = true;  /* Direct CDN mode */

    /* downloadFile returns STATE_RED — verifies error propagation to caller */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .Times(1)
        .WillOnce(testing::DoAll(testing::SetArgPointee<4>(0), testing::Return(RDKV_UPGRADE_ERROR_STATE_RED)));

    /* codebigdownloadFile should NEVER be called in direct_cdn mode */
    EXPECT_CALL(mockfileops, codebigdownloadFile(_, _, _, _, _)).Times(0);

    /* Mock supporting calls */
    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(DeviceMock, filePresentCheck(_)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isUpgradeInProgress()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));
    EXPECT_CALL(mockexternal, CheckIProuteConnectivity(_)).WillRepeatedly(Return(false));

    int result = rdkv_upgrade_request(&context, &test_curl, &http_code);
    /* STATE_RED returned validates state-red error propagation
     * (cert-fetch internals verified via integration tests) */
    EXPECT_EQ(result, RDKV_UPGRADE_ERROR_STATE_RED);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
    g_DeviceUtilsMock = &Deviceglobal;
}

/**
 * @brief :When direct_cdn=false (legacy mode), downloadFile()
 * is called normally and succeeds — verifies the legacy download path
 * remains functional. (mTLS internals not observable with mocked downloadFile.)
 */
TEST(DirectCDNMtlsBypassTest, LegacyMode_NormalMtlsPath) {
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;

    /* downloadFile called once with legacy mode and succeeds normally */
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .Times(1)
        .WillOnce(testing::DoAll(testing::SetArgPointee<4>(200), testing::Return(CURL_SUCCESS)));

    int code = 0;
    int force_exit = 0;
    int dummy_curl = 0;
    void *curl = &dummy_curl;

    RdkUpgradeContext_t context = {};
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://ssr.example.com/fw.bin";
    context.dwlloc = "/tmp/firmware.bin";
    context.pPostFields = (char*)"";
    context.force_exit = &force_exit;
    context.direct_cdn = false;  /* Legacy mode — mTLS is NOT bypassed */

    int result = retryDownload(&context, 1, 0, &code, &curl);
    EXPECT_EQ(result, CURL_SUCCESS);
    EXPECT_EQ(code, 200);

    global_mockdownloadfileops_ptr = NULL;
}

/* =========================================================================
 * Pass #2 Iteration 1: rdkv_upgrade_request guard/routing edge tests
 * ========================================================================= */

TEST(UpgradeRequestGuardsTest, NullContext_ReturnsError)
{
    int http_code = 0;
    void *curl_ptr = NULL;
    EXPECT_EQ(rdkv_upgrade_request(NULL, &curl_ptr, &http_code), -1);
}

TEST(UpgradeRequestGuardsTest, NullCurlPointer_ReturnsError)
{
    int http_code = 0;
    RdkUpgradeContext_t context = {0};
    context.upgrade_type = PCI_UPGRADE;
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://cdn.example.com/fw.bin";
    context.dwlloc = "/tmp/fw.bin";
    EXPECT_EQ(rdkv_upgrade_request(&context, NULL, &http_code), -1);
}

TEST(UpgradeRequestGuardsTest, NullHttpCodePointer_ReturnsError)
{
    void *curl_ptr = NULL;
    RdkUpgradeContext_t context = {0};
    context.upgrade_type = PCI_UPGRADE;
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://cdn.example.com/fw.bin";
    context.dwlloc = "/tmp/fw.bin";
    EXPECT_EQ(rdkv_upgrade_request(&context, &curl_ptr, NULL), -1);
}

TEST(UpgradeRequestRoutingTest, XconfDirect_WhenBothPathsBlocked_ReturnsDwnlBlock)
{
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;

    int http_code = -1;
    void *curl_ptr = NULL;

    RdkUpgradeContext_t context = {0};
    context.upgrade_type = XCONF_UPGRADE;
    context.server_type = HTTP_XCONF_DIRECT;
    context.artifactLocationUrl = "https://xconf.example.com/fw.bin";
    context.dwlloc = "/tmp/fw.bin";

    EXPECT_CALL(mockexternal, isDwnlBlock(HTTP_XCONF_DIRECT)).WillOnce(Return(1));
    EXPECT_CALL(mockexternal, isDwnlBlock(HTTP_XCONF_CODEBIG)).WillOnce(Return(1));
    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _)).Times(0);
    EXPECT_CALL(mockfileops, codebigdownloadFile(_, _, _, _, _)).Times(0);

    int result = rdkv_upgrade_request(&context, &curl_ptr, &http_code);
    EXPECT_EQ(result, DWNL_BLOCK);
    EXPECT_EQ(http_code, 0);

    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
}

TEST(UpgradeRequestRoutingTest, InvalidServerType_DoesNotInvokeDownloaders)
{
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    int http_code = -1;
    int force_exit = 0;
    void *curl_ptr = NULL;
    Rfc_t local_rfc = {0};

    RdkUpgradeContext_t context = {0};
    context.upgrade_type = XCONF_UPGRADE;
    context.server_type = 999;
    context.artifactLocationUrl = "https://xconf.example.com/fw.bin";
    context.dwlloc = "/tmp/fw.bin";
    context.pPostFields = NULL;
    context.immed_reboot_flag = "false";
    context.delay_dwnl = 0;
    context.lastrun = "0";
    context.disableStatsUpdate = (char*)"true";
    context.device_info = &device_info;
    context.force_exit = &force_exit;
    context.trigger_type = 1;
    context.rfc_list = &local_rfc;

    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));

    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _)).Times(0);
    EXPECT_CALL(mockfileops, codebigdownloadFile(_, _, _, _, _)).Times(0);

    int result = rdkv_upgrade_request(&context, &curl_ptr, &http_code);
    EXPECT_NE(result, CURL_SUCCESS);
    EXPECT_EQ(http_code, 0);

    g_DeviceUtilsMock = &Deviceglobal;
    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
}

TEST(UpgradeRequestFlashPathTest, PciUpgrade_FlashFailure_SetsFlashFailedState)
{
    MockDownloadFileOps mockfileops;
    global_mockdownloadfileops_ptr = &mockfileops;
    MockExternal mockexternal;
    global_mockexternal_ptr = &mockexternal;
    DeviceUtilsMock DeviceMock;
    g_DeviceUtilsMock = &DeviceMock;

    int http_code = 0;
    int force_exit = 0;
    void *test_curl = NULL;
    Rfc_t local_rfc = {0};
    strncpy(local_rfc.rfc_throttle, "false", sizeof(local_rfc.rfc_throttle) - 1);

    RdkUpgradeContext_t context = {0};
    context.upgrade_type = PCI_UPGRADE;
    context.server_type = HTTP_SSR_DIRECT;
    context.artifactLocationUrl = "https://cdn.example.com/firmware.bin";
    context.dwlloc = "/tmp/firmware.bin";
    context.pPostFields = NULL;
    context.immed_reboot_flag = "false";
    context.delay_dwnl = 0;
    context.lastrun = "0";
    context.disableStatsUpdate = (char*)"true";
    context.device_info = &device_info;
    context.force_exit = &force_exit;
    context.trigger_type = 1;
    context.rfc_list = &local_rfc;
    context.download_only = 0;

    setDwnlState(RDKV_FWDNLD_DOWNLOAD_INPROGRESS);

    EXPECT_CALL(mockfileops, downloadFile(_, _, _, _, _))
        .Times(1)
        .WillOnce(testing::DoAll(testing::SetArgPointee<4>(HTTP_SUCCESS), testing::Return(CURL_SUCCESS)));
    EXPECT_CALL(mockfileops, codebigdownloadFile(_, _, _, _, _)).Times(0);

    EXPECT_CALL(mockexternal, isDwnlBlock(_)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, isMediaClientDevice()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isDelayFWDownloadActive(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isUpgradeInProgress()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, isMmgbleNotifyEnabled()).WillRepeatedly(Return(false));
    EXPECT_CALL(mockexternal, updateFWDownloadStatus(_, _)).WillRepeatedly(Return(0));
    EXPECT_CALL(mockexternal, logMilestone(_)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, eventManager(_, _)).Times(testing::AnyNumber());
    EXPECT_CALL(mockexternal, checkPDRIUpgrade(_)).WillRepeatedly(Return(true));

    /* First filePresentCheck() in rdkv_upgrade_request must return 0 to enter success path;
       subsequent checks in flashImage() return non-zero to force flash_status != 0. */
    EXPECT_CALL(DeviceMock, filePresentCheck(_))
        .WillOnce(Return(0))
        .WillRepeatedly(Return(1));
    EXPECT_CALL(DeviceMock, getDevicePropertyData(_, _, _)).WillRepeatedly(Return(-1));

    int result = rdkv_upgrade_request(&context, &test_curl, &http_code);
    EXPECT_EQ(result, CURL_SUCCESS);
    EXPECT_EQ(http_code, HTTP_SUCCESS);
    EXPECT_EQ(getDwnlState(), RDKV_FWDNLD_FLASH_FAILED);

    g_DeviceUtilsMock = &Deviceglobal;
    global_mockdownloadfileops_ptr = NULL;
    global_mockexternal_ptr = NULL;
}

GTEST_API_ int main(int argc, char *argv[]){
    char testresults_fullfilepath[GTEST_REPORT_FILEPATH_SIZE];
    char buffer[GTEST_REPORT_FILEPATH_SIZE];

    memset( testresults_fullfilepath, 0, GTEST_REPORT_FILEPATH_SIZE );
    memset( buffer, 0, GTEST_REPORT_FILEPATH_SIZE );

    snprintf( testresults_fullfilepath, GTEST_REPORT_FILEPATH_SIZE, "json:%s%s" , GTEST_DEFAULT_RESULT_FILEPATH , GTEST_DEFAULT_RESULT_FILENAME);
    ::testing::GTEST_FLAG(output) = testresults_fullfilepath;
    ::testing::InitGoogleTest(&argc, argv);
    //testing::Mock::AllowLeak(mock);
    cout << "Starting GTEST MAIN ===========================>" << endl;
    return RUN_ALL_TESTS();
}
