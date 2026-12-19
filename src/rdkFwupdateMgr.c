/*
 * Copyright 2025 Comcast Cable Communications Management, LLC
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

/**
 * @file rdkFwupdateMgr.c
 * @brief Main entry point for RDK Firmware Updater daemon.
 *
 * This file contains the daemon's main() function and initialization logic.
 * The daemon operates as a systemd service that:
 * - Initializes device information (model, firmware version, etc.)
 * - Sets up D-Bus service for client communication
 * - Runs GLib main loop to handle async D-Bus requests
 * - Manages firmware update operations via XConf server integration
 *
 * Execution flow:
 * 1. STATE_INIT: Initialize logging, device info, IARM, RFC
 * 2. STATE_INIT_VALIDATION: Validate device state and configuration
 * 3. STATE_IDLE: Run D-Bus main loop waiting for client requests
 * 4. Cleanup on shutdown signal or error
 *
 * The daemon exposes D-Bus methods (RegisterProcess, CheckForUpdate, etc.)
 * and handles them asynchronously to avoid blocking the main event loop.
 */

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <pthread.h>
#include <signal.h>
#ifdef USE_EXTENDED_LOGGER_INIT
#include "rdk_logger.h"  /* For rdk_logger_ext_init and types */
#endif
#include "rdkv_cdl.h"
#include "rdkv_upgrade.h"
#ifndef GTEST_ENABLE
#include "downloadUtil.h"
#endif
#include "download_status_helper.h"
#include "device_status_helper.h"
#include "iarmInterface.h"
#include "rfcinterface.h"
#ifndef GTEST_ENABLE
#include "common_device_api.h"
#include "urlHelper.h"
#include "rdk_fwdl_utils.h"
#include "system_utils.h"
#include "rdk_logger_milestone.h"
#else
#include "rdkv_cdl_log_wrapper.h"
#include "miscellaneous.h"
#endif
#include "json_process.h"
#include "device_api.h"
#include "deviceutils.h"
#include "iarmInterface.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include <sys/file.h>
//#ifdef ENABLE_DBUS
#include <glib.h>
#include <gio/gio.h>
#include "dbus/rdkv_dbus_server.h"
//#endif

#define JSON_STR_LEN        1000

#define DOWNLOADED_PERIPHERAL_VERSION "/tmp/downloaded_peripheral_versions.txt"
#define MAX_VER_LEN             10
#define TWO_FIFTY_SIX           256
#define DOWNLOADED_VERS_SIZE    TWO_FIFTY_SIX
#define URL_MAX_LEN1 URL_MAX_LEN + 128
#define DWNL_PATH_FILE_LEN1 DWNL_PATH_FILE_LEN + 32

/**
 * Global state variables.
 * 
 * These are initialized at daemon startup and used throughout the update lifecycle.
 * device_info: Device model, partner ID, serial number, etc.
 * cur_img_detail: Current running firmware version and image name
 * rfc_list: RFC (Remote Feature Control) configuration values
 */
DeviceProperty_t device_info;
ImageDetails_t cur_img_detail;
Rfc_t rfc_list;

bool isCriticalUpdate = false;

char disableStatsUpdate[4] = { 0 };
int long_term_cert = 0; 

char lastrun[64] = { 0 };
char immed_reboot_flag[12] = { 0 };
int delay_dwnl = 0;

static int proto = 1;
static int trigger_type = 0;
static int DwnlState = RDKV_FWDNLD_UNINITIALIZED;
void *curl = NULL;
static pthread_mutex_t mutuex_dwnl_state = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t app_mode_status = PTHREAD_MUTEX_INITIALIZER;
static int app_mode = 1;
int force_exit = 0;

/**
 * @brief Daemon state machine enumeration.
 *
 * Represents the lifecycle of the daemon:
 * - STATE_INIT: Initial setup (logging, device info, IARM, RFC)
 * - STATE_INIT_VALIDATION: Validate device configuration
 * - STATE_IDLE: D-Bus event loop (waiting for client requests)
 * - STATE_CHECK_UPDATE: (Future) Explicit check for update
 * - STATE_DOWNLOAD_UPDATE: (Future) Firmware download
 * - STATE_UPGRADE: (Future) Firmware flash and reboot
 *
 * Current implementation uses STATE_IDLE as main operational state where
 * D-Bus methods handle update checks asynchronously.
 */
typedef enum {
    STATE_INIT_VALIDATION,
    STATE_INIT,
    STATE_IDLE,
    STATE_CHECK_UPDATE,
    STATE_DOWNLOAD_UPDATE,
    STATE_UPGRADE
} FwUpgraderState;
FwUpgraderState currentState;


void t2CountNotify(char *marker, int val) {
#ifdef T2_EVENT_ENABLED
    t2_event_d(marker, val);
#endif
}

void t2ValNotify( char *marker, char *val )
{
#ifdef T2_EVENT_ENABLED
    t2_event_s(marker, val);
#endif
}

/* Description: Get trigger type info.
 * @param: NA
 * @return: int
 * */
int getTriggerType()
{
    return trigger_type;
}

/* Description: Set App mode.
 * @param: state : set state
 * @return: void
 * */
void setAppMode(int mode)
{
    pthread_mutex_lock(&app_mode_status);
    app_mode = mode;
    SWLOG_INFO("%s: app mode = %d\n", __FUNCTION__, app_mode);
    pthread_mutex_unlock(&app_mode_status);
}
/* Description: Get App mode
 * @param: void
 * @return: int : return state
 * */
int getAppMode(void)
{
    int mode = 1;
    pthread_mutex_lock(&app_mode_status);
    mode = app_mode;
    pthread_mutex_unlock(&app_mode_status);
    SWLOG_INFO("%s: app mode = %d\n", __FUNCTION__, mode);
    return mode;
}
/* Description: Set Download state.
 * @param: state : set state
 * @return: void
 * */
void setDwnlState(int state)
{
    pthread_mutex_lock(&mutuex_dwnl_state);
    DwnlState = state;
    pthread_mutex_unlock(&mutuex_dwnl_state);
    SWLOG_INFO("%s: status = %d\n", __FUNCTION__, state);
}
/* Description: Get Download state
 * @param: void
 * @return: int : return state
 * */
int getDwnlState(void)
{
    int curdwnl_state = 0;
    pthread_mutex_lock(&mutuex_dwnl_state);
    curdwnl_state = DwnlState;
    pthread_mutex_unlock(&mutuex_dwnl_state);
    SWLOG_INFO("%s: status = %d\n", __FUNCTION__, curdwnl_state);
    return curdwnl_state;
}

/* Description: Callback function trigger by mm using iarm
 * @param: int: app_mode : foreground/background 1/0
 * @return: void
 * */
void interuptDwnl(int app_mode)
{
    int dwnl_state = 0;
    int curl_ret = 99;
    unsigned int speed = 0;
    unsigned int bytes_dwnled = 0;
    SWLOG_INFO("Checking Interupt download\n");
    setAppMode(app_mode);
    dwnl_state = getDwnlState();
    if ((0 == (strncmp(rfc_list.rfc_throttle, "true", 4))) && (dwnl_state == RDKV_FWDNLD_DOWNLOAD_INPROGRESS)) {
        bytes_dwnled = doGetDwnlBytes(curl);
        SWLOG_INFO("Bytes Downloaded = %u\n", bytes_dwnled);
        if (app_mode == 0) {
            speed = atoi(rfc_list.rfc_topspeed);
            /*If Throttle speed value is zero stopping the download */
            if (speed == 0) {
                force_exit = 1;
                SWLOG_INFO("app mode is background and download speed is set to:%d\n", speed);
                /*Below function set the value in download lib to stop the downlaod */
                setForceStop(1);
                if (!(strncmp(device_info.maint_status, "true", 4))) {
                    eventManager("MaintenanceMGR", MAINT_FWDOWNLOAD_ERROR);
                }
                eventManager(FW_STATE_EVENT, FW_STATE_FAILED);
                SWLOG_INFO("Download is going to stop\n");
                return;
            }
            if (curl != NULL && bytes_dwnled > 0) {
                SWLOG_INFO("Pause download and unpause with speed %s=>%u\n", rfc_list.rfc_topspeed, speed);
                curl_ret = doInteruptDwnl(curl, speed);
            }
        } else if (app_mode == 1){
            speed = 0;
            if (curl != NULL && bytes_dwnled > 0) {
                SWLOG_INFO("Pause download and unpause with UnThrottle mode %u\n", speed);
                curl_ret = doInteruptDwnl(curl, speed);
            }
        }
    } else {
        SWLOG_INFO("Throttle rfc=%s\nFile Download alreday completed or not started\n", rfc_list.rfc_throttle);
    }
    /* If unpause fail forefully stop the download */
    if (curl_ret == DWNL_UNPAUSE_FAIL) {
        SWLOG_ERROR("Curl Unpause fail:%d\n", curl_ret);
        doStopDownload(curl);
        curl = NULL;
    }
}

