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

#include "json_process.h"
#include "rdkv_cdl.h"
#include "rdkv_cdl_log_wrapper.h"
#include "download_status_helper.h"
#include "device_status_helper.h"
#include "iarmInterface.h"
#include "rfcinterface.h"
#ifndef GTEST_ENABLE
#include "rdk_fwdl_utils.h"
#include "system_utils.h"
#include "common_device_api.h"
#endif
#include "json_parse.h"
#include "deviceutils.h"
#include "device_api.h"

#ifndef HANDLER_TEST_ONLY
/*
 * Append one key/value pair to the URL-encoded XConf request.
 *
 * The request is built incrementally, so this helper receives the output
 * capacity and current length.  It checks snprintf's complete-write result
 * before advancing the length, preventing truncated requests and out-of-bounds
 * writes when a field or the aggregate request does not fit.
 */
static bool appendXconfField(char *output, size_t capacity, size_t *length,
                             const char *key, const char *value)
{
    int written;
    int required;
    size_t remaining;
    size_t current_length;

    if (output == NULL || length == NULL || key == NULL || value == NULL) {
        SWLOG_ERROR("createJsonString: cannot append field: output, length, key, or value is NULL\n");
        return false;
    }

    current_length = *length;
    required = snprintf(NULL, 0, "%s%s=%s", current_length ? "&" : "", key, value);
    if (required < 0) {
        SWLOG_ERROR("createJsonString: cannot measure field=%s formatting failed\n", key);
        return false;
    }

    if (current_length >= capacity) {
        SWLOG_ERROR("createJsonString: reject field=%s request_len=%zu value_len=%zu "
                    "field_bytes=%zu required_bytes=%zu remaining_bytes=0 capacity=%zu\n",
                    key, current_length, strlen(value), (size_t)required,
                    (size_t)required + 1, capacity);
        return false;
    }
    remaining = capacity - current_length;
    SWLOG_INFO("createJsonString: field=%s request_len=%zu value_len=%zu "
               "field_bytes=%d required_bytes=%zu remaining_bytes=%zu capacity=%zu\n",
               key, current_length, strlen(value), required, (size_t)required + 1,
               remaining, capacity);
    if ((size_t)required >= remaining) {
        SWLOG_ERROR("createJsonString: reject field=%s request_len=%zu value_len=%zu "
                    "field_bytes=%d required_bytes=%zu remaining_bytes=%zu capacity=%zu\n",
                    key, current_length, strlen(value), required,
                    (size_t)required + 1, remaining, capacity);
        return false;
    }
    written = snprintf(output + current_length, remaining, "%s%s=%s",
                       current_length ? "&" : "", key, value);
    if (written < 0 || written != required) {
        SWLOG_ERROR("createJsonString: append field=%s formatting failed after sizing "
                    "request_len=%zu required_bytes=%zu remaining_bytes=%zu capacity=%zu\n",
                    key, current_length, (size_t)required + 1, remaining, capacity);
        return false;
    }
    *length = current_length + (size_t)written;
    SWLOG_INFO("createJsonString: appended field=%s request_len=%zu\n", key, *length);
    return true;
}

size_t createJsonString( char *pPostFieldOut, size_t szPostFieldOut )
{
    size_t len, totlen = 0;
    int ret = -1;
    char tmpbuf[400] = {0};
    char cpuarch[16];
    char devicename[32];

    if (pPostFieldOut == NULL || szPostFieldOut == 0) {
        return XCONF_REQUEST_BUILD_FAILED;
    }
    pPostFieldOut[0] = '\0';
    cpuarch[0] = 0;
    devicename[0] = 0;
    ret = getDevicePropertyData("CPU_ARCH", cpuarch, sizeof(cpuarch));
    if (ret == UTILS_SUCCESS) {
         SWLOG_INFO("cpu_arch = %s\n", cpuarch);
    } else {
         SWLOG_ERROR("%s: getDevicePropertyData() for cpu arch fail\n", __FUNCTION__);
    }
    ret = getDevicePropertyData("DEVICE_NAME", devicename, sizeof(devicename));
    if (ret == UTILS_SUCCESS) {
         SWLOG_INFO("DEVICE_NAME = %s\n", devicename);
    } else {
         SWLOG_ERROR("%s: getDevicePropertyData() device name fail\n", __FUNCTION__);
    }

    len = GetEstbMac( tmpbuf, sizeof(tmpbuf) );
    if (len && !appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "eStbMac", tmpbuf)) {
        goto build_failed;
    }
    len = GetFirmwareVersion( tmpbuf, sizeof(tmpbuf) );
    if (len && !appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "firmwareVersion", tmpbuf)) {
        goto build_failed;
    }
    len = GetAdditionalFwVerInfo( tmpbuf, sizeof(tmpbuf) );
    if (len && !appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "additionalFwVerInfo", tmpbuf)) {
        goto build_failed;
    }
    len = GetBuildType( tmpbuf, sizeof(tmpbuf), NULL );
    if (len && !appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "env", tmpbuf)) {
        goto build_failed;
    }
