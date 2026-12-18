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

#ifndef  _RDKV_CDL_H_
#define  _RDKV_CDL_H_

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

/* Forward declarations for types that may not be available in all contexts */
typedef struct filedwnl FileDwnl_t;
typedef struct credential MtlsAuth_t;
typedef struct deviceproperty DeviceProperty_t;
#include <inttypes.h>
#include <ctype.h>

#include <stdbool.h>

#ifndef GTEST_ENABLE
#ifdef T2_EVENT_ENABLED
#include <telemetry_busmessage_sender.h>
#include "urlHelper.h"
#endif
#include <secure_wrapper.h>
#endif
#include "json_process.h"

#define SUCCESS 1
#define FAILURE -1

#define RDKV_FW_UPGRADER "RdkvFwUpgrader"

#define CURL_PID_FILE "/tmp/.curl.pid"
#define FWDNLD_PID_FILE "/tmp/.fwdnld.pid"

#ifndef GTEST_ENABLE
    #define STATE_RED_SPRT_FILE "/lib/rdk/stateRedRecovery.sh"
    #define STATEREDFLAG "/tmp/stateRedEnabled"
#else
    #define STATE_RED_SPRT_FILE "/tmp/stateSupport"
    #define STATEREDFLAG "/tmp/stateRedEnabled"
#endif
#define DIRECT_BLOCK_FILENAME "/tmp/.lastdirectfail_cdl"
#define CB_BLOCK_FILENAME "/tmp/.lastcodebigfail_cdl"
#define HTTP_CDL_FLAG "/tmp/device_initiated_rcdl_in_progress"
#define SNMP_CDL_FLAG "/tmp/device_initiated_snmp_cdl_in_progress"
#define ECM_CDL_FLAG "/tmp/ecm_initiated_cdl_in_progress"
#define EnableOCSPStapling "/tmp/.EnableOCSPStapling"
#define EnableOCSP "/tmp/.EnableOCSPCA"
#define PREVIOUS_FLASHED_IMAGE "/opt/previous_flashed_file_name"
#define CURRENTLY_RUNNING_IMAGE "/tmp/currently_running_image_name"
#define CDL_FLASHED_IMAGE "/opt/cdl_flashed_file_name"
#define CB_RETRY_COUNT 1
#define RETRY_COUNT 2
#define HTTP_SSR_DIRECT 0
#define HTTP_SSR_CODEBIG 1
#define HTTP_XCONF_DIRECT 2
#define HTTP_XCONF_CODEBIG 3
#define HTTP_UNKNOWN 5
#define PCI_UPGRADE 0
#define PDRI_UPGRADE 1
#define XCONF_UPGRADE 2
#define PERIPHERAL_UPGRADE  3
#define DIRECT_CDN_RETRY_ERR -2
#define LEGACY_ALL_UPGRADE -1  /* Legacy mode: all artifacts in sequence */

#define INITIAL_VALIDATION_SUCCESS 0
#define INITIAL_VALIDATION_FAIL 1
#define INITIAL_VALIDATION_DWNL_INPROGRESS 2
#define INITIAL_VALIDATION_DWNL_COMPLETED 3

//File containing common firmware download state variables
#define STATUS_FILE "/opt/fwdnldstatus.txt"

#define MAX_BUFF_SIZE 512
#define MAX_BUFF_SIZE1 256
#define MIN_BUFF_SIZE 64
#define MIN_BUFF_SIZE1 32
#define SMALL_SIZE_BUFF 8
#define DWNL_PATH_FILE_LEN 128
#define DOWNLOAD_PATHNAME_CAPACITY 128
#define FIRMWARE_FILENAME_MAX_LENGTH 255

/*
 * Validate a firmware basename before it is used in a privileged path.
 *
 * A valid name is non-empty, is not '.' or '..', is at most
 * FIRMWARE_FILENAME_MAX_LENGTH characters long, and contains only ASCII
 * letters, digits, '.', '_' or '-'.  Directory separators, traversal
 * components, shell/path metacharacters and truncated names are rejected.
 * The check is deliberately lexical; callers that open files must still
 * enforce their directory and symlink policy separately.
 */