void handle_signal(int no, siginfo_t* info, void* uc)
{

    SWLOG_INFO("Raise SIGUSR1 signal\n");
    force_exit = 1;
    setForceStop(1);
    if (!(strncmp(device_info.maint_status, "true", 4))) {
        eventManager("MaintenanceMGR", MAINT_FWDOWNLOAD_ERROR);
    }
    eventManager(FW_STATE_EVENT, FW_STATE_FAILED);
    SWLOG_INFO("Download is going to stop and aborted\n");
    updateUpgradeFlag(2);
}

/* Description: initialize function
 * @param: void
 * @return: int SUCCESS 1 AND FAILURE -1
 * */
int initialize(void) {
    DownloadData DwnLoc;
    int ret = -1;
    char post_data[] = "{\"jsonrpc\":\"2.0\",\"id\":\"3\",\"method\":\"org.rdk.MaintenanceManager.1.getMaintenanceMode\",\"params\":{}}";
#if defined(IARM_ENABLED)
    char mfr_model[sizeof(device_info.model)] = {0};
    size_t mfr_model_len = 0;
#endif

#ifdef T2_EVENT_ENABLED
    t2_init("rdkfwupgrader");
#endif
 
    *cur_img_detail.cur_img_name = 0;
    *rfc_list.rfc_incr_cdl = 0;
    *rfc_list.rfc_mtls = 0;
    *rfc_list.rfc_throttle = 0;
    *rfc_list.rfc_topspeed = 0;

    ret = getDeviceProperties(&device_info);
    if(-1 == ret) {
        SWLOG_INFO("getDeviceProperties() return fail\n");
        return ret ;
    }
    ret = getImageDetails(&cur_img_detail);
    if(-1 == ret) {
        SWLOG_INFO("getImageDetails() return fail\n");
        return ret ;
    }
    getRFCSettings(&rfc_list);
    ret = createDir(device_info.difw_path);
    if (-1 == ret) {
        SWLOG_INFO("createDir() return fail. Dir name:%s\n", device_info.difw_path);
        return ret;
    }
    init_event_handler();
#if defined(IARM_ENABLED)
    mfr_model_len = GetModelNameUsingMFR(mfr_model, sizeof(mfr_model));
    if (mfr_model_len > 0) {
        snprintf(device_info.model, sizeof(device_info.model), "%s", mfr_model);
        SWLOG_INFO("initialize: Using model name retrieved from MFR: %s\n", device_info.model);
    } else {
        SWLOG_ERROR("initialize: MFR model retrieval failed; retaining legacy model: %s\n", device_info.model);
    }
#endif
    if (0 == (strncmp(device_info.maint_status, "true", 4))) {
        DwnLoc.pvOut = NULL;
        DwnLoc.datasize = 0;
        DwnLoc.memsize = 0;
        if( allocDowndLoadDataMem( &DwnLoc, DEFAULT_DL_ALLOC ) == 0 )
        {
            getJsonRpc(post_data, &DwnLoc);
            if( (strstr((char*)DwnLoc.pvOut, "BACKGROUND")) != NULL ) {
                SWLOG_INFO("%s: Setting mode to BACKGROUND\n", __FUNCTION__);
                setAppMode(0);//MM mode is background so set to 0
            }
            free( DwnLoc.pvOut );
        }
    }
    return 1;
}

/* Description: uninitialize function
 * @param: void
 * @return: void
 * */
void uninitialize(int fwDwnlStatus) {
#ifdef T2_EVENT_ENABLED
    t2_uninit();
#endif
    pthread_mutex_destroy(&mutuex_dwnl_state);
    pthread_mutex_destroy(&app_mode_status);
    term_event_handler();
    updateUpgradeFlag(2);
    if((fwDwnlStatus != INITIAL_VALIDATION_DWNL_INPROGRESS) && ((filePresentCheck(DIFDPID)) == 0)) {
        SWLOG_INFO("Deleting DIFD.pid file\n");
        unlink(DIFDPID);
    }
    log_exit();
}

//TODO: Below functio is use only for temporary. Once all script convert to C
//      We have to change this logic.
void updateUpgradeFlag(int action)
{
    char *flag_file = NULL;
    if (0 == (strncmp(device_info.dev_type, "mediaclient", 11))) {
        flag_file = "/tmp/.imageDnldInProgress";
    } else if (proto == 1) {
        flag_file = HTTP_CDL_FLAG;
    } else {
        flag_file = SNMP_CDL_FLAG;
    }
    if (action == 1) {
        createFile(flag_file);
    } else if (action == 2 && (0 == (filePresentCheck(flag_file)))) {
        unlink(flag_file);
    }
}

int getOPTOUTValue(const char *file_name)
{
    int status = -1;
    FILE *fp = NULL;
    char tbuff[80] = {0};

    if (file_name == NULL) {
        return status;
    }

    fp = fopen(file_name, "r");
    if (fp != NULL) {
        while(NULL != fgets(tbuff, sizeof(tbuff), fp)) {
            if (strstr(tbuff,"softwareoptout")) {
                SWLOG_INFO("softwareoptout value =%s.\n", tbuff);
		break;
	    }
	}
    } else {
        SWLOG_ERROR("Unable to open file=%s\n", file_name);
	return status;
    }

    if (strstr(tbuff, "IGNORE_UPDATE")) {
        status = 1;
    }else if(strstr(tbuff, "ENFORCE_OPTOUT")) {
        status = 0;
    }
    fclose(fp);
    return status;
}