#if defined(IARM_ENABLED)
    SWLOG_INFO("Calling GetModelNameUsingMFR function\n");
    len = GetModelNameUsingMFR(tmpbuf, sizeof(tmpbuf));
    if (!len)
    {
        SWLOG_ERROR("GetModelNameUsingMFR failed, falling back to GetModelNum\n");
        len = GetModelNum(tmpbuf, sizeof(tmpbuf));
    }
#else
    SWLOG_INFO("Calling GetModelNum function\n");
    len = GetModelNum(tmpbuf, sizeof(tmpbuf));
#endif
    if (len && !appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "model", tmpbuf)) {
        goto build_failed;
    }
    len = GetMFRName( tmpbuf, sizeof(tmpbuf) ); 
    if (len && !appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "manufacturer", tmpbuf)) {
        goto build_failed;
    }
    len = GetPartnerId( tmpbuf, sizeof(tmpbuf) );
    if( len )
    {
        if (!appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "partnerId", tmpbuf) ||
            !appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "activationInProgress", "false")) {
            goto build_failed;
        }
    }
    else    // there's no partner ID (kind of impossible since there's a default
    {
        if (!appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "activationInProgress", "true")) {
            goto build_failed;
        }
    }
    len = GetOsClass( tmpbuf, sizeof(tmpbuf) );
    if (len && !appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "osClass", tmpbuf)) {
        goto build_failed;
    }
    len = GetAccountID( tmpbuf, sizeof(tmpbuf) );
    if (len && !appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "accountId", tmpbuf)) {
        goto build_failed;
    }
    len = GetExperience( tmpbuf, sizeof(tmpbuf) );
    if (len && !appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "experience", tmpbuf)) {
        goto build_failed;
    }
    len = GetMigrationReady( tmpbuf, sizeof(tmpbuf) );
    if (len && !appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "migrationReady", tmpbuf)) {
        goto build_failed;
    }
    len = GetSerialNum( tmpbuf, sizeof(tmpbuf) );
    if (len && !appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "serial", tmpbuf)) {
        goto build_failed;
    }
    len = GetUTCTime( tmpbuf, sizeof(tmpbuf) );
    if (len && !appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "localtime", tmpbuf)) {
        goto build_failed;
    }
    tmpbuf[0] = '\0';
    len = GetInstalledBundles( tmpbuf, sizeof(tmpbuf), "dlCertBundle" );
    if (!appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "dlCertBundle", tmpbuf)) {
        goto build_failed;
    }
    tmpbuf[0] = '\0';
    len = GetInstalledBundles( tmpbuf, sizeof(tmpbuf), "dlAppBundle" );
    if (!appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "dlAppBundle", tmpbuf)) {
        goto build_failed;
    }
    tmpbuf[0] = '\0';
    len = GetRdmManifestVersion( tmpbuf, sizeof(tmpbuf) );
    if (!appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "rdmCatalogueVersion", tmpbuf)) {
        goto build_failed;
    }
    //TODO: WAREHOUSE_ENV="$RAMDISK_PATH/warehouse_mode_active" this is not present then call
    len = GetTimezone( tmpbuf, cpuarch, sizeof(tmpbuf) );
    if (len && !appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "timezone", tmpbuf)) {
        goto build_failed;
    }
    waitForNtp(); // Waiting for ntp server to start
    len = GetCapabilities( tmpbuf, sizeof(tmpbuf) );
    if (len && !appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "capabilities", tmpbuf)) {
        goto build_failed;
    }
    if( isInStateRed() ) {
        if (!appendXconfField(pPostFieldOut, szPostFieldOut, &totlen, "recovery", "true")) {
            goto build_failed;
        }
    }
    SWLOG_INFO( "createJsonString: totlen = %zu\n%s\n", totlen, pPostFieldOut );
    return totlen;

