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



void create_inverter_periodic_data_request() {
    // Create root JSON object
    cJSON *json = cJSON_CreateObject();
    if (json == NULL) {
        ESP_LOGE(MQTT_TAG, "Failed to allocate memory for JSON object");
        return;
    }

    // Add timestamp
    char *timestamp = get_current_timestamp();
    if (timestamp != NULL) {
        cJSON_AddStringToObject(json, "timestamp", timestamp);
        free(timestamp);
    } else {
        ESP_LOGE(MQTT_TAG, "Failed to get timestamp");
    }

    if(pecParams.canComm == 1){
        cJSON *inverterData = cJSON_CreateObject();
        if(inverterData == NULL){
            ESP_LOGE(MQTT_TAG, "Failed to create inverterData object");
            cJSON_Delete(json);
            return;
        }
        cJSON_AddItemToObject(json, "inverterData", inverterData);
        cJSON_AddNumberToObject(inverterData, "gridStatus", pecParams.phaseIndependentData.gridStatus);
        cJSON_AddNumberToObject(inverterData, "pvStatus", pecParams.phaseIndependentData.pvStatus);
        cJSON_AddNumberToObject(inverterData, "inverterOn", pecParams.phaseIndependentData.inverterStatus);
        cJSON_AddNumberToObject(inverterData, "faultCode", pecParams.phaseIndependentData.inverterFault);

        // Create arrays for grid measurements
        cJSON *gridVoltages = cJSON_CreateArray();
        if (gridVoltages == NULL) {
            ESP_LOGE(MQTT_TAG, "Failed to create gridVoltages array");
            cJSON_Delete(json);
            return;
        }
        cJSON_AddItemToObject(inverterData, "gridVoltages", gridVoltages);
        uint8_t phases = 0;
        if(core0params.generalConfig.noOfPhases)
            phases = 3;
        else
            phases = 1; // Default to 1 phase if not specified
        for (int i = 0; i < phases; i++) {
            cJSON *number = cJSON_CreateNumber(round_to_2dp(pecParams.gridVoltages[i]));
            if (number == NULL) {
                ESP_LOGE(MQTT_TAG, "Failed to create number for gridVoltages[%d]", i);
                cJSON_Delete(json);
                return;
            }
            cJSON_AddItemToArray(gridVoltages, number);
        }

        cJSON *gridCurrents = cJSON_CreateArray();
        if (gridCurrents == NULL) {
            ESP_LOGE(MQTT_TAG, "Failed to create gridCurrents array");
            cJSON_Delete(json);
            return;
        }
        cJSON_AddItemToObject(inverterData, "gridCurrents", gridCurrents);
        for (int i = 0; i < phases; i++) {
            cJSON *number = cJSON_CreateNumber(round_to_2dp(pecParams.gridCurrents[i]));
            if (number == NULL) {
                ESP_LOGE(MQTT_TAG, "Failed to create number for gridCurrents[%d]", i);
                cJSON_Delete(json);
                return;
            }
            cJSON_AddItemToArray(gridCurrents, number);
        }

        cJSON *gridFrequencies = cJSON_CreateArray();
        if (gridFrequencies == NULL) {
            ESP_LOGE(MQTT_TAG, "Failed to create gridFrequencies array");
            cJSON_Delete(json);
            return;
        }
        cJSON_AddItemToObject(inverterData, "gridFrequencies", gridFrequencies);
        for (int i = 0; i < phases; i++) {
            cJSON *number = cJSON_CreateNumber(round_to_2dp(pecParams.gridFrequencies[i]));
            if (number == NULL) {
                ESP_LOGE(MQTT_TAG, "Failed to create number for gridFrequencies[%d]", i);
                cJSON_Delete(json);
                return;
            }
            cJSON_AddItemToArray(gridFrequencies, number);
        }

        
        cJSON *iLoad = cJSON_CreateArray();
        if (iLoad == NULL) {
            ESP_LOGE(MQTT_TAG, "Failed to create gridFrequencies array");
            cJSON_Delete(json);
            return;
        }
        cJSON_AddItemToObject(inverterData, "loadCurrent", iLoad);
        for (int i = 0; i < phases; i++) {
            cJSON *number = cJSON_CreateNumber(round_to_2dp(pecParams.iLoad[i]));
            if (number == NULL) {
                ESP_LOGE(MQTT_TAG, "Failed to create number for iLoad[%d]", i);
                cJSON_Delete(json);
                return;
            }
            cJSON_AddItemToArray(iLoad, number);
        }
        // Add power measurements
        cJSON_AddNumberToObject(inverterData, "solarPower", round_to_2dp(pecParams.solarPower));
        cJSON_AddNumberToObject(inverterData, "gridPower", round_to_2dp(pecParams.gridPower));
        cJSON_AddNumberToObject(inverterData, "reactivePower", round_to_2dp(pecParams.reactivePower));

        // Add DC measurements
        cJSON_AddNumberToObject(inverterData, "dcLinkVoltage", round_to_2dp(pecParams.dcLinkVoltage));
        cJSON_AddNumberToObject(inverterData, "residualCurrent", round_to_2dp(pecParams.residualCurrent));

        if(core0params.generalConfig.noOfPhases == THREE_PHASE){
            cJSON_AddNumberToObject(inverterData, "vdcp", round_to_2dp(pecParams.vdcp));
            cJSON_AddNumberToObject(inverterData, "vdcn", round_to_2dp(pecParams.vdcn));
        }
        
        // Add temperatures
        cJSON_AddNumberToObject(inverterData, "heatSinkTemperature", round_to_2dp(pecParams.tempHeatSink));
        cJSON_AddNumberToObject(inverterData, "gridInductorTemperature", round_to_2dp(pecParams.tempGridInd));
        cJSON_AddNumberToObject(inverterData, "pvInductorTemperature", round_to_2dp(pecParams.tempPVInd));

        // Add energy data
        cJSON_AddNumberToObject(inverterData, "dailyEnergy", round_to_2dp(energy.daily));
        cJSON_AddNumberToObject(inverterData, "monthlyEnergy", round_to_2dp(energy.monthly));
         cJSON_AddNumberToObject(inverterData, "yearlyEnergy", round_to_2dp(energy.yearly));

        // Add IMD resistances
        cJSON_AddNumberToObject(inverterData, "rIsoP", round_to_2dp(pecParams.Risop));
        cJSON_AddNumberToObject(inverterData, "rIsoN", round_to_2dp(pecParams.Rison));



        // Create arrays for PV measurements
        cJSON *vpv = cJSON_CreateArray();
        if (vpv == NULL) {
            ESP_LOGE(MQTT_TAG, "Failed to create vpv array");
            cJSON_Delete(json);
            return;
        }
        cJSON_AddItemToObject(inverterData, "vpv", vpv);
        for (int i = 0; i < core0params.generalConfig.noOfMPPTTrackers; i++) {
            cJSON *number = cJSON_CreateNumber(round_to_2dp(pecParams.vpv[i]));
            if (number == NULL) {
                ESP_LOGE(MQTT_TAG, "Failed to create number for vpv[%d]", i);
                cJSON_Delete(json);
                return;
            }
            cJSON_AddItemToArray(vpv, number);
        }

        // Create ipv array manually
        cJSON *ipv = cJSON_CreateArray();
        if (ipv == NULL) {
            ESP_LOGE(MQTT_TAG, "Failed to create ipv array");
            cJSON_Delete(json);
            return;
        }
        cJSON_AddItemToObject(inverterData, "ipv", ipv);
        for (int i = 0; i < core0params.generalConfig.noOfMPPTTrackers; i++) {
            cJSON *number = cJSON_CreateNumber(round_to_2dp(pecParams.ipv[i]));
            if (number == NULL) {
                ESP_LOGE(MQTT_TAG, "Failed to create number for ipv[%d]", i);
                cJSON_Delete(json);
                return;
            }
            cJSON_AddItemToArray(ipv, number);
        }
    }

    cJSON_AddNumberToObject(json, "canComm", pecParams.canComm);

    // Serialize JSON with a 4096-byte buffer (matching create_configuration_data_request)
    char *jsonPayload = cJSON_PrintBuffered(json, 4096 , 0);
    if (jsonPayload == NULL) {
        ESP_LOGE(MQTT_TAG, "Failed to serialize payload");
        cJSON_Delete(json);
        return;
    }

    // ESP_LOGI(MQTT_TAG, "SENDING Payload: %s", jsonPayload);
    free(jsonPayload);

    // Create JSON array using create_json_call_string
    char *jsonString = create_json_call_string("InverterPeriodicData", json);
    if (jsonString) {
        // Print the JSON string
        // ESP_LOGI(MQTT_TAG,"InverterPeriodicData Message");
        // ESP_LOGI(MQTT_TAG,"%s\n", jsonString);
        free(jsonString);
        jsonString = NULL;
    }
}