int peripheral_firmware_dndl( char *pCloudFWLocation, char *pPeripheralFirmwares )
{
    FILE *fp;
    char *pPeriphFW;
    char *pSavedFW;
    char *pSavedDetails;
    char *pFW;
    char *pDeviceName;      // based upon function input arg pPeripheralFirmwares
    char *pDeviceType;      // based upon function input arg pPeripheralFirmwares
    char *pDeviceVer;       // based upon function input arg pPeripheralFirmwares
    char *pPrevDlVers = NULL;
    char *pDownloadedVers;
    char *pTmp;
    size_t szLen;
    size_t szRunningLen = 0;
    int iVerCmp;
    int iRet = 0;
    int http_code;
    int iCurlCode;
    char *pCurVer;
    char *pCurFW;
    char cDLStoreLoc[DWNL_PATH_FILE_LEN];       // TODO: dynamically allocate buffers
    char cSourceURL[URL_MAX_LEN];
    char cTmpCloudFW[100];
    char cCurVerBuf[200];
    char cTmpCurVerBuf[sizeof(cCurVerBuf)];
    char cTmpPrevVerBuf[sizeof(cCurVerBuf)];
    bool bTriggerDL;


    SWLOG_INFO( "%s: pPeripheralFirmwares = %s\n", __FUNCTION__, pPeripheralFirmwares );

    GetFileContents( &pPrevDlVers, DOWNLOADED_PERIPHERAL_VERSION );
    if( pPrevDlVers != NULL)
    {
        SWLOG_INFO( "%s: PrevDownload Versions = %s\n", __FUNCTION__, pPrevDlVers  );
    }

    szLen = strnlen( pPeripheralFirmwares, 959 ) + 1;       // 959 is just some sort of arbitrary limit
    pPeriphFW = malloc( szLen );    // make room for a copy of input arg plus NULL byte
    if( pPeriphFW != NULL )
    {
        pDownloadedVers = malloc( DOWNLOADED_VERS_SIZE );
        if( pDownloadedVers != NULL )
        {
            *pDownloadedVers = 0;

            GetRemoteVers( cCurVerBuf, sizeof(cCurVerBuf) );    // what's in the device
            SWLOG_INFO( "%s: GetRemoteVers found cCurVerBuf = %s\n", __FUNCTION__,  cCurVerBuf );
            snprintf( pPeriphFW, szLen, "%s", pPeripheralFirmwares );
            pFW = strtok_r( pPeriphFW, ",", &pSavedFW );

            while( pFW != NULL )
            {
                if (!isFirmwareFilenameValid(pFW)) {
                    SWLOG_ERROR("%s: rejected unsafe peripheral filename\n", __FUNCTION__);
                    iRet = -1;
                    pFW = strtok_r(NULL, ",", &pSavedFW);
                    continue;
                }
                bTriggerDL = true;

                SWLOG_INFO( "%s: pFW = %s\n", __FUNCTION__, pFW );
                snprintf( cTmpCloudFW, sizeof(cTmpCloudFW), "%s", pFW );      //save a copy, example XR11-20_firmware_1.1.4.1

                pDeviceName = strtok_r( cTmpCloudFW, "_", &pSavedDetails );
                pDeviceType = strtok_r( NULL, "_", &pSavedDetails );    // should be pointing to firmware, audio, dsp, or kw_model
                pDeviceVer = strtok_r( NULL, "_", &pSavedDetails );     // really just the last bit

                SWLOG_INFO( "%s: pDeviceName = %s\n", __FUNCTION__, pDeviceName );
                SWLOG_INFO( "%s: pDeviceType = %s\n", __FUNCTION__, pDeviceType );
                SWLOG_INFO( "%s: pDeviceVer = %s\n", __FUNCTION__, pDeviceVer );


                if( bTriggerDL == true && pPrevDlVers != NULL && *pPrevDlVers )
                {
                    snprintf( cTmpPrevVerBuf, sizeof(cTmpPrevVerBuf), "%s", pPrevDlVers );
                    pTmp = strtok_r( cTmpPrevVerBuf, ",", &pSavedDetails );

                    while( pTmp != NULL )
                    {
                        SWLOG_INFO( "%s: Finding pDeviceType = %s and pDeviceVer= %s in pTmp = %s\n", __FUNCTION__, pDeviceType, pDeviceVer, pTmp );
                        if( strstr( pTmp, pDeviceName ) && strstr( pTmp, pDeviceType ) && strstr( pTmp, pDeviceVer ) )  // we've already downloaded this version
                        {
                            bTriggerDL = false;
                            SWLOG_INFO( "%s: Prev downloaded FW and requested cloud FW download versions are the same (%s)\n", __FUNCTION__, pDeviceVer );
                            break;              // no point in continuing
                        }

                        pTmp = strtok_r( NULL, ",", &pSavedDetails );
                    }
                }

                if( bTriggerDL == true )
                {
                    snprintf( cTmpCurVerBuf, sizeof(cTmpCurVerBuf), "%s", cCurVerBuf );     // makes a copy again
                    pCurFW = strtok_r( cTmpCurVerBuf, ",", &pSavedDetails );
                    while( pCurFW != NULL )
                    {
                   
                        // pCurVer == the current version in the device
                        // pDeviceVer == the version xconf says to load
                        // the strncmp works as long as versions are equal length
                        // if they are unequal lengths, pDeviceVer = "1.4.0.0" and pCurVer = "1.4.0", then
                        // the strncmp will be a positive value causing a peripheral upgrade.
                        if( (pDeviceName != NULL) && strstr( pCurFW, pDeviceName ) && strstr( pCurFW, pDeviceType) )
                        {
                            if( (pCurVer=strrchr( pCurFW, '_' )) != NULL )  // find last underscore char ('_')
                            {
                                ++pCurVer;          // point to character after '_' 
                                iVerCmp = strncmp( pDeviceVer, pCurVer, MAX_VER_LEN );
                                SWLOG_INFO( "%s: Compared pDeviceVer = %s and pCurVer = %s, output = %d\n", __FUNCTION__, pDeviceVer, pCurVer, iVerCmp );
                                if( iVerCmp <= 0 )     // the version in the device is newer or same, no upgrade needed
                                {
                                    SWLOG_INFO( "%s: The version in the device is newer or same, no upgrade needed\n", __FUNCTION__ );
                                    bTriggerDL = false;
                                }
                            }
                        }
                        pCurFW = strtok_r( NULL, ",", &pSavedDetails );
                    }                
                }
                if( bTriggerDL == true )
                {
                    int urlLength = snprintf(cSourceURL, sizeof(cSourceURL), "%s/%s.tgz", pCloudFWLocation, pFW);
                    int pathLength = snprintf(cDLStoreLoc, sizeof(cDLStoreLoc), "%s/%s.tgz", device_info.difw_path, pFW);
                    if (urlLength < 0 || (size_t)urlLength >= sizeof(cSourceURL) ||
                        pathLength < 0 || (size_t)pathLength >= sizeof(cDLStoreLoc)) {
                        SWLOG_ERROR("%s: peripheral destination or URL exceeds capacity\n", __FUNCTION__);
                        iRet = -1;
                        pFW = strtok_r(NULL, ",", &pSavedFW);
                        continue;
                    }
                    size_t previousDownloadedLen = szRunningLen;
                    if (!appendDownloadedVersion(pDownloadedVers, DOWNLOADED_VERS_SIZE, &szRunningLen, pFW))
                    {
                        SWLOG_ERROR("%s: Peripheral download list exceeds %zu bytes\n", __FUNCTION__, (size_t)DOWNLOADED_VERS_SIZE);
                        iRet = -1;
                        break;
                    }

                    SWLOG_INFO( "%s: firmware filename with path = %s\n", __FUNCTION__,  cDLStoreLoc );
                    if( filePresentCheck( cDLStoreLoc ) != 0 )
                    {
                        snprintf( cTmpCurVerBuf, sizeof(cTmpCurVerBuf), "%s_%s_", pDeviceName, pDeviceType );   // reuse cTmpCurVerBuf
                        eraseTGZItemsMatching( device_info.difw_path, cTmpCurVerBuf );
                    }

                    SWLOG_INFO( "%s: Requesting upgrade to %s from %s\n", __FUNCTION__, cDLStoreLoc, cSourceURL );

                    //context structure for rdkv_upgrade_request()
                    RdkUpgradeContext_t peripheral_context = {0};
                    peripheral_context.upgrade_type = PERIPHERAL_UPGRADE;
                    peripheral_context.server_type = HTTP_SSR_DIRECT;
                    peripheral_context.artifactLocationUrl = cSourceURL;
                    peripheral_context.dwlloc = cDLStoreLoc;
                    peripheral_context.pPostFields = NULL;
                    peripheral_context.immed_reboot_flag = immed_reboot_flag;
                    peripheral_context.delay_dwnl = delay_dwnl;
                    peripheral_context.lastrun = lastrun;
                    peripheral_context.disableStatsUpdate = disableStatsUpdate;
                    peripheral_context.device_info = &device_info;
                    peripheral_context.force_exit = &force_exit;
                    peripheral_context.trigger_type = trigger_type;
                    peripheral_context.rfc_list = &rfc_list;

                    iCurlCode = rdkv_upgrade_request(&peripheral_context, &curl, &http_code);
                    
                    // Handle library-specific errors (negative values) - Daemon NEVER exits
                    if (iCurlCode < 0) {
                        SWLOG_ERROR("%s: Peripheral upgrade failed with library error: %s (code: %d)\n",
                                   __FUNCTION__, rdkv_upgrade_strerror(iCurlCode), iCurlCode);
                        // Daemon continues running - just log error and continue
                        iRet = -1;
                        pDownloadedVers[previousDownloadedLen] = '\0';
                        szRunningLen = previousDownloadedLen;
                    } else if( iCurlCode == 0 && http_code == 200 )
                    {
                        snprintf( cTmpPrevVerBuf, sizeof(cTmpPrevVerBuf), "%s.tgz is successful", pFW );      // reuse buf
                        t2ValNotify( "xr_fwdnld_split", cTmpPrevVerBuf );
                    }
                    else
                    {
                        iRet = -1;
                        pDownloadedVers[previousDownloadedLen] = '\0';
                        szRunningLen = previousDownloadedLen;
                        SWLOG_ERROR( "%s: Peripheral download failed with curl return = %d, http_code = %d\n",
                                     __FUNCTION__, iCurlCode, http_code );
                    }
                }

                pFW = strtok_r( NULL, ",", &pSavedFW );
            }

            if( *pDownloadedVers )
            {
                if( (fp=fopen( DOWNLOADED_PERIPHERAL_VERSION, "a")) != NULL )
                {
                    if (pPrevDlVers != NULL && *pPrevDlVers) {
                        fputc(',', fp);
                    }
                    fprintf( fp, "%s", pDownloadedVers );
                    fclose( fp );
                }
                else
                {
                    SWLOG_ERROR( "%s: Unable to open %s for appending\n", __FUNCTION__, DOWNLOADED_PERIPHERAL_VERSION );
                }
                snprintf( cSourceURL, sizeof(cSourceURL), "%s:%s", device_info.difw_path, pDownloadedVers );    // reuse this buffer, no longer needed
                eventManager(  "PeripheralUpgradeEvent", cSourceURL );
            }
            free( pDownloadedVers );
        }
        free( pPeriphFW );
    }

    if( pPrevDlVers != NULL)
    {
        free( pPrevDlVers );
    }

    return iRet;
}


