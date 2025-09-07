#include "cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "esp_log.h"
#include "../../../main/main.h"
#include "../components/MQTT_lib/Operations/ValidateMessage.h"
#include "../components/CAN_lib/CAN.h"
#include "../components/MQTT_lib/Operations/FormMessage.h"
#include "../components/MQTT_lib/MQTT/MQTT.h"
#include <ctype.h>

updateParamsStruct localUpdateParams = {0};
#define UPDATE_IF_CHANGED(field, new_val, flag_field, flag_name) \
    if ((field) != (new_val)) { \
        field = (new_val);  \
        localUpdateParams.source = SRC_MQTT;\
        if (updateParams.configurationParam.flag_field == 0) { \
            localUpdateParams.configurationParam.flag_field = 1; \
            ESP_LOGI(MQTT_TAG, "FLAG CHANGED: " flag_name); \
            localUpdateParams.count++;\
        } \
        ESP_LOGI(MQTT_TAG, #field " updated to %d", (int)(new_val)); \
    }

 #define UPDATE_IF_FLOAT_CHANGED(field, new_val, flag_field, flag_name) \
    if (fabs((field) - (new_val)) > 0.001f) { \
        field = (new_val); \
           localUpdateParams.source = SRC_MQTT;\
        if (updateParams.configurationParam.flag_field == 0) { \
            localUpdateParams.configurationParam.flag_field = 1; \
            ESP_LOGI(MQTT_TAG, "FLAG CHANGED: " flag_name); \
            localUpdateParams.count++; \
        } \
        ESP_LOGI(MQTT_TAG, #field " updated to %f", (float)(new_val)); \
    }


EnergyData localEnergy = {0.0f, 0.0f, 0.0f, 0, 0, 0}; // Local energy data for change configuration

// Validate ISO 8601 UTC timestamp
static bool is_valid_timestamp(const char *timestamp) {
    if (strlen(timestamp) < 20 || timestamp[10] != 'T' || timestamp[19] != 'Z') {
        return false;
    }
    for (int i = 0; i < 19; i++) {
        if (i == 4 || i == 7) {
            if (timestamp[i] != '-') return false;
        } else if (i == 10) {
            if (timestamp[i] != 'T') return false;
        } else if (i == 13 || i == 16) {
            if (timestamp[i] != ':') return false;
        }
    }
    return true;
}

void printMqttParameters(void) {
    ESP_LOGI(MQTT_TAG, "=== MQTT Parameters Debug Info ===");

    ESP_LOGI(MQTT_TAG, "Startup Settings:");
    ESP_LOGI(MQTT_TAG, "  GridLowerStart: %u V", core0params.startupSettings.gridLowerStart);
    ESP_LOGI(MQTT_TAG, "  GridUpperStart: %u V", core0params.startupSettings.gridUpperStart);
    ESP_LOGI(MQTT_TAG, "  PVLowerStart: %u V", core0params.startupSettings.pvLowerStart);
    ESP_LOGI(MQTT_TAG, "  PVUpperStart: %u V", core0params.startupSettings.pvUpperStart);
    ESP_LOGI(MQTT_TAG, "  ResidualCurrentTripMultiplier: %.2f", core0params.startupSettings.residualCurrentTripMultiplier);
    ESP_LOGI(MQTT_TAG, "  Risop: %.2f kOhm", core0params.startupSettings.Risop);
    ESP_LOGI(MQTT_TAG, "  Rison: %.2f kOhm", core0params.startupSettings.Rison);

    ESP_LOGI(MQTT_TAG, "Trip Settings:");
    ESP_LOGI(MQTT_TAG, "  PVOverVoltage: %u V", core0params.tripSettings.pvOverVoltage);
    ESP_LOGI(MQTT_TAG, "  DCLinkOverVoltage: %u V", core0params.tripSettings.dcLinkOverVoltage);
    ESP_LOGI(MQTT_TAG, "  GridUnderVoltage: %u V", core0params.tripSettings.gridUnderVoltage);
    ESP_LOGI(MQTT_TAG, "  GridUpperVoltage: %u V", core0params.tripSettings.gridUpperVoltage);
    ESP_LOGI(MQTT_TAG, "  GridLowerFrequency: %f Hz", core0params.tripSettings.gridLowerFrequency);
    ESP_LOGI(MQTT_TAG, "  GridUpperFrequency: %f Hz", core0params.tripSettings.gridUpperFrequency);
    ESP_LOGI(MQTT_TAG, "  PVSoftwareOverCurrent: %u A", core0params.tripSettings.pvSoftwareOverCurrent);
    ESP_LOGI(MQTT_TAG, "  PVHardwareOverCurrent: %u A", core0params.tripSettings.pvHardwareOverCurrent);
    ESP_LOGI(MQTT_TAG, "  GridSoftwareOverCurrent: %u A", core0params.tripSettings.gridSoftwareOverCurrent);
    ESP_LOGI(MQTT_TAG, "  GridHardwareOverCurrent: %u A", core0params.tripSettings.gridHardwareOverCurrent);
    ESP_LOGI(MQTT_TAG, "  PVInductorThermalTrip: %u °C", core0params.tripSettings.pvInductorThermalTrip);
    ESP_LOGI(MQTT_TAG, "  HeatSinkThermalTrip: %u °C", core0params.tripSettings.heatSinkThermalTrip);
    ESP_LOGI(MQTT_TAG, "  GridInductorThermalTrip: %u °C", core0params.tripSettings.gridInductorThermalTrip);
    ESP_LOGI(MQTT_TAG, "  RestartTimer: %u s", core0params.tripSettings.restartTimer);
    ESP_LOGI(MQTT_TAG, "  RcmuTripControl: %u", core0params.tripSettings.rcmuTripControl);
    ESP_LOGI(MQTT_TAG, "  PVLowPowerTrip: %u", (unsigned int)core0params.tripSettings.pvLowPowerTrip);

    ESP_LOGI(MQTT_TAG, "General Config:");
    ESP_LOGI(MQTT_TAG, "  NoOfPhases: %u (%s)", core0params.generalConfig.noOfPhases,
             core0params.generalConfig.noOfPhases == 0 ? "single phase" : "three phase");
    ESP_LOGI(MQTT_TAG, "  RatedPower: %u W", (unsigned int)core0params.generalConfig.ratedPower);
    ESP_LOGI(MQTT_TAG, "  NoOfMPPTTrackers: %u", core0params.generalConfig.noOfMPPTTrackers);
    ESP_LOGI(MQTT_TAG, "  InverterMode: %u", core0params.generalConfig.inverterMode);
    ESP_LOGI(MQTT_TAG, "  MpptMode: %u", core0params.generalConfig.mpptMode);
    ESP_LOGI(MQTT_TAG, "  InverterOnOffCommand: %u (%s)", core0params.generalConfig.inverterOnOffCommand,
             core0params.generalConfig.inverterOnOffCommand == 0 ? "off" : "on");
    ESP_LOGI(MQTT_TAG, "  ZecControl: %u (%s)", core0params.generalConfig.zecControl,
             core0params.generalConfig.zecControl == 0 ? "disable" : "enable");
    ESP_LOGI(MQTT_TAG, "  ActivePowerControl: %u W", (unsigned int)core0params.generalConfig.activePowerControl);
    ESP_LOGI(MQTT_TAG, "  ReactivePowerControl: %d W", (unsigned int)core0params.generalConfig.reactivePowerControl);
    ESP_LOGI(MQTT_TAG, "  FixedPowerFactor: %.2f", core0params.generalConfig.fixedPowerFactor);

    ESP_LOGI(MQTT_TAG, "Calibration Settings:");
    ESP_LOGI(MQTT_TAG, "  PVVoltageOffset: %d V", core0params.calSettings.pvVoltageOffset);
    ESP_LOGI(MQTT_TAG, "  PVCurrentOffset: %.2f A", core0params.calSettings.pvCurrentOffset);
    ESP_LOGI(MQTT_TAG, "  DCVoltageOffset: %d V", core0params.calSettings.dcVoltageOffset);
    ESP_LOGI(MQTT_TAG, "  PositiveDCVoltageOffset: %d V", core0params.calSettings.positiveDcVoltageOffset);
    ESP_LOGI(MQTT_TAG, "  NegativeDCVoltageOffset: %d V", core0params.calSettings.negativeDcVoltageOffset);
    ESP_LOGI(MQTT_TAG, "  ResidualCurrentOffset: %.2f", core0params.calSettings.residualCurrentOffset);
    ESP_LOGI(MQTT_TAG, "  PVVoltageMultiplier: %.2f", core0params.calSettings.pvVoltageMultiplier);
    ESP_LOGI(MQTT_TAG, "  PVCurrentMultiplier: %.2f", core0params.calSettings.pvCurrentMultiplier);
    ESP_LOGI(MQTT_TAG, "  DCLinkVoltageMultiplier: %.2f", core0params.calSettings.dcLinkVoltageMultiplier);
    ESP_LOGI(MQTT_TAG, "  PositiveDCLinkVoltageMultiplier: %.2f", core0params.calSettings.positiveDcLinkVoltageMultiplier);
    ESP_LOGI(MQTT_TAG, "  NegativeDCLinkVoltageMultiplier: %.2f", core0params.calSettings.negativeDcLinkVoltageMultiplier);
    ESP_LOGI(MQTT_TAG, "  GridVoltageMultiplier: %.2f", core0params.calSettings.gridVoltageMultiplier);
    ESP_LOGI(MQTT_TAG, "  GridCurrentMultiplier: %.2f", core0params.calSettings.gridCurrentMultiplier);
    ESP_LOGI(MQTT_TAG, "  ZecCurrentMultiplier: %.2f", core0params.calSettings.zecCurrentMultiplier);
    ESP_LOGI(MQTT_TAG, "installationDate: %u , %u, %u", energy.install_date, energy.install_month, energy.install_year);

    ESP_LOGI(MQTT_TAG, "==================================");
}

void create_configuration_data_response(const char *messageId) {
    // Create cJSON object for payload
    cJSON *json = cJSON_CreateObject();
    if (json == NULL) {
        ESP_LOGE(MQTT_TAG, "Failed to allocate memory for json");
        return;
    }

    // Add timestamp
    char *timestamp = get_current_timestamp();
    if (timestamp != NULL) {
        cJSON_AddStringToObject(json, "timestamp", timestamp);
        free(timestamp); // Free the allocated timestamp string
    } else {
        ESP_LOGE(MQTT_TAG, "Failed to get timestamp");
    }

    // Create CALL_RESULT message using FormMessage.c
    char *jsonString = create_json_call_result_string(messageId, json);
    
    // Publish here
    if (jsonString == NULL) {
        ESP_LOGE(MQTT_TAG, "Failed to create CALL_RESULT JSON string");
        return;
    }
    
    // Publish the response here
    esp_mqtt_client_publish(mqtt_client, mqtt_pub_topic, jsonString, strlen(jsonString), 1, 0);
    ESP_LOGI(MQTT_TAG, "Published ConfigurationData response to %s", mqtt_pub_topic);

    free(jsonString);
}

uint8_t process_configuration_data_request(cJSON *payload, const char *messageId) {
    // Local structure to stage updates
    configurationDataStruct local;
    memcpy(&local, &core0params, sizeof(configurationDataStruct));
    memcpy(&localUpdateParams, &updateParams, sizeof(updateParamsStruct));
    cJSON *fieldJson;

    ESP_LOGI(MQTT_TAG, "Processing configuration data request");
    if (payload == NULL || !cJSON_IsObject(payload)) {
        ESP_LOGE(MQTT_TAG, "Invalid payload");
        return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
    }

    // Extract timestamp (required)
    cJSON *timestampJson = cJSON_GetObjectItem(payload, "timestamp");
    if (timestampJson == NULL || !cJSON_IsString(timestampJson) || 
        strlen(timestampJson->valuestring) > 31 || !is_valid_timestamp(timestampJson->valuestring)) {
        ESP_LOGE(MQTT_TAG, "Invalid or missing timestamp");
        return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
    }

    // Temporary variables for all fields
    static int temp_int;
    static float temp_float;

    // Extract startUpSettings (optional)
    cJSON *startUpSettingsJson = cJSON_GetObjectItem(payload, "startUpSettings");
    if (startUpSettingsJson != NULL) {
        if (!cJSON_IsObject(startUpSettingsJson)) {
            ESP_LOGE(MQTT_TAG, "startUpSettings is not an object");
            return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
        }

        // gridUpperStart (V, 250-280, uint16_t, optional)
        fieldJson = cJSON_GetObjectItem(startUpSettingsJson, "gridUpperStart");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid gridUpperStart type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < 250 || temp_int > 280) {
                ESP_LOGE(MQTT_TAG, "gridUpperStart (%d V) out of range [250, 280]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.startupSettings.gridUpperStart, (uint16_t)temp_int, gridUpperStart, "gridUpperStart");
            }
        }

        // gridLowerStart (V, 180-210, uint8_t, optional)
        fieldJson = cJSON_GetObjectItem(startUpSettingsJson, "gridLowerStart");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid gridLowerStart type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < 180 || temp_int > 210) {
                ESP_LOGE(MQTT_TAG, "gridLowerStart (%d V) out of range [180, 210]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.startupSettings.gridLowerStart, (uint8_t)temp_int, gridLowerStart, "gridLowerStart");
            }
        }

        // pvLowerStart (V, 50-250, uint8_t, optional)
        fieldJson = cJSON_GetObjectItem(startUpSettingsJson, "pvLowerStart");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid pvLowerStart type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < 50 || temp_int > 250) {
                ESP_LOGE(MQTT_TAG, "pvLowerStart (%d V) out of range [50, 250]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.startupSettings.pvLowerStart, (uint8_t)temp_int, pvLowerStart, "pvLowerStart");
            }
        }

        // pvUpperStart (V, 350-999, uint16_t, optional)
        fieldJson = cJSON_GetObjectItem(startUpSettingsJson, "pvUpperStart");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid pvUpperStart type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < 350 || temp_int > 999) {
                ESP_LOGE(MQTT_TAG, "pvUpperStart (%d V) out of range [350, 999]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.startupSettings.pvUpperStart, (uint16_t)temp_int, pvUpperStart, "pvUpperStart");
            }
        }

        // residualCurrentTripMultiplier (1.0-2.0, float)
        fieldJson = cJSON_GetObjectItem(startUpSettingsJson, "residualCurrentTripMultiplier");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid residualCurrentTripMultiplier type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_float = (float)fieldJson->valuedouble;
            if (temp_float < 1.0f || temp_float > 2.0f) {
                ESP_LOGE(MQTT_TAG, "residualCurrentTripMultiplier (%f) out of range [1.0, 2.0]", temp_float);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_FLOAT_CHANGED(local.startupSettings.residualCurrentTripMultiplier, temp_float, residualCurrentScale, "residualCurrentScale");
            }
        }

        // imdResistance1 (Risop) (10-100, float)
        fieldJson = cJSON_GetObjectItem(startUpSettingsJson, "imdResistance1");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid imdResistance1 type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_float = (float)fieldJson->valuedouble;
            if (temp_float < 10.0f || temp_float > 100.0f) {
                ESP_LOGE(MQTT_TAG, "imdResistance1 (%f kOhm) out of range [10, 100]", temp_float);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_FLOAT_CHANGED(local.startupSettings.Risop, temp_float, risoPUpper, "risoPUpper");
            }
        }

        // imdResistance2 (Rison) (10-100, float)
        fieldJson = cJSON_GetObjectItem(startUpSettingsJson, "imdResistance2");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid imdResistance2 type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_float = (float)fieldJson->valuedouble;
            if (temp_float < 10.0f || temp_float > 100.0f) {
                ESP_LOGE(MQTT_TAG, "imdResistance2 (%f kOhm) out of range [10, 100]", temp_float);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_FLOAT_CHANGED(local.startupSettings.Rison, temp_float, risoNUpper, "risoNUpper")
            }
        }
    }

    // Extract tripSettings (optional)
    cJSON *tripSettingsJson = cJSON_GetObjectItem(payload, "tripSettings");
    if (tripSettingsJson != NULL) {
        if (!cJSON_IsObject(tripSettingsJson)) {
            ESP_LOGE(MQTT_TAG, "tripSettings is not an object");
            return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
        }

        // pvOverVoltage (V, 400-999, uint16_t)
        fieldJson = cJSON_GetObjectItem(tripSettingsJson, "pvOverVoltage");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid pvOverVoltage type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < 400 || temp_int > 999) {
                ESP_LOGE(MQTT_TAG, "pvOverVoltage (%d V) out of range [400, 999]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.tripSettings.pvOverVoltage, (uint16_t)temp_int, pvOvervoltage, "pvOvervoltage");
            }
        }

        // dcLinkOverVoltage (V, 400-500, uint16_t)
        fieldJson = cJSON_GetObjectItem(tripSettingsJson, "dcLinkOverVoltage");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid dcLinkOverVoltage type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < 400 || temp_int > 500) {
                ESP_LOGE(MQTT_TAG, "dcLinkOverVoltage (%d V) out of range [400, 500]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.tripSettings.dcLinkOverVoltage, (uint16_t)temp_int, dcLinkOvervoltage, "dcLinkOvervoltage");
            }
        }

        // gridUnderVoltage (V, 180-210, uint8_t)
        fieldJson = cJSON_GetObjectItem(tripSettingsJson, "gridUnderVoltage");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid gridUnderVoltage type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < 180 || temp_int > 210) {
                ESP_LOGE(MQTT_TAG, "gridUnderVoltage (%d V) out of range [180, 210]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.tripSettings.gridUnderVoltage, (uint8_t)temp_int, gridUndervoltage, "gridUnderVoltage");
            }
        }

        // gridUpperVoltage (V, 250-280, uint16_t)
        fieldJson = cJSON_GetObjectItem(tripSettingsJson, "gridOverVoltage");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid gridUpperVoltage type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < 250 || temp_int > 280) {
                ESP_LOGE(MQTT_TAG, "gridUpperVoltage (%d V) out of range [250, 280]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.tripSettings.gridUpperVoltage, (uint16_t)temp_int, gridOvervoltage, "gridOverVoltage");
            }
        }

        // gridLowerFrequency (Hz, 44-47, uint8_t)
        fieldJson = cJSON_GetObjectItem(tripSettingsJson, "gridUnderFrequency");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid gridLowerFrequency type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_float = fieldJson->valuedouble;
            if (temp_float < 44.0f || temp_float > 50.0f) {
                ESP_LOGE(MQTT_TAG, "gridLowerFrequency (%f Hz) out of range [44, 50]", temp_float);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_FLOAT_CHANGED(local.tripSettings.gridLowerFrequency, temp_float, gridLowerFreq, "gridLowerFreq");
            }
        }

        // gridUpperFrequency (Hz, 52-65, uint8_t)
        fieldJson = cJSON_GetObjectItem(tripSettingsJson, "gridOverFrequency");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid gridUpperFrequency type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_float = fieldJson->valuedouble;
            if (temp_float < 52.0f || temp_float > 65.0f) {
                ESP_LOGE(MQTT_TAG, "gridUpperFrequency (%f Hz) out of range [52, 65]", temp_float);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_FLOAT_CHANGED(local.tripSettings.gridUpperFrequency, temp_float, gridUpperFreq, "gridUpperFreq");
            }
        }

        // pvSoftwareOverCurrent (A, 10-100, uint8_t)
        fieldJson = cJSON_GetObjectItem(tripSettingsJson, "pvSoftwareOverCurrent");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid pvSoftwareOverCurrent type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < 10 || temp_int > 100) {
                ESP_LOGE(MQTT_TAG, "pvSoftwareOverCurrent (%d A) out of range [10, 100]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.tripSettings.pvSoftwareOverCurrent, (uint8_t)temp_int, pvSwOvercurrent, "pvSwOvercurrent");
            }
        }

        // pvHardwareOverCurrent (A, 10-100, uint8_t)
        fieldJson = cJSON_GetObjectItem(tripSettingsJson, "pvHardwareOverCurrent");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid pvHardwareOverCurrent type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < 10 || temp_int > 100) {
                ESP_LOGE(MQTT_TAG, "pvHardwareOverCurrent (%d A) out of range [10, 100]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.tripSettings.pvHardwareOverCurrent, (uint8_t)temp_int, pvHwOvercurrent, "pvHwOvercurrent");
            }
        }

        // gridSoftwareOverCurrent (A, 10-100, uint8_t)
        fieldJson = cJSON_GetObjectItem(tripSettingsJson, "gridSoftwareOverCurrent");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid gridSoftwareOverCurrent type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < 10 || temp_int > 100) {
                ESP_LOGE(MQTT_TAG, "gridSoftwareOverCurrent (%d A) out of range [10, 100]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.tripSettings.gridSoftwareOverCurrent, (uint8_t)temp_int, gridSwOvercurrent, "gridSwOvercurrent");
            }
        }

        // gridHardwareOverCurrent (A, 10-100, uint8_t)
        fieldJson = cJSON_GetObjectItem(tripSettingsJson, "gridHardwareOverCurrent");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid gridHardwareOverCurrent type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < 10 || temp_int > 100) {
                ESP_LOGE(MQTT_TAG, "gridHardwareOverCurrent (%d A) out of range [10, 100]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.tripSettings.gridHardwareOverCurrent, (uint8_t)temp_int, gridHwOvercurrent, "gridHwOvercurrent");
            }
        }

        // pvInductorThermalTrip (°C, 50-100, uint8_t)
        fieldJson = cJSON_GetObjectItem(tripSettingsJson, "pvInductorThermalTrip");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid pvInductorThermalTrip type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < 50 || temp_int > 100) {
                ESP_LOGE(MQTT_TAG, "pvInductorThermalTrip (%d C) out of range [50, 100]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.tripSettings.pvInductorThermalTrip, (uint8_t)temp_int, pvInductorThermalTrip, "pvInductorThermalTrip");
            }
        }

        // heatSinkThermalTrip (°C, 50-90, uint8_t)
        fieldJson = cJSON_GetObjectItem(tripSettingsJson, "heatSinkThermalTrip");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid heatSinkThermalTrip type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < 50 || temp_int > 90) {
                ESP_LOGE(MQTT_TAG, "heatSinkThermalTrip (%d C) out of range [50, 90]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.tripSettings.heatSinkThermalTrip, (uint8_t)temp_int, heatsinkThermalTrip, "heatsinkThermalTrip");
            }
        }

        // gridInductorThermalTrip (°C, 75-130, uint8_t)
        fieldJson = cJSON_GetObjectItem(tripSettingsJson, "gridInductorThermalTrip");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid gridInductorThermalTrip type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < 75 || temp_int > 130) {
                ESP_LOGE(MQTT_TAG, "gridInductorThermalTrip (%d C) out of range [75, 130]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.tripSettings.gridInductorThermalTrip, (uint8_t)temp_int, gridInductorThermalTrip, "gridInductorThermalTrip");
            }
        }

        // pvLowPowerTrip (binary 0 or 1, uint32_t)
        fieldJson = cJSON_GetObjectItem(tripSettingsJson, "pvLowPowerTrip");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid pvLowPowerTrip type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int > local.generalConfig.ratedPower) {
                ESP_LOGE(MQTT_TAG, "pvLowPowerTrip (%d) cannot be more than rated power", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.tripSettings.pvLowPowerTrip, (uint32_t)temp_int, pvLowPowerTrip, "pvLowPowerTrip");
            }
        }    
    }

    // restartTimer (seconds, non-negative, uint16_t)
    fieldJson = cJSON_GetObjectItem(payload, "restartTimer");
    if (fieldJson != NULL) {
        if (!cJSON_IsNumber(fieldJson)) {
            ESP_LOGE(MQTT_TAG, "Invalid restartTimer type");
            return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
        }
        temp_int = fieldJson->valueint;
        if (temp_int < 0) {
            ESP_LOGE(MQTT_TAG, "restartTimer (%d s) must be non-negative", temp_int);
            return CHANGE_CONFIGURATION_RANGE_ERROR;
        } else {
            UPDATE_IF_CHANGED(local.tripSettings.restartTimer, (uint16_t)temp_int, restartTimer, "restartTimer");
        }
    }

    // rcmuTripControl (binary 0 or 1, uint8_t:1)
    fieldJson = cJSON_GetObjectItem(payload, "rcmuTrip");
    if (fieldJson != NULL) {
        if (!cJSON_IsNumber(fieldJson)) {
            ESP_LOGE(MQTT_TAG, "Invalid rcmuTripControl type");
            return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
        }
        temp_int = fieldJson->valueint;
        if (temp_int != 0 && temp_int != 1) {
            ESP_LOGE(MQTT_TAG, "rcmuTripControl (%d) must be 0 or 1", temp_int);
            return CHANGE_CONFIGURATION_RANGE_ERROR;
        } else {
            UPDATE_IF_CHANGED(local.tripSettings.rcmuTripControl, (uint8_t)temp_int, rcmuTrip, "rcmuTrip");
        }
    }

    // noOfPhases (0 or 1, uint8_t, optional)
    fieldJson = cJSON_GetObjectItem(payload, "numOfPhases");
    if (fieldJson != NULL) {
        if (!cJSON_IsNumber(fieldJson)) {
            ESP_LOGE(MQTT_TAG, "Invalid noOfPhases type");
            return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
        }
        temp_int = fieldJson->valueint;
        if (temp_int != 0 && temp_int != 1) {
            ESP_LOGE(MQTT_TAG, "NoOfPhases (%d) must be 0 (single phase) or 1 (three phase)", temp_int);
            return CHANGE_CONFIGURATION_RANGE_ERROR;
        } else {
            UPDATE_IF_CHANGED(local.generalConfig.noOfPhases, (uint8_t)temp_int, numOfPhases, "numOfPhases");
        }
    }
    // ratedPower (100-1000000 W, uint32_t, optional)
    fieldJson = cJSON_GetObjectItem(payload, "ratedPowerInverter");
    if (fieldJson != NULL) {
        if (!cJSON_IsNumber(fieldJson)) {
            ESP_LOGE(MQTT_TAG, "Invalid ratedPower type");
            return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
        }
        temp_int = fieldJson->valueint;
        if (temp_int < 100 || temp_int > 1000000) {
            ESP_LOGE(MQTT_TAG, "RatedPower (%d W) out of range [100, 1000000]", temp_int);
            return CHANGE_CONFIGURATION_RANGE_ERROR;
        } else {
            UPDATE_IF_CHANGED(local.generalConfig.ratedPower, (uint32_t)temp_int, inverterRatedPower, "inverterRatedPower");
        }
    }

    // noOfMPPTTrackers (1-10, uint8_t, optional)
    fieldJson = cJSON_GetObjectItem(payload, "numOfMPPTTrackers");
    if (fieldJson != NULL) {
        if (!cJSON_IsNumber(fieldJson)) {
            ESP_LOGE(MQTT_TAG, "Invalid noOfMPPTTrackers type");
            return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
        }
        temp_int = fieldJson->valueint;
        if (temp_int < 0 || temp_int > 10) {
            ESP_LOGE(MQTT_TAG, "NoOfMPPTTrackers (%d) trackers out of range [1, 10]", temp_int);
            return CHANGE_CONFIGURATION_RANGE_ERROR;
        } else {
            UPDATE_IF_CHANGED(local.generalConfig.noOfMPPTTrackers, (uint8_t)temp_int, numMpptTrackers, "numMpptTrackers");
        }
    }

    // mpptMode (1-10, uint8_t, optional)
    fieldJson = cJSON_GetObjectItem(payload, "mpptMode");
    if (fieldJson != NULL) {
        if (!cJSON_IsNumber(fieldJson)) {
            ESP_LOGE(MQTT_TAG, "Invalid mpptMode type");
            return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
        }
        temp_int = fieldJson->valueint;
        if (temp_int < 1 || temp_int > 10) {
            ESP_LOGE(MQTT_TAG, "MpptMode (%d) out of range [1, 10]", temp_int);
            return CHANGE_CONFIGURATION_RANGE_ERROR;
        } else {
            UPDATE_IF_CHANGED(local.generalConfig.mpptMode, (uint8_t)temp_int, mpptMode, "mpptMode");
        }
    }

    // inverterOnOffCommand (0 or 1, uint8_t, optional)
    fieldJson = cJSON_GetObjectItem(payload, "inverterOnOffSetting");
    if (fieldJson != NULL) {
        if (!cJSON_IsNumber(fieldJson)) {
            ESP_LOGE(MQTT_TAG, "Invalid inverterOnOffCommand type");
            return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
        }
        temp_int = fieldJson->valueint;
        if (temp_int != 0 && temp_int != 1) {
            ESP_LOGE(MQTT_TAG, "InverterOnOffCommand (%d) must be 0 or 1", temp_int);
            return CHANGE_CONFIGURATION_RANGE_ERROR;
        } else {
            UPDATE_IF_CHANGED(local.generalConfig.inverterOnOffCommand, (uint8_t)temp_int, inverterOnOff, "inverterOnOff");
        }
    }

    // zecControl (0 or 1, uint8_t, optional)
    fieldJson = cJSON_GetObjectItem(payload, "zeroExportControl");
    if (fieldJson != NULL) {
        if (!cJSON_IsNumber(fieldJson)) {
            ESP_LOGE(MQTT_TAG, "Invalid zecControl type");
            return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
        }
        temp_int = fieldJson->valueint;
        if (temp_int != 0 && temp_int != 1) {
            ESP_LOGE(MQTT_TAG, "ZecControl (%d) must be 0 (disable) or 1 (enable)", temp_int);
            return CHANGE_CONFIGURATION_RANGE_ERROR;
        } else {
            UPDATE_IF_CHANGED(local.generalConfig.zecControl, (uint8_t)temp_int, zeroExportControl, "zeroExportControl");
        }
    }

    // Extract generalConfig (optional)
    cJSON *inverterModeSettings = cJSON_GetObjectItem(payload, "inverterModeSettings");
    if (inverterModeSettings  != NULL) {
        if (!cJSON_IsObject(inverterModeSettings)) {
            ESP_LOGE(MQTT_TAG, "generalConfig is not an object");
            return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
        }
        // inverterMode (1-4, uint8_t, optional)
        fieldJson = cJSON_GetObjectItem(inverterModeSettings, "inverterMode");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid inverterMode type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < 1 || temp_int > 4) {
                ESP_LOGE(MQTT_TAG, "InverterMode (%d) out of range [1, 4]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.generalConfig.inverterMode, (uint8_t)temp_int, inverterMode, "inverterMode");
            }
        }

        // activePowerControl (100-1000000 W, uint32_t, optional)
        fieldJson = cJSON_GetObjectItem(inverterModeSettings, "activePowerControl");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid activePowerControl type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < 100 || temp_int > 1000000) {
                ESP_LOGE(MQTT_TAG, "ActivePowerControl (%d W) out of range [100, 1000000]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.generalConfig.activePowerControl, (uint32_t)temp_int, activePowerControl, "activePowerControl");
            }
        }

        // reactivePowerControl (-1000000 to 1000000 W, int32_t, optional)
        fieldJson = cJSON_GetObjectItem(inverterModeSettings, "reactivePowerControl");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid reactivePowerControl type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < -1000000 || temp_int > 1000000) {
                ESP_LOGE(MQTT_TAG, "ReactivePowerControl (%d W) out of range [-1000000, 1000000]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.generalConfig.reactivePowerControl, (int32_t)temp_int, reactivePowerControl, "reactivePowerControl");
            }
        }

        // fixedPowerFactor (-1.0 to 1.0, float, optional)
        fieldJson = cJSON_GetObjectItem(inverterModeSettings, "fixedPowerFactor");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid fixedPowerFactor");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_float = (float)fieldJson->valuedouble;
            if (temp_float < 0.0f || temp_float > 1.0f) {
                ESP_LOGE(MQTT_TAG, "FixedPowerFactor (%f) out of range [0, 1.0]", temp_float);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_FLOAT_CHANGED(local.generalConfig.fixedPowerFactor, temp_float, fixedPowerFactor, "fixedPowerFactor");
            }
        }

        // fixedPowerFactorType (0 to 1, enum, optional)
        fieldJson = cJSON_GetObjectItem(inverterModeSettings, "fixedPowerFactorType");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid fixedPowerFactorType");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = (float)fieldJson->valueint;
            if (temp_int < 0 || temp_int > 1) {
                ESP_LOGE(MQTT_TAG, "FixedPowerFactorType (%d) out of range [0, 1]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.generalConfig.fixedPFType, (uint8_t)temp_int, fixedPFType, "fixedPFType");
            }
        }
    }

    // Extract calSettings (optional)
    cJSON *calSettingsJson = cJSON_GetObjectItem(payload, "calibration");
    if (calSettingsJson != NULL) {
        if (!cJSON_IsObject(calSettingsJson)) {
            ESP_LOGE(MQTT_TAG, "calSettings is not an object");
            return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
        }

        cJSON *fieldJson;
        // pvVoltageOffset (-10 to 10 V, int8_t)
        fieldJson = cJSON_GetObjectItem(calSettingsJson, "vpvOffset");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid pvVoltageOffset type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < -10 || temp_int > 10) {
                ESP_LOGE(MQTT_TAG, "pvVoltageOffset (%d V) out of range [-10, 10]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.calSettings.pvVoltageOffset, (int8_t)temp_int, pvVoltageOffset, "pvVoltageOffset");
            }
        }

        // pvCurrentOffset (-1.00 to 1.00 A, float)
        fieldJson = cJSON_GetObjectItem(calSettingsJson, "ipvOffset");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid pvCurrentOffset type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_float = (float)fieldJson->valuedouble;
            if (temp_float < -1.0f || temp_float > 1.0f) {
                ESP_LOGE(MQTT_TAG, "pvCurrentOffset (%f A) out of range [-1.00, 1.00]", temp_float);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_FLOAT_CHANGED(local.calSettings.pvCurrentOffset, temp_float, pvCurrentOffset, "pvCurrentOffset");
            }
        }

        // dcVoltageOffset (-10 to 10 V, int8_t)
        fieldJson = cJSON_GetObjectItem(calSettingsJson, "dcVoltageOffset");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid dcVoltageOffset type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < -10 || temp_int > 10) {
                ESP_LOGE(MQTT_TAG, "dcVoltageOffset (%d V) out of range [-10, 10]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.calSettings.dcVoltageOffset, (int8_t)temp_int, dcVoltageOffset, "dcVoltageOffset");
            }
        }

        // positiveDcVoltageOffset (-10 to 10 V, int8_t)
        fieldJson = cJSON_GetObjectItem(calSettingsJson, "vdcpOffset");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid positiveDcVoltageOffset type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < -10 || temp_int > 10) {
                ESP_LOGE(MQTT_TAG, "positiveDcVoltageOffset (%d V) out of range [-10, 10]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.calSettings.positiveDcVoltageOffset, (int8_t)temp_int, dcPosVoltageOffset, "dcPosVoltageOffset");
            }
        }

        // negativeDcVoltageOffset (-10 to 10 V, int8_t)
        fieldJson = cJSON_GetObjectItem(calSettingsJson, "vdcnOffset");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid negativeDcVoltageOffset type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_int = fieldJson->valueint;
            if (temp_int < -10 || temp_int > 10) {
                ESP_LOGE(MQTT_TAG, "negativeDcVoltageOffset (%d V) out of range [-10, 10]", temp_int);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_CHANGED(local.calSettings.negativeDcVoltageOffset, (int8_t)temp_int, dcNegVoltageOffset, "dcNegVoltageOffset");
            }
        }

        // residualCurrentOffset (-1.0 to 1.0, float)
        fieldJson = cJSON_GetObjectItem(calSettingsJson, "residualCurrentOffset");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid residualCurrentOffset type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_float = (float)fieldJson->valuedouble;
            if (temp_float < -1.0f || temp_float > 1.0f) {
                ESP_LOGE(MQTT_TAG, "residualCurrentOffset (%f) out of range [-1.0, 1.0]", temp_float);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_FLOAT_CHANGED(local.calSettings.residualCurrentOffset, temp_float, residualCurrentOffset, "residualCurrentOffset");
            }
        }

        // pvVoltageMultiplier (0.9 to 1.1, float)
        fieldJson = cJSON_GetObjectItem(calSettingsJson, "vpvMultiplier");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid pvVoltageMultiplier type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_float = (float)fieldJson->valuedouble;
            if (temp_float < 0.9f || temp_float > 1.1f) {
                ESP_LOGE(MQTT_TAG, "pvVoltageMultiplier (%f) out of range [0.9, 1.1]", temp_float);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_FLOAT_CHANGED(local.calSettings.pvVoltageMultiplier, temp_float, pvVoltageScale, "pvVoltageScale");
            }
        }

        // pvCurrentMultiplier (0.9 to 1.1, float)
        fieldJson = cJSON_GetObjectItem(calSettingsJson, "ipvMultiplier");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid pvCurrentMultiplier type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_float = (float)fieldJson->valuedouble;
            if (temp_float < 0.9f || temp_float > 1.1f) {
                ESP_LOGE(MQTT_TAG, "pvCurrentMultiplier (%f) out of range [0.9, 1.1]", temp_float);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_FLOAT_CHANGED(local.calSettings.pvCurrentMultiplier, temp_float, pvCurrentScale, "pvCurrentScale");
            }
        }

        // dcLinkVoltageMultiplier (0.9 to 1.1, float)
        fieldJson = cJSON_GetObjectItem(calSettingsJson, "dcLinkVoltageMultiplier");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid dcLinkVoltageMultiplier type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_float = (float)fieldJson->valuedouble;
            if (temp_float < 0.9f || temp_float > 1.1f) {
                ESP_LOGE(MQTT_TAG, "dcLinkVoltageMultiplier (%f) out of range [0.9, 1.1]", temp_float);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_FLOAT_CHANGED(local.calSettings.dcLinkVoltageMultiplier, temp_float, dcLinkVoltageScale, "dcLinkVoltageScale");
            }
        }

        // positiveDcLinkVoltageMultiplier (0.9 to 1.1, float)
        fieldJson = cJSON_GetObjectItem(calSettingsJson, "vdcpMultiplier");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid positiveDcLinkVoltageMultiplier type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_float = (float)fieldJson->valuedouble;
            if (temp_float < 0.9f || temp_float > 1.1f) {
                ESP_LOGE(MQTT_TAG, "positiveDcLinkVoltageMultiplier (%f) out of range [0.9, 1.1]", temp_float);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_FLOAT_CHANGED(local.calSettings.positiveDcLinkVoltageMultiplier, temp_float, dcLinkPosVoltageScale, "dcLinkPosVoltageScale");
            }
        }

        // negativeDcLinkVoltageMultiplier (0.9 to 1.1, float)
        fieldJson = cJSON_GetObjectItem(calSettingsJson, "vdcnMultiplier");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid negativeDcLinkVoltageMultiplier type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_float = (float)fieldJson->valuedouble;
            if (temp_float < 0.9f || temp_float > 1.1f) {
                ESP_LOGE(MQTT_TAG, "negativeDcLinkVoltageMultiplier (%f) out of range [0.9, 1.1]", temp_float);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_FLOAT_CHANGED(local.calSettings.negativeDcLinkVoltageMultiplier, temp_float, dcLinkNegVoltageScale, "dcLinkNegVoltageScale");
            }
        }

        // gridVoltageMultiplier (0.9 to 1.1, float)
        fieldJson = cJSON_GetObjectItem(calSettingsJson, "gridVoltageMultiplier");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid gridVoltageMultiplier type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_float = (float)fieldJson->valuedouble;
            if (temp_float < 0.9f || temp_float > 1.1f) {
                ESP_LOGE(MQTT_TAG, "gridVoltageMultiplier (%f) out of range [0.9, 1.1]", temp_float);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_FLOAT_CHANGED(local.calSettings.gridVoltageMultiplier, temp_float, gridVoltageScale, "gridVoltageScale");
            }
        }

        // gridCurrentMultiplier (0.9 to 1.1, float)
        fieldJson = cJSON_GetObjectItem(calSettingsJson, "gridCurrentMultiplier");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid gridCurrentMultiplier type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_float = (float)fieldJson->valuedouble;
            if (temp_float < 0.9f || temp_float > 1.1f) {
                ESP_LOGE(MQTT_TAG, "gridCurrentMultiplier (%f) out of range [0.9, 1.1]", temp_float);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_FLOAT_CHANGED(local.calSettings.gridCurrentMultiplier, temp_float, gridCurrentScale, "gridCurrentScale");
            }
        }

        // zecCurrentMultiplier (0.9 to 1.1, float)
        fieldJson = cJSON_GetObjectItem(calSettingsJson, "zecCurrentMultiplier");
        if (fieldJson != NULL) {
            if (!cJSON_IsNumber(fieldJson)) {
                ESP_LOGE(MQTT_TAG, "Invalid zecCurrentMultiplier type");
                return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
            }
            temp_float = (float)fieldJson->valuedouble;
            if (temp_float < 0.9f || temp_float > 1.1f) {
                ESP_LOGE(MQTT_TAG, "zecCurrentMultiplier (%f) out of range [0.9, 1.1]", temp_float);
                return CHANGE_CONFIGURATION_RANGE_ERROR;
            } else {
                UPDATE_IF_FLOAT_CHANGED(local.calSettings.zecCurrentMultiplier, temp_float, zecCurrentScale, "zecCurrentScale");
            }
        }
    }
    
    // Extract installationDate (optional, string in DD/MM/YYYY format)
    cJSON *installationDateJson = cJSON_GetObjectItem(payload, "installationDate");
    if (installationDateJson != NULL) {
        if (!cJSON_IsString(installationDateJson) || strlen(installationDateJson->valuestring) != 10) {
            ESP_LOGE(MQTT_TAG, "Invalid installationDate format, expected DD/MM/YYYY");
            return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
        }
        char *dateStr = installationDateJson->valuestring;
        if (dateStr[2] != '/' || dateStr[5] != '/' || 
        !isdigit((unsigned char)dateStr[(int)0]) || !isdigit((unsigned char)dateStr[(int)1]) || 
        !isdigit((unsigned char)dateStr[(int)3]) || !isdigit((unsigned char)dateStr[(int)4]) || 
        !isdigit((unsigned char)dateStr[(int)6]) || !isdigit((unsigned char)dateStr[(int)7]) || 
        !isdigit((unsigned char)dateStr[(int)8]) || !isdigit((unsigned char)dateStr[(int)9])) {
            ESP_LOGE(MQTT_TAG, "Invalid installationDate format, expected DD/MM/YYYY");
            return CHANGE_CONFIGURATION_PAYLOAD_ERROR;
        }
        char day[3] = {dateStr[(int)0], dateStr[(int)1], '\0'};
        char month[3] = {dateStr[(int)3], dateStr[(int)4], '\0'};
        char year[5] = {dateStr[(int)6], dateStr[(int)7], dateStr[(int)8], dateStr[(int)9], '\0'};
        
        energy.delete_date = energy.install_date;
        energy.delete_month = energy.install_month;
        energy.delete_year = energy.install_year;
        energy.install_date = (uint8_t)atoi(day);
        energy.install_month = (uint8_t)atoi(month);
        energy.install_year = (uint16_t)atoi(year);
        energy.updated_install_date = 1;
    }

    // Copy local to core0params only if all validations pass
    memcpy(&core0params, &local, sizeof(configurationDataStruct));
    memcpy(&updateParams, &localUpdateParams, sizeof(updateParamsStruct));
    // Print configuration data request variables
    // printMqttParameters();
    create_configuration_data_response(messageId); 
    return 0; // Success
}
//---------------------------------------------------------//
void assign_update_params(){
    initialize_updateParams();
    updateParams.configurationParam.inverterOnOff             = 1;
    updateParams.configurationParam.mpptMode                  = 1;
    updateParams.configurationParam.gridLowerStart            = 1;
    updateParams.configurationParam.gridUpperStart            = 1;
    updateParams.configurationParam.pvLowerStart              = 1;
    updateParams.configurationParam.pvUpperStart              = 1;
    updateParams.configurationParam.residualCurrentScale      = 1;
    updateParams.configurationParam.zeroExportControl         = 1;

    updateParams.configurationParam.risoNUpper                = 1;
    updateParams.configurationParam.risoPUpper                = 1;
    updateParams.configurationParam.gridUndervoltage          = 1;
    updateParams.configurationParam.gridOvervoltage           = 1;
    updateParams.configurationParam.gridLowerFreq             = 1;
    updateParams.configurationParam.gridUpperFreq             = 1;
    updateParams.configurationParam.pvOvervoltage             = 1;
    updateParams.configurationParam.dcLinkOvervoltage         = 1;

    updateParams.configurationParam.pvSwOvercurrent           = 1;
    updateParams.configurationParam.pvHwOvercurrent           = 1;
    updateParams.configurationParam.gridSwOvercurrent         = 1;
    updateParams.configurationParam.gridHwOvercurrent         = 1;
    updateParams.configurationParam.pvInductorThermalTrip     = 1;
    updateParams.configurationParam.heatsinkThermalTrip       = 1;
    updateParams.configurationParam.gridInductorThermalTrip   = 1;
    updateParams.configurationParam.restartTimer              = 1;

    updateParams.configurationParam.gridVoltageScale          = 1;
    updateParams.configurationParam.gridCurrentScale          = 1;
    updateParams.configurationParam.pvVoltageScale            = 1;
    updateParams.configurationParam.pvVoltageOffset           = 1;
    updateParams.configurationParam.pvCurrentScale            = 1;
    updateParams.configurationParam.pvCurrentOffset           = 1;
    updateParams.configurationParam.dcLinkVoltageScale        = 1;
    updateParams.configurationParam.dcVoltageOffset           = 1;

    updateParams.configurationParam.dcLinkPosVoltageScale     = 1;
    updateParams.configurationParam.dcPosVoltageOffset        = 1;
    updateParams.configurationParam.dcLinkNegVoltageScale     = 1;
    updateParams.configurationParam.dcNegVoltageOffset        = 1;
    updateParams.configurationParam.zecCurrentScale           = 1;
    updateParams.configurationParam.residualCurrentOffset     = 1;
    updateParams.configurationParam.inverterMode              = 1;
    updateParams.configurationParam.activePowerControl        = 1;

    updateParams.configurationParam.reactivePowerControl      = 1;
    updateParams.configurationParam.fixedPowerFactor          = 1;
    updateParams.configurationParam.inverterRatedPower        = 1;
    updateParams.configurationParam.pvLowPowerTrip            = 1;
    updateParams.configurationParam.rcmuTrip                  = 1;
    updateParams.configurationParam.numMpptTrackers           = 1;
    updateParams.configurationParam.numOfPhases               = 1;
    updateParams.configurationParam.fixedPFType               = 1;

    updateParams.count = 48;

}
void create_configuration_data_request() {
    // Send this first time only if CAN communication is fine with inverter as PEC Version is received from it
    if(sendFirstTimeMQTTCfgData == true && updateParams.nvsUpdate == 0)
        assign_update_params(&updateParams);

    if (updateParams.count == 0) {
        ESP_LOGE(MQTT_TAG, "No parameters to update");
        return;
    }

    cJSON *json = cJSON_CreateObject();
    if (json == NULL) {
        ESP_LOGE(MQTT_TAG, "Failed to allocate memory for json");
        return;
    }

    char *timestamp = get_current_timestamp();
    if (timestamp != NULL) {
        cJSON_AddStringToObject(json, "timestamp", timestamp);
        free(timestamp);
    } else {
        ESP_LOGE(MQTT_TAG, "Failed to get timestamp");
    }
        
    if(sendFirstTimeMQTTCfgData == true){
        assign_update_params();
        cJSON *versionInformation = cJSON_CreateObject();
        if (versionInformation == NULL) {
            ESP_LOGE(MQTT_TAG, "Failed to create versionInformation object");
            cJSON_Delete(json);
            return;
        }
        cJSON_AddItemToObject(json, "versionInformation", versionInformation);
        char pecVersionStr[16];
        snprintf(pecVersionStr, sizeof(pecVersionStr), "%u.%u", pecParams.majorSWVersion, pecParams.minorSWVersion);
        cJSON_AddStringToObject(versionInformation, "mcu", mcuVersion);
        cJSON_AddStringToObject(versionInformation, "pec", pecVersionStr);
    }
    
    if(send_change_cfg_installation_date || sendFirstTimeMQTTCfgData) {
        send_change_cfg_installation_date = false;
        // Installation Date        
        char install_date_str[16];  // Enough space for "DD/MM/YYYY\0"
        snprintf(install_date_str, sizeof(install_date_str),
         "%02d/%02d/%04d", energy.install_date  , energy.install_month, energy.install_year);
        cJSON_AddStringToObject(json, "installationDate", install_date_str);
    }

    cJSON *startUpSettings = NULL;
    if (updateParams.configurationParam.gridLowerStart ||
        updateParams.configurationParam.gridUpperStart ||
        updateParams.configurationParam.pvLowerStart ||
        updateParams.configurationParam.pvUpperStart ||
        updateParams.configurationParam.residualCurrentScale ||
        updateParams.configurationParam.risoPUpper ||
        updateParams.configurationParam.risoNUpper) {
        startUpSettings = cJSON_CreateObject();
        if (startUpSettings == NULL) {
            ESP_LOGE(MQTT_TAG, "Failed to create startUpSettings object");
            cJSON_Delete(json);
            return;
        }
        cJSON_AddItemToObject(json, "startUpSettings", startUpSettings);

        if (updateParams.configurationParam.gridLowerStart) {
            cJSON_AddNumberToObject(startUpSettings, "gridLowerStart", core0params.startupSettings.gridLowerStart);
        }
        if (updateParams.configurationParam.gridUpperStart) {
            cJSON_AddNumberToObject(startUpSettings, "gridUpperStart", core0params.startupSettings.gridUpperStart);
        }
        if (updateParams.configurationParam.pvLowerStart) {
            cJSON_AddNumberToObject(startUpSettings, "pvLowerStart", core0params.startupSettings.pvLowerStart);
        }
        if (updateParams.configurationParam.pvUpperStart) {
            cJSON_AddNumberToObject(startUpSettings, "pvUpperStart", core0params.startupSettings.pvUpperStart);
        }
        if (updateParams.configurationParam.residualCurrentScale) {
            cJSON_AddNumberToObject(startUpSettings, "residualCurrentTripMultiplier", round_to_2dp(core0params.startupSettings.residualCurrentTripMultiplier));
        }
        if (updateParams.configurationParam.risoPUpper) {
            cJSON_AddNumberToObject(startUpSettings, "imdResistance1", round_to_2dp(core0params.startupSettings.Risop));
        }
        if (updateParams.configurationParam.risoNUpper) {
            cJSON_AddNumberToObject(startUpSettings, "imdResistance2", round_to_2dp(core0params.startupSettings.Rison));
        }
    }

    cJSON *tripSettings = NULL;
    if (updateParams.configurationParam.pvOvervoltage ||
        updateParams.configurationParam.dcLinkOvervoltage ||
        updateParams.configurationParam.gridUndervoltage ||
        updateParams.configurationParam.gridOvervoltage ||
        updateParams.configurationParam.gridLowerFreq ||
        updateParams.configurationParam.gridUpperFreq ||
        updateParams.configurationParam.pvSwOvercurrent ||
        updateParams.configurationParam.pvHwOvercurrent ||
        updateParams.configurationParam.gridSwOvercurrent ||
        updateParams.configurationParam.gridHwOvercurrent ||
        updateParams.configurationParam.pvInductorThermalTrip ||
        updateParams.configurationParam.heatsinkThermalTrip ||
        updateParams.configurationParam.gridInductorThermalTrip ||
        updateParams.configurationParam.pvLowPowerTrip) {
        tripSettings = cJSON_CreateObject();
        if (tripSettings == NULL) {
            ESP_LOGE(MQTT_TAG, "Failed to create tripSettings object");
            cJSON_Delete(json);
            return;
        }
        cJSON_AddItemToObject(json, "tripSettings", tripSettings);

        if (updateParams.configurationParam.pvOvervoltage) {
            cJSON_AddNumberToObject(tripSettings, "pvOverVoltage", core0params.tripSettings.pvOverVoltage);
        }
        if (updateParams.configurationParam.dcLinkOvervoltage) {
            cJSON_AddNumberToObject(tripSettings, "dcLinkOverVoltage", core0params.tripSettings.dcLinkOverVoltage);
        }
        if (updateParams.configurationParam.gridUndervoltage) {
            cJSON_AddNumberToObject(tripSettings, "gridUnderVoltage", core0params.tripSettings.gridUnderVoltage);
        }
        if (updateParams.configurationParam.gridOvervoltage) {
            cJSON_AddNumberToObject(tripSettings, "gridOverVoltage", core0params.tripSettings.gridUpperVoltage);
        }
        if (updateParams.configurationParam.gridLowerFreq) {
            cJSON_AddNumberToObject(tripSettings, "gridUnderFrequency", round_to_2dp(core0params.tripSettings.gridLowerFrequency));
        }
        if (updateParams.configurationParam.gridUpperFreq) {
            cJSON_AddNumberToObject(tripSettings, "gridOverFrequency", round_to_2dp(core0params.tripSettings.gridUpperFrequency));
        }
        if (updateParams.configurationParam.pvSwOvercurrent) {
            cJSON_AddNumberToObject(tripSettings, "pvSoftwareOverCurrent", core0params.tripSettings.pvSoftwareOverCurrent);
        }
        if (updateParams.configurationParam.pvHwOvercurrent) {
            cJSON_AddNumberToObject(tripSettings, "pvHardwareOverCurrent", core0params.tripSettings.pvHardwareOverCurrent);
        }
        if (updateParams.configurationParam.gridSwOvercurrent) {
            cJSON_AddNumberToObject(tripSettings, "gridSoftwareOverCurrent", core0params.tripSettings.gridSoftwareOverCurrent);
        }
        if (updateParams.configurationParam.gridHwOvercurrent) {
            cJSON_AddNumberToObject(tripSettings, "gridHardwareOverCurrent", core0params.tripSettings.gridHardwareOverCurrent);
        }
        if (updateParams.configurationParam.pvInductorThermalTrip) {
            cJSON_AddNumberToObject(tripSettings, "pvIndThermalTrip", core0params.tripSettings.pvInductorThermalTrip);
        }
        if (updateParams.configurationParam.heatsinkThermalTrip) {
            cJSON_AddNumberToObject(tripSettings, "heatSinkThermalTrip", core0params.tripSettings.heatSinkThermalTrip);
        }
        if (updateParams.configurationParam.gridInductorThermalTrip) {
            cJSON_AddNumberToObject(tripSettings, "gridIndThermalTrip", core0params.tripSettings.gridInductorThermalTrip);
        }

        if (updateParams.configurationParam.pvLowPowerTrip) {
            cJSON_AddNumberToObject(tripSettings, "pvLowPowerTrip", core0params.tripSettings.pvLowPowerTrip);
        }
    }

    cJSON *inverterModeSettings = NULL;
    if(updateParams.configurationParam.inverterMode ||
        updateParams.configurationParam.activePowerControl ||
        updateParams.configurationParam.reactivePowerControl ||
        updateParams.configurationParam.fixedPowerFactor || 
        updateParams.configurationParam.fixedPFType
    ){
        inverterModeSettings = cJSON_CreateObject();
        if (inverterModeSettings == NULL) {
            ESP_LOGE(MQTT_TAG, "Failed to create inverterModeSettings object");
            cJSON_Delete(json);
            return;
        }
        cJSON_AddItemToObject(json, "inverterModeSettings", inverterModeSettings);  
        if (updateParams.configurationParam.inverterMode) {
            cJSON_AddNumberToObject(inverterModeSettings, "inverterMode", core0params.generalConfig.inverterMode);
        }
        if (updateParams.configurationParam.activePowerControl) {
            cJSON_AddNumberToObject(inverterModeSettings, "activePowerControl", core0params.generalConfig.activePowerControl);
        }
        if (updateParams.configurationParam.reactivePowerControl) {
            cJSON_AddNumberToObject(inverterModeSettings, "reactivePowerControl", core0params.generalConfig.reactivePowerControl);
        }
        if (updateParams.configurationParam.fixedPowerFactor) {
            cJSON_AddNumberToObject(inverterModeSettings, "fixedPowerFactor", round_to_2dp(core0params.generalConfig.fixedPowerFactor));
        }
        if (updateParams.configurationParam.fixedPFType) {
            cJSON_AddNumberToObject(inverterModeSettings, "fixedPowerFactorType", core0params.generalConfig.fixedPFType);
        }
    }

    if (updateParams.configurationParam.rcmuTrip) {
        cJSON_AddNumberToObject(json, "rcmuTrip", core0params.tripSettings.rcmuTripControl);
    }
    if (updateParams.configurationParam.restartTimer) {
        cJSON_AddNumberToObject(json, "restartTimer", core0params.tripSettings.restartTimer);
    }
    if (updateParams.configurationParam.numOfPhases) {
        cJSON_AddNumberToObject(json, "numOfPhases", core0params.generalConfig.noOfPhases);
    }
    if (updateParams.configurationParam.inverterRatedPower) {
        cJSON_AddNumberToObject(json, "ratedPowerInverter", core0params.generalConfig.ratedPower);
    }
    if (updateParams.configurationParam.numMpptTrackers) {
        cJSON_AddNumberToObject(json, "numOfMPPTTrackers", core0params.generalConfig.noOfMPPTTrackers);
    }
    if (updateParams.configurationParam.mpptMode) {
        cJSON_AddNumberToObject(json, "mpptMode", core0params.generalConfig.mpptMode);
    }
    if (updateParams.configurationParam.inverterOnOff) {
        cJSON_AddNumberToObject(json, "inverterOnOffSetting", core0params.generalConfig.inverterOnOffCommand);
    }
    if (updateParams.configurationParam.zeroExportControl) {
        cJSON_AddNumberToObject(json, "zeroExportControl", core0params.generalConfig.zecControl);
    }

    cJSON *calSettings = NULL;
    if (updateParams.configurationParam.pvVoltageOffset ||
        updateParams.configurationParam.pvCurrentOffset ||
        updateParams.configurationParam.dcVoltageOffset ||
        updateParams.configurationParam.dcPosVoltageOffset ||
        updateParams.configurationParam.dcNegVoltageOffset ||
        updateParams.configurationParam.residualCurrentOffset ||
        updateParams.configurationParam.pvVoltageScale ||
        updateParams.configurationParam.pvCurrentScale ||
        updateParams.configurationParam.dcLinkVoltageScale ||
        updateParams.configurationParam.dcLinkPosVoltageScale ||
        updateParams.configurationParam.dcLinkNegVoltageScale ||
        updateParams.configurationParam.gridVoltageScale ||
        updateParams.configurationParam.gridCurrentScale ||
        updateParams.configurationParam.zecCurrentScale) {
        calSettings = cJSON_CreateObject();
        if (calSettings == NULL) {
            ESP_LOGE(MQTT_TAG, "Failed to create calSettings object");
            cJSON_Delete(json);
            return;
        }
        cJSON_AddItemToObject(json, "calibration", calSettings);

        if (updateParams.configurationParam.pvVoltageOffset) {
            cJSON_AddNumberToObject(calSettings, "vpvOffset", core0params.calSettings.pvVoltageOffset);
        }
        if (updateParams.configurationParam.pvCurrentOffset) {
            cJSON_AddNumberToObject(calSettings, "ipvOffset", round_to_2dp(core0params.calSettings.pvCurrentOffset));
        }
        if (updateParams.configurationParam.dcVoltageOffset) {
            cJSON_AddNumberToObject(calSettings, "dcLinkVoltageOffset", core0params.calSettings.dcVoltageOffset);
        }
        if (updateParams.configurationParam.dcPosVoltageOffset) {
            cJSON_AddNumberToObject(calSettings, "vdcpOffset", core0params.calSettings.positiveDcVoltageOffset);
        }
        if (updateParams.configurationParam.dcNegVoltageOffset) {
            cJSON_AddNumberToObject(calSettings, "vdcnOffset", core0params.calSettings.negativeDcVoltageOffset);
        }
        if (updateParams.configurationParam.residualCurrentOffset) {
            cJSON_AddNumberToObject(calSettings, "residualCurrentOffset", round_to_2dp(core0params.calSettings.residualCurrentOffset));
        }
        if (updateParams.configurationParam.pvVoltageScale) {
            cJSON_AddNumberToObject(calSettings, "vpvMultiplier", round_to_2dp(core0params.calSettings.pvVoltageMultiplier));
        }
        if (updateParams.configurationParam.pvCurrentScale) {
            cJSON_AddNumberToObject(calSettings, "ipvMultiplier", round_to_2dp(core0params.calSettings.pvCurrentMultiplier));
        }
        if (updateParams.configurationParam.dcLinkVoltageScale) {
            cJSON_AddNumberToObject(calSettings, "dcLinkVoltageMultiplier", round_to_2dp(core0params.calSettings.dcLinkVoltageMultiplier));
        }
        if (updateParams.configurationParam.dcLinkPosVoltageScale) {
            cJSON_AddNumberToObject(calSettings, "vdcpMultiplier", round_to_2dp(core0params.calSettings.positiveDcLinkVoltageMultiplier));
        }
        if (updateParams.configurationParam.dcLinkNegVoltageScale) {
            cJSON_AddNumberToObject(calSettings, "vdcnMultiplier", round_to_2dp(core0params.calSettings.negativeDcLinkVoltageMultiplier));
        }
        if (updateParams.configurationParam.gridVoltageScale) {
            cJSON_AddNumberToObject(calSettings, "gridVoltageMultiplier", round_to_2dp(core0params.calSettings.gridVoltageMultiplier));
        }
        if (updateParams.configurationParam.gridCurrentScale) {
            cJSON_AddNumberToObject(calSettings, "gridCurrentMultiplier", round_to_2dp(core0params.calSettings.gridCurrentMultiplier));
        }
        if (updateParams.configurationParam.zecCurrentScale) {
            cJSON_AddNumberToObject(calSettings, "zecCurrentMultiplier", round_to_2dp(core0params.calSettings.zecCurrentMultiplier));
        }
    }

    char *jsonString = create_json_call_string("InverterConfigurationData", json);
    if (jsonString) {
        // Print the JSON string
        // ESP_LOGI(MQTT_TAG,"InverterConfigurationData Message");
        // ESP_LOGI(MQTT_TAG,"%s\n", jsonString);
        free(jsonString);
        jsonString = NULL;
    }

    if(updateParams.count > 0 && updateParams.source == 0){
        // At bootup
        initialize_updateParams();  
        sendFirstTimeMQTTCfgData = false;
    }
}