static inline bool isFirmwareFilenameValid(const char *name)
{
    size_t index;

    if (name == NULL || name[0] == '\0' || strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        return false;
    }
    for (index = 0; index <= FIRMWARE_FILENAME_MAX_LENGTH && name[index] != '\0'; ++index) {
        unsigned char character = (unsigned char)name[index];
        if (!((character >= 'a' && character <= 'z') ||
              (character >= 'A' && character <= 'Z') ||
              (character >= '0' && character <= '9') ||
              character == '.' || character == '_' || character == '-')) {
            return false;
        }
    }
    return index <= FIRMWARE_FILENAME_MAX_LENGTH;
}
/* Append the legacy peripheral-list delimiter only when comma and NUL both fit. */
static inline bool appendPeripheralListDelimiter(char *list, size_t capacity)
{
    size_t length;

    if (list == NULL || capacity < 2) {
        return false;
    }
    length = strnlen(list, capacity);
    if (length == 0 || length >= capacity - 1) {
        return false;
    }
    list[length] = ',';
    list[length + 1] = '\0';
    return true;
}

/*
 * Append one successfully downloaded peripheral archive to the in-memory
 * comma-separated list.  The helper reserves space for the optional comma,
 * firmware name, and .tgz suffix before modifying the buffer, so an
 * incomplete record is never written and the caller can roll back by keeping
 * the previous length unchanged.
 */
static inline bool appendDownloadedVersion(char *buffer, size_t capacity, size_t *length, const char *firmwareName)
{
    size_t remaining;
    size_t nameLength;
    size_t separatorLength;
    size_t used;

    if (buffer == NULL || length == NULL || firmwareName == NULL || *length >= capacity) {
        return false;
    }

    used = *length;
    remaining = capacity - used;
    nameLength = strlen(firmwareName);
    separatorLength = used > 0 ? 1 : 0;

    if (nameLength >= remaining) {
        return false;
    }
    remaining -= nameLength;
    if (sizeof(".tgz") - 1 >= remaining) {
        return false;
    }
    remaining -= sizeof(".tgz") - 1;
    if (separatorLength >= remaining) {
        return false;
    }

    if (separatorLength) {
        buffer[used++] = ',';
    }
    memcpy(buffer + used, firmwareName, nameLength);
    used += nameLength;
    memcpy(buffer + used, ".tgz", sizeof(".tgz"));
    used += sizeof(".tgz") - 1;
    *length = used;
    return true;
}
#define FLASH_HEADER_PATH_CAPACITY 128
#define FIRMWARE_CLEANUP_PATH_MAX (FLASH_HEADER_PATH_CAPACITY - sizeof(".header"))

/*
 * Validate a firmware path before failure cleanup unlinks it or its .header file.
 *
 * @param path Candidate firmware path to validate.
 * @param directory Configured firmware directory the path must be directly under.
 * @return true when path is a safe direct-child basename and leaves room for
 *         the .header suffix; false for NULL, malformed, outside, nested, or
 *         overlong paths.
 */
static inline bool isFirmwareCleanupPathValid(const char *path, const char *directory)
{
    size_t directoryLength;
    size_t pathLength;
    const char *name;
    if (path == NULL || directory == NULL || directory[0] != '/') return false;
    directoryLength = strnlen(directory, MAX_BUFF_SIZE);
    pathLength = strnlen(path, DWNL_PATH_FILE_LEN);
    if (directoryLength == MAX_BUFF_SIZE || pathLength > FIRMWARE_CLEANUP_PATH_MAX) return false;
    while (directoryLength > 1 && directory[directoryLength - 1] == '/') --directoryLength;
    if (directoryLength <= 1 || pathLength <= directoryLength + 1 ||
        strncmp(path, directory, directoryLength) != 0 || path[directoryLength] != '/') return false;
    name = path + directoryLength + 1;
    while (*name == '/') ++name;
    if (*name == '\0') return false;
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) return false;
    return strspn(name, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-") == strlen(name);
}