int checkTriggerUpgrade(XCONFRES *pResponse, const char *model, int upgrade_type)
{
    int http_code;
    int upgrade_status = -1;
    bool valid_pci_status = false;
    int pci_curl_code = -1;
    int pdri_curl_code = -1;
    int peripheral_curl_code = -1;
    char imageHTTPURL[URL_MAX_LEN1];
    char dwlpath_filename[DWNL_PATH_FILE_LEN1];
    FILE *fp = NULL;
    int optout = -1;
    int pathLength;

    imageHTTPURL[0] = 0;
    dwlpath_filename[0] = 0;
    if (model == NULL || pResponse == NULL) {
        SWLOG_ERROR("%s : Parameter is NULL\n", __FUNCTION__);
        return upgrade_status;
    }
    if ((pResponse->cloudFWFile[0] && !isFirmwareFilenameValid(pResponse->cloudFWFile)) ||
        (pResponse->cloudPDRIVersion[0] && !isFirmwareFilenameValid(pResponse->cloudPDRIVersion))) {
        SWLOG_ERROR("%s: rejected unsafe firmware filename\n", __FUNCTION__);
        return -1;
    }
    if (true == isUpgradeInProgress()) {
        SWLOG_ERROR("Exiting from DEVICE INITIATED HTTP CDL\nAnother upgrade is in progress\n");
        if (!(strncmp(device_info.maint_status, "true", 4))) {
            eventManager("MaintenanceMGR", MAINT_FWDOWNLOAD_ERROR);
        }
        uninitialize(INITIAL_VALIDATION_SUCCESS);
        exit(1);
    }
    if ((strstr(pResponse->cloudFWVersion, model)) == NULL) {
        SWLOG_INFO("cloudFWVersion is empty. Do Nothing\n");
        eventManager(FW_STATE_EVENT, FW_STATE_FAILED);
    }
    snprintf(immed_reboot_flag, sizeof(immed_reboot_flag), "%s", pResponse->cloudImmediateRebootFlag);
    delay_dwnl = atoi(pResponse->cloudDelayDownload);
    SWLOG_INFO("%s: reboot_flag =%s and delay_dwnl=%d\n", __FUNCTION__, immed_reboot_flag, delay_dwnl);
    valid_pci_status = checkForValidPCIUpgrade(trigger_type, cur_img_detail.cur_img_name, pResponse->cloudFWVersion, pResponse->cloudFWFile);//TODO: Trigger type should recived from script as a argument
    if (valid_pci_status == true) {
        SWLOG_INFO("checkForValidPCIUpgrade return true\n");
        if (0 == strncmp(device_info.maint_status, "true", 4)) {
            if ((strncmp(pResponse->cloudImmediateRebootFlag, "true", 4)) == 0) {
                isCriticalUpdate = true;
            }
            if (0 == strncmp(device_info.sw_optout, "true", 4)) {
                optout = getOPTOUTValue("/opt/maintenance_mgr_record.conf");
                if (optout == 1 && isCriticalUpdate != true) {
                    SWLOG_INFO("OptOut: IGNORE UPDATE is set.Exiting !!\n");
                    eventManager("MaintenanceMGR", MAINT_FWDOWNLOAD_ABORTED);
                    uninitialize(INITIAL_VALIDATION_SUCCESS);
                    exit(1);//TODO
                }else if((0 == optout) && (trigger_type != 4)) {
                    eventManager(FW_STATE_EVENT, FW_STATE_ONHOLD_FOR_OPTOUT);
                    SWLOG_INFO("OptOut: Event sent for on hold for OptOut\n");
                    eventManager("MaintenanceMGR" ,MAINT_FWDOWNLOAD_COMPLETE);
                    SWLOG_INFO("OptOut: Consent Required from User\n");
                    t2CountNotify("SYST_INFO_NoConsentFlash", 1);
                    uninitialize(INITIAL_VALIDATION_SUCCESS);
                    exit(1);//TODO
                }
	        }
    	}
        pathLength = snprintf(dwlpath_filename, sizeof(dwlpath_filename), "%s/%s",
                              device_info.difw_path, pResponse->cloudFWFile);
        if (pathLength < 0 || (size_t)pathLength >= DOWNLOAD_PATHNAME_CAPACITY) {
            SWLOG_ERROR("%s: PCI destination exceeds downloader pathname capacity\n", __FUNCTION__);
            return -1;
        }
        int urlLength = snprintf(imageHTTPURL, sizeof(imageHTTPURL), "%s/%s",
                                 pResponse->cloudFWLocation, pResponse->cloudFWFile);
        if (urlLength < 0 || (size_t)urlLength >= sizeof(imageHTTPURL)) {
            SWLOG_ERROR("%s: PCI download URL is too long\n", __FUNCTION__);
            return -1;
        }
        SWLOG_INFO("imageHTTPURL=%s\n", imageHTTPURL);
        fp = fopen(DWNL_URL_VALUE, "w");
        if (fp != NULL) {
            fprintf(fp, "%s\n", imageHTTPURL);
            fclose(fp);
        }
	SWLOG_INFO("DWNL path with img name=%s\n", dwlpath_filename);
	eraseFolderExceParamFile(device_info.difw_path, pResponse->cloudFWFile, pResponse->cloudPDRIVersion,device_info.model);
        // context structure for PCI rdkv_upgrade_request
        RdkUpgradeContext_t pci_context = {0};
        pci_context.upgrade_type = PCI_UPGRADE;
        pci_context.server_type = HTTP_SSR_DIRECT;
        pci_context.artifactLocationUrl = imageHTTPURL;
        pci_context.dwlloc = dwlpath_filename;
        pci_context.pPostFields = NULL;
        pci_context.immed_reboot_flag = immed_reboot_flag;
        pci_context.delay_dwnl = delay_dwnl;
        pci_context.lastrun = lastrun;
        pci_context.disableStatsUpdate = disableStatsUpdate;
        pci_context.device_info = &device_info;
        pci_context.force_exit = &force_exit;
        pci_context.trigger_type = trigger_type;
        pci_context.rfc_list = &rfc_list;

        pci_curl_code = rdkv_upgrade_request(&pci_context, &curl, &http_code);
        
        // Handle library-specific errors (negative values) - Daemon NEVER exits
        if (pci_curl_code < 0) {
            SWLOG_ERROR("%s: PCI upgrade failed with library error: %s (code: %d)\n",
                       __FUNCTION__, rdkv_upgrade_strerror(pci_curl_code), pci_curl_code);
            // Daemon continues running - error already logged
        }
    } else {
        SWLOG_INFO("checkForValidPCIUpgrade return false\n");
        pci_curl_code = 0;
    }
    if ((strstr(pResponse->cloudPDRIVersion, model)) && true == (isPDRIEnable())) {
        if ((0 == strncmp(pResponse->cloudImmediateRebootFlag, "true", 4)) && (true == valid_pci_status)) {
            SWLOG_INFO("cloudImmediateRebootFlag is true, PCI Upgrade is required. Skipping PDRI upgrade check ... \n");
            return 0;
        } else {
            SWLOG_INFO("cloudImmediateRebootFlag is %s. Starting PDRI upgrade check ... \n", pResponse->cloudImmediateRebootFlag);
            if ((strstr(pResponse->cloudPDRIVersion, ".bin")) == NULL) {
                optout = strnlen( pResponse->cloudPDRIVersion, sizeof(pResponse->cloudPDRIVersion) );   // reuse variable
                if ((size_t)optout + sizeof(".bin") > sizeof(pResponse->cloudPDRIVersion)) {
                    SWLOG_ERROR("%s: PDRI filename cannot fit .bin suffix\n", __FUNCTION__);
                    return -1;
                }
                snprintf( pResponse->cloudPDRIVersion + optout, sizeof(pResponse->cloudPDRIVersion) - optout, ".bin" ); // prevent buffer overflow
                SWLOG_INFO("Added .bin in pdri image=%s\n", pResponse->cloudPDRIVersion);
            }
            pathLength = snprintf(dwlpath_filename, sizeof(dwlpath_filename), "%s/%s", device_info.difw_path, pResponse->cloudPDRIVersion);
            if (pathLength < 0 || (size_t)pathLength >= DOWNLOAD_PATHNAME_CAPACITY) {
                SWLOG_ERROR("%s: PDRI destination exceeds downloader pathname capacity\n", __FUNCTION__);
                return -1;
            }
            int urlLength = snprintf(imageHTTPURL, sizeof(imageHTTPURL), "%s/%s",
                                     pResponse->cloudFWLocation, pResponse->cloudPDRIVersion);
            if (urlLength < 0 || (size_t)urlLength >= sizeof(imageHTTPURL)) {
                SWLOG_ERROR("%s: PDRI download URL is too long\n", __FUNCTION__);
                return -1;
            }
            SWLOG_INFO("pdri imageHTTPURL=%s\n", imageHTTPURL);
            SWLOG_INFO("pdri DWNL path with img name=%s\n", dwlpath_filename);
            if (true == valid_pci_status && pci_curl_code == 0) {
                SWLOG_INFO("Adding a sleep of 30secs to avoid the PCI PDRI race condition during flashing\n");
                sleep(30);
            }
            snprintf(disableStatsUpdate, sizeof(disableStatsUpdate), "%s","yes");

            //context structure for PDRI rdkv_upgrade_request
            RdkUpgradeContext_t pdri_context = {0};
            pdri_context.upgrade_type = PDRI_UPGRADE;
            pdri_context.server_type = HTTP_SSR_DIRECT;
            pdri_context.artifactLocationUrl = imageHTTPURL;
            pdri_context.dwlloc = dwlpath_filename;
            pdri_context.pPostFields = NULL;
            pdri_context.immed_reboot_flag = immed_reboot_flag;
            pdri_context.delay_dwnl = delay_dwnl;
            pdri_context.lastrun = lastrun;
            pdri_context.disableStatsUpdate = disableStatsUpdate;
            pdri_context.device_info = &device_info;
            pdri_context.force_exit = &force_exit;
            pdri_context.trigger_type = trigger_type;
            pdri_context.rfc_list = &rfc_list;

            pdri_curl_code = rdkv_upgrade_request(&pdri_context, &curl, &http_code);
            
            // Handle library-specific errors (negative values) - Daemon NEVER exits
            if (pdri_curl_code < 0) {
                SWLOG_ERROR("%s: PDRI upgrade failed with library error: %s (code: %d)\n",
                           __FUNCTION__, rdkv_upgrade_strerror(pdri_curl_code), pdri_curl_code);
                // Daemon continues running - error already logged
            }
            
            snprintf(disableStatsUpdate, sizeof(disableStatsUpdate), "%s","no");
            if (pdri_curl_code == 100) {
                pdri_curl_code = 0;
            }
        }
    } else {
        SWLOG_INFO("cloudPDRIfile is empty. Do Nothing\n");
        pdri_curl_code = 0;
    }
    if ((0 == (filePresentCheck("/etc/os-release"))) && (*pResponse->peripheralFirmwares != 0)) {
        if (!appendPeripheralListDelimiter(pResponse->peripheralFirmwares,
                                           sizeof(pResponse->peripheralFirmwares))) {
            SWLOG_ERROR("%s: peripheral firmware list has no room for delimiter; skipping\n", __FUNCTION__);
            peripheral_curl_code = -1;
        } else {
            SWLOG_INFO("Triggering Peripheral Download cloudFWLocation: %s\nperipheralFirmwares: %s\n",
                       pResponse->cloudFWLocation, pResponse->peripheralFirmwares);
            peripheral_curl_code = peripheral_firmware_dndl(pResponse->cloudFWLocation,
                                                             pResponse->peripheralFirmwares);
            SWLOG_INFO("After Trigger Peripheral Download status=%d\n", peripheral_curl_code);
        }
    } else {
        SWLOG_INFO("Skipping Peripheral Download\n");
    }
    if ((pci_curl_code == 0) && (pdri_curl_code == 0)) {
        upgrade_status = 0;
    }
    return upgrade_status;
}
/* function startFactoryProtectService - Use to start FactoryProtect service to change security stage
   @param : void

    @return: 0 on success, -1 otherwise
*/
int startFactoryProtectService(void)
{
    void *Curl_req = NULL;
    char token[256];
    char jsondata[256];
    int httpCode = 0;
    FileDwnl_t req_data;
    int curl_ret_code = -1;
    char header[64]  = "Content-Type: application/json";
    char token_header[300];
    char url[128] = "http://127.0.0.1:9998/Service/Controller/Activate/org.rdk.FactoryProtect.1";

    *token = 0;
    *jsondata = 0;
    RunCommand( eWpeFrameworkSecurityUtility, NULL, jsondata, sizeof(jsondata) );
    
    getJRPCTokenData(token, jsondata, sizeof(token));
    req_data.pHeaderData = header;
    req_data.pDlHeaderData = NULL;
    snprintf(token_header, sizeof(token_header), "Authorization: Bearer %s", token);
    req_data.pPostFields = NULL;
    req_data.pDlData = NULL;
    snprintf(req_data.url, sizeof(req_data.url), "%s", url);
    SWLOG_INFO("%s: url=%s\n", __FUNCTION__, req_data.url);
    SWLOG_INFO("%s: header=%s\n", __FUNCTION__, req_data.pHeaderData);
    Curl_req = doCurlInit();
    if (Curl_req != NULL) {
        curl_ret_code = doCurlPutRequest(Curl_req, &req_data, token_header, &httpCode );
        SWLOG_INFO("%s: curl ret code=%d and http code = %d\n", __FUNCTION__, curl_ret_code, httpCode);
        doStopDownload(Curl_req);
    }else {
        SWLOG_ERROR("%s: doCurlInit fail\n", __FUNCTION__);
    }
    return curl_ret_code;
}