build_failed:
    pPostFieldOut[0] = '\0';
    SWLOG_ERROR("createJsonString: request rejected at accumulated_length=%zu capacity=%zu; "
                "output cleared and no request will be sent\n", totlen, szPostFieldOut);
    return XCONF_REQUEST_BUILD_FAILED;
}
#endif

int getXconfRespData( XCONFRES *pResponse, char *pJsonStr )
{
    JSON *pJson = NULL;
    int ret = -1;
    size_t urlLength;
    size_t filenameLength;
    if( pResponse != NULL )
    {
        pJson = ParseJsonStr( pJsonStr );
        if( pJson != NULL )
        {
            GetJsonVal(pJson, "firmwareDownloadProtocol", pResponse->cloudProto,
                       sizeof(pResponse->cloudProto));
            filenameLength = GetJsonVal(pJson, "firmwareFilename", pResponse->cloudFWFile,
                                        sizeof(pResponse->cloudFWFile));
            if (filenameLength >= sizeof(pResponse->cloudFWFile)) {
                SWLOG_ERROR("getXconfRespData: firmwareFilename exceeds response field capacity\n");
                FreeJson(pJson);
                return -1;
            }
            GetJsonVal(pJson, "firmwareLocation", pResponse->cloudFWLocation,
                       sizeof(pResponse->cloudFWLocation));
            GetJsonVal(pJson, "firmwareVersion", pResponse->cloudFWVersion,
                       sizeof(pResponse->cloudFWVersion));
            GetJsonVal(pJson, "rebootImmediately", pResponse->cloudImmediateRebootFlag,
                       sizeof(pResponse->cloudImmediateRebootFlag));
            filenameLength = GetJsonVal(pJson, "additionalFwVerInfo", pResponse->cloudPDRIVersion,
                                        sizeof(pResponse->cloudPDRIVersion));
            if (filenameLength >= sizeof(pResponse->cloudPDRIVersion)) {
                SWLOG_ERROR("getXconfRespData: additionalFwVerInfo exceeds response field capacity\n");
                FreeJson(pJson);
                return -1;
            }
            GetJsonVal(pJson, "delayDownload", pResponse->cloudDelayDownload,
                       sizeof(pResponse->cloudDelayDownload));

            if (isDirectCDNEnabled()) {
                /* Direct CDN mode: parse per-artifact URLs */
                //TODO : Check the cases where we have multiple firmware images for the same model
                urlLength = GetJsonVal( pJson, "firmware_URL", pResponse->firmwareUrl, sizeof(pResponse->firmwareUrl) );
                if (urlLength >= sizeof(pResponse->firmwareUrl)) {
                    SWLOG_ERROR("getXconfRespData: firmware_URL exceeds response field capacity\n");
                    FreeJson( pJson );
                    return -1;
                }
                urlLength = GetJsonVal( pJson, "additionalFwVerInfo_URL", pResponse->pdriUrl, sizeof(pResponse->pdriUrl) );
                if (urlLength >= sizeof(pResponse->pdriUrl)) {
                    SWLOG_ERROR("getXconfRespData: additionalFwVerInfo_URL exceeds response field capacity\n");
                    FreeJson( pJson );
                    return -1;
                }

                /* XConf names the Direct CDN peripheral field from the product ID. */
                char peripheral_product[128] = {0};
                char peripheral_product_url[134] = {0};
                int peri_ret = getPeripheralProduct(peripheral_product, sizeof(peripheral_product));
                if (peri_ret != -1 && peripheral_product[0] != '\0') {
                    snprintf(peripheral_product_url, sizeof(peripheral_product_url), "%s_URL", peripheral_product);
                    filenameLength = GetJsonVal(pJson, peripheral_product, pResponse->peripheralFirmwares,
                                                sizeof(pResponse->peripheralFirmwares));
                    if (filenameLength >= sizeof(pResponse->peripheralFirmwares)) {
                        SWLOG_ERROR("getXconfRespData: Direct CDN peripheral filename exceeds response field capacity\n");
                        FreeJson(pJson);
                        return -1;
                    }
                    SWLOG_INFO("remctrl with buf %s= %s\n", peripheral_product, pResponse->peripheralFirmwares);
                    urlLength = GetJsonVal( pJson, peripheral_product_url, pResponse->remCtrlUrl, sizeof(pResponse->remCtrlUrl) );
                    if (urlLength >= sizeof(pResponse->remCtrlUrl)) {
                        SWLOG_ERROR("getXconfRespData: peripheral URL exceeds response field capacity\n");
                        FreeJson( pJson );
                        return -1;
                    }
                    SWLOG_INFO("remctrl with buf url %s= %s\n", peripheral_product_url, pResponse->remCtrlUrl);
                }
            } else {
                /* Legacy mode combines all remCtrl values into one bounded field. */
                filenameLength = GetJsonValContaining(pJson, "remCtrl", pResponse->peripheralFirmwares,
                                                      sizeof(pResponse->peripheralFirmwares));
                /* The legacy caller appends a comma, so reserve that byte plus NUL here. */
                if (filenameLength >= sizeof(pResponse->peripheralFirmwares) - 1) {
                    SWLOG_ERROR("getXconfRespData: peripheral firmware list leaves no room for delimiter\n");
                    FreeJson(pJson);
                    return -1;
                }
            }

            t2ValNotify("SYST_INFO_PRXR_Ver_split", pResponse->peripheralFirmwares);
            GetJsonVal( pJson, "dlCertBundle", pResponse->dlCertBundle, sizeof(pResponse->dlCertBundle) );
            GetJsonVal( pJson, "dlAppBundle", pResponse->dlAppBundle, sizeof(pResponse->dlAppBundle) );
            strncmp(pResponse->dlCertBundle, "lxyupdate-bundle:", 17)?1:t2ValNotify("lxybundleversion_split", pResponse->dlCertBundle + 17);
            GetJsonVal( pJson, "rdmCatalogueVersion", pResponse->rdmCatalogueVersion, sizeof(pResponse->rdmCatalogueVersion) );
            GetJsonVal( pJson, "ipv6FirmwareLocation", pResponse->ipv6cloudFWLocation, sizeof(pResponse->ipv6cloudFWLocation) );

            FreeJson( pJson );
            ret = 0;
        }
    }
    else
    {
        SWLOG_INFO("getXconfRespData: input parameter is NULL\n");
    }
    return ret;
}