//TLS values and timeouts
//#define CURL_TLS_TIMEOUT 7200L
#define TLS "--tlsv1.2"

#define FILE_CONTENT_LEN "/tmp/.chunk_download_curl_headers"
#define DIFDPID "/tmp/DIFD.pid"

#define HTTP_CODE_FILE "/opt/xconf_curl_httpcode"
#define CURL_PROGRESS_FILE "/opt/curl_progress"
#define DWNL_URL_VALUE "/opt/.dnldURL"
#define RED_STATE_REBOOT        "/opt/red_state_reboot"

#define IARM_EVENT_BINARY_LOCATION "/usr/bin/IARM_event_sender"
#define IMG_DWL_EVENT "ImageDwldEvent"
#define FW_STATE_EVENT "FirmwareStateEvent"
#define RED_STATE_EVENT "RedStateEvent"

#define HTTP_SUCCESS 200
#define HTTP_CHUNK_SUCCESS 206
#define HTTP_PAGE_NOT_FOUND 404
#define CURL_SUCCESS 0
#define CURL_COULDNT_RESOLVE_HOST 6
#define CURL_CONNECTIVITY_ISSUE 7
#define CURLTIMEOUT 28
#define CURL_LOW_BANDWIDTH 18
#define CURL_RECV_ERROR 56
#define CHUNK_DWNL_ENABLE 1
#define DWNL_BLOCK -2
#define REBOOT_PENDING_DELAY "2"
#define CODEBIG_SIGNING_FAILED -7

#define RDKV_FWDNLD_UNINITIALIZED 0
#define RDKV_FWDNLD_DOWNLOAD_INIT 1
#define RDKV_FWDNLD_DOWNLOAD_INPROGRESS 2
#define RDKV_FWDNLD_DOWNLOAD_EXIT 3
#define RDKV_FWDNLD_DOWNLOAD_COMPLETE 4
#define RDKV_FWDNLD_DOWNLOAD_FAILED 5
#define RDKV_FWDNLD_FLASH_INPROGRESS 6
#define RDKV_FWDNLD_FLASH_COMPLETE 7
#define RDKV_FWDNLD_FLASH_FAILED 8
#define RDKV_XCONF_FWDNLD_DOWNLOAD_INIT 9
#define RDKV_XCONF_FWDNLD_DOWNLOAD_INPROGRESS 10
#define RDKV_XCONF_FWDNLD_DOWNLOAD_EXIT 12
#define RDKV_XCONF_FWDNLD_DOWNLOAD_COMPLETE 13
#define RDKV_XCONF_FWDNLD_DOWNLOAD_FAILED 14

#define APP_BACKGROUND 0
#define APP_FOREGROUND 1

int chunkDownload(FileDwnl_t *pfile_dwnl, MtlsAuth_t *sec, unsigned int speed_limit, int *httpcode);
void uninitialize(int);
int initialize(void);
int logFileData(const char *file_path);
int checkTriggerUpgrade(XCONFRES *pResponse, const char *model, int upgrade_type);
int DirectCDNDownload(XCONFRES *response, char *cur_img_name,
                      DeviceProperty_t *device_info, int server_type, int *pHttp_code);
int flashImage(const char *server_url, const char *upgrade_file, const char *reboot_flag, const char *proto, int upgrade_type, const char *maint,int trigger_type);
int postFlash(const char *maint, const char *upgrade_file, int upgrade_type, const char *reboot_flag,int trigger_type);
void updateUpgradeFlag(int action);
void t2CountNotify(char *marker, int val);
void t2ValNotify(char *marker, char *val);
void setAppMode(int mode);
int getAppMode(void);
void setDwnlState(int state);
int getDwnlState(void);
int startFactoryProtectService(void);
int initialValidation(void);

#endif