/* function MakeXconfComms - makes the communication with the XCONF server
 
        Usage: int MakeXconfComms <XCONFRES *pResponse> <int server_type> <char *pMoreJsonIn>
 
            pResponse - pointer to a XCONFRES structure to receive the output responses.

            server_type - the kind of server to communicate with.
 
            pHttp_code - pointer to an integer that will contain the HTTP output code.
 
            RETURN - 0 on success, non-zero otherwise
 
            PITFALLS - input arguments are not checked for NULL. Call the function correctly!
*/
/*
static int MakeXconfComms( XCONFRES *pResponse, int server_type, int *pHttp_code )
{
    DownloadData DwnLoc;
    char *pJSONStr = NULL;      // contains the device data string to send to XCONF server
    char *pServURL = NULL;      // the server to do the XCONF comms
    size_t len = 0;
    int ret = -1;

    DwnLoc.pvOut = NULL;
    DwnLoc.datasize = 0;
    DwnLoc.memsize = 0;
    *pHttp_code = 0;
    if( allocDowndLoadDataMem( &DwnLoc, DEFAULT_DL_ALLOC ) == 0 )
    {
        if( (pJSONStr=(char*)malloc( JSON_STR_LEN )) != NULL )
        {
            if( (pServURL=(char*)malloc( URL_MAX_LEN )) != NULL )
            {
                len = GetServURL( pServURL, URL_MAX_LEN );
                SWLOG_INFO( "MakeXconfComms: server URL %s\n", pServURL );
                if( len )
                {
                    len = createJsonString( pJSONStr, JSON_STR_LEN );

                    //context structure for XCONF upgrade request
                    RdkUpgradeContext_t xconf_context = {0};
                    xconf_context.upgrade_type = XCONF_UPGRADE;
                    xconf_context.server_type = server_type;
                    xconf_context.artifactLocationUrl = pServURL;
                    xconf_context.dwlloc = &DwnLoc;
                    xconf_context.pPostFields = pJSONStr;
                    xconf_context.immed_reboot_flag = immed_reboot_flag;
                    xconf_context.delay_dwnl = delay_dwnl;
                    xconf_context.lastrun = lastrun;
                    xconf_context.disableStatsUpdate = disableStatsUpdate;
                    xconf_context.device_info = &device_info;
                    xconf_context.force_exit = &force_exit;
                    xconf_context.trigger_type = trigger_type;
                    xconf_context.rfc_list = &rfc_list;

                    ret = rdkv_upgrade_request(&xconf_context, &curl, pHttp_code);
                    
                    // Handle library-specific errors (negative values) - Daemon NEVER exits
                    if (ret < 0) {
                        SWLOG_ERROR("%s: XCONF upgrade failed with library error: %s (code: %d)\n",
                                   __FUNCTION__, rdkv_upgrade_strerror(ret), ret);
                        // Daemon continues running - ret is already < 0, will be handled by existing error logic
                    } else if( ret == 0 && *pHttp_code == 200 && DwnLoc.pvOut != NULL )
                    {
                        SWLOG_INFO( "MakeXconfComms: Calling getXconfRespData with input = %s\n", (char *)DwnLoc.pvOut );
                        ret = getXconfRespData( pResponse, (char *)DwnLoc.pvOut );
                        //Recovery completed event send for the success case
                        if( (filePresentCheck( RED_STATE_REBOOT ) == RDK_API_SUCCESS) ) {
                             SWLOG_INFO("%s : RED Recovery completed\n", __FUNCTION__);
                             eventManager(RED_STATE_EVENT, RED_RECOVERY_COMPLETED);
                             unlink(RED_STATE_REBOOT);
                        }
                    }
                }
                else
                {
                    SWLOG_ERROR( "MakeXconfComms: no valid server URL\n" );
                }
                free( pServURL );
            }
            else
            {
                SWLOG_ERROR("MakeXconfComms: Failed malloc for server URL of %d bytes\n", URL_MAX_LEN );
            }
            free( pJSONStr );
        }
        else
        {
            SWLOG_ERROR("MakeXconfComms: Failed malloc for json string of %d bytes\n", JSON_STR_LEN );
        }
        if( DwnLoc.pvOut != NULL )
        {
            free( DwnLoc.pvOut );
        }
    }
    return ret;
}
*/
/* function copyFile() - copy one file data to another file
        RETURN - 0 on success, -1 on fail
*/
int copyFile(const char *src, const char *target)
{
    int ret = -1;
    FILE *src_fp = NULL;
    FILE *target_fp = NULL;
    char tbuff[68] = {0};
    if (src != NULL && target != NULL) {
        src_fp = fopen(src, "r");
        if (src_fp != NULL) {
            target_fp = fopen(target, "w");
            if (target_fp != NULL) {
                while(fgets(tbuff, sizeof(tbuff), src_fp) != NULL) {
                    fputs(tbuff,target_fp);
                }
		ret = 0;
		fclose(target_fp);
            }else {
                SWLOG_ERROR("Target File open failed %s\n",target);
            }
            fclose(src_fp);
        }else {
            SWLOG_ERROR("Source File open failed %s\n",src);
	}
    }else {
	SWLOG_ERROR("Received Function parameter NULL\n");
    }
    return ret;
}