bool validateImage(const char *image_name, const char *model)
{
    bool status = false;
    if (!isFirmwareFilenameValid(image_name) || model == NULL) {
        SWLOG_INFO("%s: parameter is NULL\n", __FUNCTION__);
        return status;
    }
    if ((strstr(image_name, model)) != NULL) {
        status = true;
    }
    return status;
}

/* Description: Use For processing data received from xconf
 * @param: response : Pointer to xconf response data
 * @param: myfwversion : Running firmware version
 * @param: model : Device model
 * @param: maint : maintenance manager enable or disable
 * @return int:
 * */
int processJsonResponse(XCONFRES *response, const char *myfwversion, const char *model, const char *maint)
{
    bool valid_img = false;
    bool valid_pdri_img = true;
    bool ret_status = false;
    char last_dwnl_img[64];
    char current_img[64];
    FILE *fp = NULL;
    int ret = -1;
    BUILDTYPE eBuildType;
    char buf[64];
    bool is_dev_build = false;

    last_dwnl_img[0] = 0;
    current_img[0] = 0;

    if( response != NULL && myfwversion != NULL && model != NULL )
    {
        /* Reject both PCI and PDRI names before URL/catalogue files, bundle
         * processing, telemetry or any later upgrade side effect is reached. */
        if (!isFirmwareFilenameValid(response->cloudFWFile) ||
            (response->cloudPDRIVersion[0] != '\0' &&
             !isFirmwareFilenameValid(response->cloudPDRIVersion))) {
            SWLOG_ERROR("processJsonResponse: rejected unsafe firmware filename\n");
            return -1;
        }
        makeHttpHttps( response->cloudFWLocation, sizeof(response->cloudFWLocation) );
        makeHttpHttps( response->ipv6cloudFWLocation, sizeof(response->ipv6cloudFWLocation) );
        //check_pdri = isPDRIEnable(); 
        SWLOG_INFO("cloudFWFile: %s\n", response->cloudFWFile);
        SWLOG_INFO("cloudFWLocation: %s\n", response->cloudFWLocation);
        SWLOG_INFO("ipv6cloudFWLocation: %s\n", response->ipv6cloudFWLocation);
        SWLOG_INFO("cloudFWVersion: %s\n", response->cloudFWVersion);
        SWLOG_INFO("cloudDelayDownload: %s\n", response->cloudDelayDownload);
        SWLOG_INFO("cloudProto: %s\n", response->cloudProto);
        SWLOG_INFO("cloudImmediateRebootFlag: %s\n", response->cloudImmediateRebootFlag);
        SWLOG_INFO("peripheralFirmwares: %s\n", response->peripheralFirmwares);
        SWLOG_INFO("dlCertBundle: %s\n", response->dlCertBundle);
        SWLOG_INFO("dlAppBundle: %s\n", response->dlAppBundle);
        SWLOG_INFO("cloudPDRIVersion: %s\n", response->cloudPDRIVersion);
        SWLOG_INFO("rdmCatalogueVersion: %s\n", response->rdmCatalogueVersion);

        fp = fopen("/tmp/.xconfssrdownloadurl", "w");
        if (fp != NULL) {
            fprintf(fp, "%s\n", response->cloudFWLocation);
            fclose(fp);
        }

        if( *response->rdmCatalogueVersion && 
            (fp=fopen( "/tmp/.xconfRdmCatalogueVersion", "w" )) != NULL )
        {
            SWLOG_INFO(  "Updating RDM Catalogue version %s from XCONF in /tmp/.xconfRdmCatalogueVersion file\n", response->rdmCatalogueVersion );
            fprintf( fp, "%s\n", response->rdmCatalogueVersion );
            fclose( fp );
        }

        if (GetBuildType(buf, sizeof(buf), &eBuildType) > 0 &&
                    (eBuildType != ePROD) && (eBuildType != eUNKNOWN)) {
            is_dev_build = true;
        }

	FILE *bundleFp = NULL;
        if (is_dev_build) {
            bundleFp = fopen("/opt/rdm-versioned-packages.conf", "r");
        }

        if (response->dlCertBundle[0] != '\0' || response->dlAppBundle[0] != '\0' || bundleFp != NULL) {
            SWLOG_INFO("Calling rdm Versioned_app download to process bundle update\n");
	    
	    char dlBundle[1024] = {0};
            size_t available = sizeof(dlBundle);

            if (response->dlCertBundle[0] != '\0') {
                int retval = snprintf(dlBundle, available, "dlCertBundle=%s", response->dlCertBundle);
                if (retval < 0 || retval >= available) {
                    if (bundleFp != NULL) {
                        fclose(bundleFp);
                        bundleFp = NULL;
                    }
                    SWLOG_ERROR("dlCertBundle string too long, truncation occurred\n");
                    return ret;
                }
            }

            if (response->dlAppBundle[0] != '\0') {
                size_t current_len = strlen(dlBundle);
                available = sizeof(dlBundle) - current_len;

                int retval;
                if (dlBundle[0] != '\0') {
                    retval = snprintf(dlBundle + current_len, available, "|dlAppBundle=%s", response->dlAppBundle);
                } else {
                    retval = snprintf(dlBundle + current_len, available, "dlAppBundle=%s", response->dlAppBundle);
                }

                if (retval < 0 || retval >= available) {
                    if (bundleFp != NULL) {
                        fclose(bundleFp);
                        bundleFp = NULL;
                    }
                    SWLOG_ERROR("dlAppBundle string too long, truncation occurred\n");
                    return ret;
                }
            }

            if (bundleFp != NULL) {
                char tempbuffer[1024];
                tempbuffer[0] = 0;
                if (fgets(tempbuffer, sizeof(tempbuffer), bundleFp) != NULL) {
                    size_t len = strlen(tempbuffer);

                    // Detect truncation: full buffer with no trailing \n is truncated only if not EOF
                    if (len == sizeof(tempbuffer) - 1 && tempbuffer[len - 1] != '\n' && !feof(bundleFp)) {
                        SWLOG_ERROR("dlBundle override rejected: line truncated (exceeds %zu bytes)\n", sizeof(tempbuffer) - 1);
                    } else {
                        // Trim trailing \r\n
                        while (len > 0 && (tempbuffer[len - 1] == '\n' || tempbuffer[len - 1] == '\r')) {
                            tempbuffer[--len] = '\0';
                        }

                        if (len > 0) {
                            if (strpbrk(tempbuffer, "\"\\`$") != NULL) {
                                SWLOG_ERROR("dlBundle override rejected: contains unsafe character(s) [\"\\`$]\n");
                            } else {
                                if (response->dlCertBundle[0] == '\0' && response->dlAppBundle[0] == '\0') {
                                    SWLOG_INFO("Non-prod build: XCONF bundle values empty, using /opt/rdm-versioned-packages.conf\n");
                                } else {
                                    SWLOG_INFO("Non-prod build: overriding XCONF bundle values using /opt/rdm-versioned-packages.conf\n");
                                }
                                strncpy(dlBundle, tempbuffer, sizeof(dlBundle) - 1);
                                dlBundle[sizeof(dlBundle) - 1] = '\0';
                                SWLOG_INFO("Non-prod build: overriding dlBundle with /opt/rdm-versioned-packages.conf: %s\n", dlBundle);
                            }
                        } else {
                            SWLOG_ERROR("dlBundle override rejected: empty after trimming\n");
                        }
                    }
                }
                fclose(bundleFp);
            }

	    if ((access("/usr/bin/rdm", F_OK) == 0) && (strlen(dlBundle) > 0)) {
    	        // file exists
		SWLOG_INFO("RDM binary is present\n");
		v_secure_system("rdm -v \"%s\" >> /opt/logs/rdm_status.log 2>&1", dlBundle);
		SWLOG_INFO("RDM Versioned app Download started and completed\n");
	    } else {
                // file doesn't exist
		SWLOG_INFO(" File Not Present .. Download Failed \n");
            }
        }
        valid_img = validateImage(response->cloudFWFile, model);
	if ((*(response->cloudPDRIVersion)) != 0) {
	    SWLOG_INFO("Validate PDRI image with device model number\n");
            valid_pdri_img = validateImage(response->cloudPDRIVersion, model);
            if (valid_pdri_img && (strstr(response->cloudPDRIVersion, "_PDRI_")) == NULL) {
                SWLOG_INFO("Invalid PDRI image: missing _PDRI_ substring\n");
                valid_pdri_img = false;
            }
	}
        if ((false == valid_img) || (false == valid_pdri_img)) {
            SWLOG_INFO("Image configured is not of model %s.. Skipping the upgrade\nExiting from Image Upgrade process..!\n", model);
            eventManager(FW_STATE_EVENT, FW_STATE_FAILED);
            if (0 == (strncmp(maint, "true", 4))) {
                eventManager ("MaintenanceMGR", MAINT_FWDOWNLOAD_ERROR);
            }
            unlink(HTTP_CODE_FILE);
            ret = 1;
        } else {
            ret = 0;
        }
        ret_status = lastDwnlImg(last_dwnl_img, sizeof(last_dwnl_img));
	SWLOG_INFO("last_dwnl_status=%i\n", ret_status);
        ret_status = currentImg(current_img, sizeof(current_img));
	SWLOG_INFO("current_img_status=%i\n", ret_status);
        SWLOG_INFO("myFWVersion = %s\n", myfwversion);
        SWLOG_INFO("myFWFile = %s\n", current_img);
        SWLOG_INFO("lastDnldFile = %s\n", last_dwnl_img);
        SWLOG_INFO("cloudFWVersion = %s\n", response->cloudFWVersion);
        SWLOG_INFO("cloudFWFile = %s\n", response->cloudFWFile);
    }
    else
    {
        SWLOG_ERROR("%s ERROR: One or more input parameters are NULL\n", __FUNCTION__);
    }
    return ret;
}