/* function getSignedImageExtension() - Get the image extension for signed images
       RETURN - pointer to extension string (e.g., ".bin")
*/
static const char *getSignedImageExtension(void)
{
    static char signed_ext[32] = {0};
    int ret = UTILS_FAIL;

    signed_ext[0] = '\0';
    ret = getDevicePropertyData("FW_FILE_EXT", signed_ext, sizeof(signed_ext));
    if (ret != UTILS_SUCCESS || signed_ext[0] == '\0') {
        snprintf(signed_ext, sizeof(signed_ext), ".bin");
        return signed_ext;
    }

    signed_ext[strcspn(signed_ext, "\r\n")] = '\0';
    return signed_ext;
}

/* function createSignedImageName() - Create the signed image file name
        @output: output - buffer to receive the generated file name
        @output_size: size of the output buffer
        @base_name: base name for the image file
        @extension: extension for the image file (optional)

        Generates a file name in the format "<base_name>-signed<extension>",
        where <extension> is determined by the FW_FILE_EXT property or defaults
        to ".bin". The file name is null-terminated.
*/
static void createSignedImageName(char *output, size_t output_size, const char *base_name, const char *extension)
{
    const char *signed_ext = extension;
    size_t suffix_len = strlen("-signed");
    size_t base_len = 0;
    size_t ext_len = 0;
    size_t available = 0;
    size_t max_ext_len = 0;
    size_t max_base_len = 0;

    if (output == NULL || output_size == 0 || base_name == NULL) {
        return;
    }

    if (signed_ext == NULL || signed_ext[0] == '\0') {
        signed_ext = getSignedImageExtension();
    }

    base_len = strlen(base_name);
    ext_len = strlen(signed_ext);
    available = output_size - 1;

    if (available == 0) {
        output[0] = '\0';
        return;
    }

    if (suffix_len >= available) {
        max_base_len = available;
        snprintf(output, output_size, "%.*s", (int)max_base_len, base_name);
        return;
    }

    max_ext_len = ext_len;
    if (suffix_len + ext_len + 1 > available) {
        max_ext_len = available - suffix_len - 1;
        if (max_ext_len > ext_len) {
            max_ext_len = ext_len;
        }
    }

    max_base_len = available - suffix_len - max_ext_len - 1;
    if (max_base_len > base_len) {
        max_base_len = base_len;
    }

    snprintf(output, output_size, "%.*s-signed%.*s\n", (int)max_base_len, base_name, (int)max_ext_len, signed_ext);
}


/* function prevCurUpdateInfo - makes the communication with the XCONF server
        Usage: int prevCurUpdateInfo
        RETURN - 0 on success, non-zero otherwise
*/
int prevCurUpdateInfo(void)
{
    char myFWVersion[64];
    char cdlFlashedFileName[128];
    char prevCdlFlashedFileName[128];
    char currentImage[128];
    int ret = -1;
    FILE *fp;

    GetFirmwareVersion( myFWVersion, sizeof(myFWVersion));
    if ((filePresentCheck(CDL_FLASHED_IMAGE)) == 0) {
	lastDwnlImg(cdlFlashedFileName, sizeof(cdlFlashedFileName));
	if (!(strstr(cdlFlashedFileName, myFWVersion))) {
	    SWLOG_INFO("Looks like previous upgrade failed but flashed image status is showing success\n");
	    if ((filePresentCheck(PREVIOUS_FLASHED_IMAGE)) == 0) {
	        prevFlashedFile(prevCdlFlashedFileName, sizeof(prevCdlFlashedFileName));
		if (strstr(prevCdlFlashedFileName, myFWVersion)) {
		    SWLOG_INFO("Updating /tmp/currently_running_image_name with previous successful flashed imagename\n");
		    copyFile(PREVIOUS_FLASHED_IMAGE, CURRENTLY_RUNNING_IMAGE);
		}
	    } else {
	        SWLOG_INFO("Previous flashed file name not found !!! \n");
		SWLOG_INFO("Updating currently_running_image_name with cdl_flashed_file_name ... \n");
	        copyFile(CDL_FLASHED_IMAGE, CURRENTLY_RUNNING_IMAGE);
	    }
	} else {
	    //Save succesfully flashed file name to identify the previous flashed image for next upgrades
	    copyFile(CDL_FLASHED_IMAGE, PREVIOUS_FLASHED_IMAGE);
	    copyFile(CDL_FLASHED_IMAGE, CURRENTLY_RUNNING_IMAGE);
	}
    }else {
        SWLOG_INFO("cdl_flashed_file_name file not found !!!\n");
	createSignedImageName(currentImage, sizeof(currentImage), myFWVersion, getSignedImageExtension());
	SWLOG_INFO("Updating currently_running_image_name:%s:with version.txt ...\n", currentImage);
	fp = fopen(PREVIOUS_FLASHED_IMAGE, "w");
	if (fp != NULL) {
	    fputs(currentImage, fp);
	    fclose(fp);
	}
	fp = fopen(CURRENTLY_RUNNING_IMAGE, "w");
	if (fp != NULL) {
	    fputs(currentImage, fp);
	    fclose(fp);
	}
    }
    ret = 0;
    return ret;
}
/* function initialValidation - 
 
   Usage: Use validation like either device is in AutoExcluded list.
          Checking either any other instances of same process is running or not.
	  Stroing process id inside /tmp/DIFD.pid file
Return: int: 0 : Success and 1: Failure and 2: Alreday Download is in progress
   */
 
int initialValidation(void)
{
    int status = INITIAL_VALIDATION_FAIL;
    bool already_running = false;
    char data[RFC_VALUE_BUF_SIZE];
    char buf[64];
    BUILDTYPE eBuildType;
    char curpid[16];
    unsigned int pid;
    int ret = -1;
    FILE *fp = NULL;

    GetBuildType( buf, sizeof(buf), &eBuildType );
    ret = read_RFCProperty("AutoExcluded", RFC_FW_AUTO_EXCLUDE, data, sizeof(data));
    if(ret == -1) {
        SWLOG_ERROR("read_RFCProperty() return failed Status %d\n", ret);
	status = INITIAL_VALIDATION_SUCCESS;
    }else {
        SWLOG_INFO("getRFCSettings() rfc AutoExcluded= %s\n", data);
	if ((0 == (strncmp(data, "true", 4))) && (eBuildType != ePROD)) {
            SWLOG_ERROR("Device excluded from firmware update. Exiting !!\n");
	}else {
            status = INITIAL_VALIDATION_SUCCESS;
	}
    }
    if (status == INITIAL_VALIDATION_SUCCESS) {
        already_running = CurrentRunningInst(DIFDPID);
	if (already_running == true) {
	    SWLOG_INFO("initialValidation(): Alreday one Instance is running\n");
            status = INITIAL_VALIDATION_DWNL_INPROGRESS;
	}else if((filePresentCheck("/tmp/fw_preparing_to_reboot")) == 0) {
            if (0 == (strncmp(device_info.maint_status, "true", 4))) {
                eventManager("MaintenanceMGR", MAINT_FWDOWNLOAD_COMPLETE);
            }
	    unlink("/tmp/fw_preparing_to_reboot");
	    status = INITIAL_VALIDATION_DWNL_COMPLETED;
	}else {
            fp = fopen(DIFDPID, "w");
	    if (fp != NULL) {
                pid = getpid();
		snprintf(curpid, sizeof(curpid),"%d\n", pid);
		SWLOG_INFO("current pid=%s:%u\n", curpid, pid);
                fputs(curpid, fp);
		fclose(fp);
	    }else {
		SWLOG_ERROR("unable to create file:/tmp/DIFD.pid\n");
	    }
	    prevCurUpdateInfo(); //This function is use for validate prevoius image update and based on this
            status = INITIAL_VALIDATION_SUCCESS;
	}
    }
    return status;
}

#ifndef GTEST_ENABLE

/**
 * @brief Main entry point for rdkvfwupgrader daemon.
 *
 * Initializes the daemon and runs state machine:
 * 1. STATE_INIT: Set up logging, signal handlers, D-Bus server, device info
 * 2. STATE_INIT_VALIDATION: Validate configuration and device state
 * 3. STATE_IDLE: Run GLib main loop to handle D-Bus requests
 *
 * The daemon remains in STATE_IDLE, responding to D-Bus method calls from
 * client applications for firmware update operations. Exits on shutdown signal
 * or fatal error.
 *
 * @param argc Argument count (unused)
 * @param argv Argument vector (unused)
 * @return Exit code (0=success, non-zero=error)
 */
int main(int argc, char *argv[]) {
    static XCONFRES response;
    int ret = -1;
    int ret_sig = -1;
    int i;
    int ret_curl_code = 1;
    struct sigaction rdkv_newaction;
    memset(&rdkv_newaction, '\0', sizeof(struct sigaction));
    int init_validate_status = INITIAL_VALIDATION_FAIL;

    rdkv_newaction.sa_sigaction = handle_signal;
    rdkv_newaction.sa_flags = SA_ONSTACK | SA_SIGINFO;
    
#ifdef USE_EXTENDED_LOGGER_INIT
    rdk_logger_ext_config_t config = {
        .pModuleName = "LOG.RDK.FWUPG",           /* Module name */
        .loglevel = RDK_LOG_INFO,                 /* Default log level */
        .output = RDKLOG_OUTPUT_CONSOLE,          /* Output to console (stdout/stderr) */
        .format = RDKLOG_FORMAT_WITH_TS,          /* Timestamped format */
        .pFilePolicy = NULL                       /* Not using file output, so NULL */
    };
    rdk_logger_ext_init(&config);
#else
    log_init();
#endif
    
    ret_sig = sigaction(SIGUSR1, &rdkv_newaction, NULL);
    if (ret_sig == -1) {
        SWLOG_ERROR( "SIGUSR1 handler install fail\n");
    }else {
        SWLOG_INFO( "SIGUSR1 handler install success\n");
    }
    *response.cloudFWFile = 0;
    *response.cloudFWLocation = 0;
    *response.ipv6cloudFWLocation = 0;
    *response.cloudFWVersion = 0;
    *response.cloudDelayDownload = 0;
    *response.cloudProto = 0;
    *response.cloudImmediateRebootFlag = 0;
    *response.peripheralFirmwares = 0;
    *response.dlCertBundle = 0;
    *response.dlAppBundle = 0;
    *response.cloudPDRIVersion = 0;
    SWLOG_INFO("Starting c method rdkvfwupgrader\n");
    t2CountNotify("SYST_INFO_C_CDL", 1);
    
    snprintf(disableStatsUpdate, sizeof(disableStatsUpdate), "%s","no");
    currentState = STATE_INIT;
    
    // Main state machine loop
    while (1) {
	    switch (currentState) {
		    case STATE_INIT:
			    SWLOG_INFO("In STATE_INIT\n");
			    
			    // Initialize D-Bus service and task tracking
                            init_task_system();
                            if (!setup_dbus_server()) {
                                    SWLOG_INFO("Failed to setup D-Bus server\n");
                                    cleanup_dbus();
                            }
                            SWLOG_INFO("Creating g_main_loop for dbus\n");
                            main_loop = g_main_loop_new(NULL, FALSE);
                            
			    ret = initialize();
			    if (1 != ret) {
				    SWLOG_ERROR( "initialize(): Fail:%d\n", ret);
				    log_exit();
				    exit(ret_curl_code);
			    }
			    if(argc < 3) {
				    SWLOG_ERROR( "Provide 2 arguments. Less than 2 arguments received\n");
				    SWLOG_ERROR("Retry Count (1) argument will not be parsed as we will use hardcoded fallback mechanism added \
						    triggerType=2 # Set the Image Upgrade trigger Type \
						    Usage: rdkvfwupgrader <failure retry count> <Image trigger Type> \
						    failure retry count: This value from DCM settings file, if not  \
						    Image trigger Type : Bootup(1)/scheduled(2)/tr69 or SNMP triggered upgrade(3)/App triggered upgrade(4)/(5) Delayed Download\n");
				    if (0 == (strncmp(device_info.maint_status, "true", 4))) {
					    eventManager("MaintenanceMGR", MAINT_FWDOWNLOAD_ERROR);
				    }
				    log_exit();
				    exit(ret_curl_code);
			    }
			    for( i = 0; i < argc; i++ ) {
				    SWLOG_INFO("[%d] = %s\n", i, argv[i]);
			    }


			    trigger_type = atoi(argv[2]);
			    if (trigger_type == 1) {
				    SWLOG_INFO("Image Upgrade During Bootup ..!\n");
			    }else if (trigger_type == 2) {
				    SWLOG_INFO("Scheduled Image Upgrade using cron ..!\n");
				    t2CountNotify("SYST_INFO_SWUpgrdChck", 1);
			    }else if(trigger_type == 3){
				    SWLOG_INFO("TR-69/SNMP triggered Image Upgrade ..!\n");
			    }else if(trigger_type == 4){
				    SWLOG_INFO("App triggered Image Upgrade ..!\n");
			    }else if(trigger_type == 5){
				    SWLOG_INFO("Delayed Trigger Image Upgrade ..!\n");
			    }else if(trigger_type == 6){
				    SWLOG_INFO("State Red Image Upgrade ..!\n");
			    }else{
				    SWLOG_INFO("Invalid trigger type Image Upgrade ..!\n");
				    if (0 == (strncmp(device_info.maint_status, "true", 4))) {
					    eventManager("MaintenanceMGR", MAINT_FWDOWNLOAD_ERROR);
				    }
				    log_exit();
				    exit(ret_curl_code);
			    }
			    SWLOG_ERROR( "initialize(): Success:%d ; Entering into STATE_INTI_VALIDATION\n", ret);
			    currentState = STATE_INIT_VALIDATION;
			    break;
		    case STATE_INIT_VALIDATION:
			    // Validate device configuration before entering operational state
			    init_validate_status = initialValidation();
			    SWLOG_INFO("init_validate_status = %d\n", init_validate_status);
			    if( init_validate_status == INITIAL_VALIDATION_SUCCESS)
			    {
				    SWLOG_INFO("Initial validation success.transiting into STATE_IDLE\n");
				    currentState = STATE_IDLE;
				    /*this is for check update and fwupgrade*/
				    /*
				       eventManager(FW_STATE_EVENT, FW_STATE_UNINITIALIZED);
				       if( isInStateRed() ) {
				       eventManager(RED_STATE_EVENT, RED_RECOVERY_STARTED);
				       }
				       eventManager(FW_STATE_EVENT, FW_STATE_REQUESTING);
				       ret_curl_code = MakeXconfComms( &response, server_type, &http_code );

				       SWLOG_INFO("XCONF Download completed with curl code:%d\n", ret_curl_code);
				       if( ret_curl_code == 0 && http_code == 200)
				       {
				       SWLOG_INFO("XCONF Download Success\n");
				       json_res = processJsonResponse(&response, cur_img_detail.cur_img_name, device_info.model, device_info.maint_status);
				       SWLOG_INFO("processJsonResponse returned %d\n", json_res);
				       if (0 == (strncmp(response.cloudProto, "tftp", 4))) {
				       proto = 0;
				       }
				       if ((proto == 1) && (json_res == 0)) {
				       ret_curl_code = checkTriggerUpgrade(&response, device_info.model, LEGACY_ALL_UPGRADE);

				       char *msg = printCurlError(ret_curl_code);
				       if (msg != NULL) {
				       SWLOG_INFO("curl return code =%d and error message=%s\n", ret_curl_code, msg);
				       t2CountNotify("CurlRet_split", ret_curl_code);
				       }
				       SWLOG_INFO("rdkvfwupgrader daemon exit curl code: %d\n", ret_curl_code);
				       } else if (proto == 0) {    // tftp = 0
				       SWLOG_INFO("tftp protocol support not present.\n");
				       }
				       else {
				       SWLOG_INFO("Invalid JSON Response.\n");
				       }
				       }else {
				       SWLOG_INFO("XCONF Download Fail\n");
				       }
				       */
			    }
			     else if(init_validate_status == INITIAL_VALIDATION_DWNL_COMPLETED){
				    /**
				     * A previous firmware download+flash already completed
				     * (/tmp/fw_preparing_to_reboot was present).
				     * The file has been cleaned up by initialValidation().
				     * initialValidation() is also responsible for emitting
				     * the MAINT_FWDOWNLOAD_COMPLETE event for this case.
				     * In daemon mode, we transition to IDLE and wait for
				     * the pending reboot or the next D-Bus request.
				     */
				    SWLOG_INFO("Software Update already completed (pending reboot). "
						    "Transitioning to IDLE.\n");
				    currentState = STATE_IDLE;
			    }
			    else if(init_validate_status == INITIAL_VALIDATION_DWNL_INPROGRESS){
				    /**
				     * Another instance is currently downloading firmware.
				     * In the daemon model, transition to IDLE and wait.
				     * The in-progress download will complete independently.
				     */
				    SWLOG_INFO("Firmware download already in progress by another process. "
						    "Transitioning to IDLE.\n");
				    if (0 == (strncmp(device_info.maint_status, "true", 4))) {
					    eventManager("MaintenanceMGR", MAINT_FWDOWNLOAD_INPROGRESS);
				    }
				    currentState = STATE_IDLE;
			    }
			    else{
				     /* INITIAL_VALIDATION_FAIL or unknown status */
				    SWLOG_ERROR("Initial validation failed (status=%d)\n", init_validate_status);
				    goto cleanup_and_exit;
			    }
				break;
		    case STATE_IDLE:
				/**
				 * Main operational state - D-Bus event loop.
				 * 
				 * The daemon remains here indefinitely, waiting for client requests:
				 * - RegisterProcess: Client registration
				 * - CheckForUpdate: Firmware update check
				 * - DownloadFirmware: Firmware download (future)
				 * - UpdateFirmware: Firmware flash (future)
				 * - UnregisterProcess: Client cleanup
				 * 
				 * g_main_loop_run() blocks here until:
				 * - Shutdown signal received (SIGTERM, SIGUSR1)
				 * - Fatal error occurs
				 * 
				 * All D-Bus requests are handled asynchronously by GTask workers,
				 * so the main loop remains responsive even during long operations
				 * like XConf queries or firmware downloads.
				 */
				SWLOG_INFO("\n [STATE_IDLE] rdkvfwupgrader Waiting for D-Bus requests...\n\n");
				SWLOG_INFO("=======================================================\n");
				SWLOG_INFO("D-Bus Service: %s\n", BUS_NAME);
				SWLOG_INFO("Object Path: %s\n", OBJECT_PATH);
				if (active_tasks != NULL) {
					SWLOG_INFO("Active Tasks: %d\n", g_hash_table_size(active_tasks));
				}
				else {
					SWLOG_INFO("Active Tasks:0\n");
				}
				SWLOG_INFO("=======================================================\n");

				g_main_loop_run(main_loop);

				SWLOG_INFO("Main loop exited - rdkvfwupgrader shutting down\n");
				goto cleanup_and_exit;
				break;
		    default:
				SWLOG_INFO("Unknown state: %d\n",currentState);
				currentState = STATE_IDLE;
				goto cleanup_and_exit;
	    }
    }
    
cleanup_and_exit:
    // Orderly shutdown: cleanup D-Bus resources, uninitialize subsystems
    cleanup_dbus();
    uninitialize(init_validate_status);
    log_exit();
    exit(ret_curl_code);
    return 0;
}

#endif
