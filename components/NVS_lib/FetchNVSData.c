#include "stdlib.h"
#include "../../main/main.h"
#include "nvs_flash.h"
#include "esp_log.h"
#include "string.h"
#include "time.h"
#include "../components/MQTT_lib/MQTT/MQTT.h"


void erase_nvs(){
    esp_err_t err = nvs_flash_erase(); // Erase the NVS partition
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "NVS erased successfully.");
    } else {
        ESP_LOGE(NVS_TAG, "Failed to erase NVS: %s", esp_err_to_name(err));
    }
}

void fetch_energy_related_keys_from_cfg(){
    nvs_handle_t nvs_handle;
    esp_err_t err;
    bool create_database_with_default_values = false;
    size_t size;
    uint8_t temp = 0;
    // Open NVS handle
    err = nvs_open(CONFIGURATIONS, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGI(NVS_TAG,"Error (%s) opening NVS handle!\n", esp_err_to_name(err));
        return;
    }

    // Fetch install date
    err = nvs_get_u8(nvs_handle, INSTALL_DATE, &energy.install_date);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "InstallDate: %d", energy.install_date);
    } else {
        ESP_LOGI(NVS_TAG, "InstallDate not found or error: %s", esp_err_to_name(err));
        create_database_with_default_values = true;
    }
    // Fetch install month
    err = nvs_get_u8(nvs_handle, INSTALL_MONTH, &energy.install_month);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "InstallMonth: %d", energy.install_month);
    } else {
        ESP_LOGI(NVS_TAG, "InstallMonth not found or error: %s", esp_err_to_name(err));
        create_database_with_default_values = true;
    }
    // Fetch install year
    err = nvs_get_u16(nvs_handle, INSTALL_YEAR, &energy.install_year);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "InstallYear: %d", energy.install_year);
    } else {
        ESP_LOGI(NVS_TAG, "InstallYear not found or error: %s", esp_err_to_name(err));
        create_database_with_default_values = true;
    }

    // Fetch create energy database if it does not exist
    err = nvs_get_u8(nvs_handle, ENERGY_DB_CRETAED, &flag.energy_database_created);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "EnergyDatabaseCreated: %d", flag.energy_database_created);
    } else {
        ESP_LOGI(NVS_TAG, "EnergyDatabaseCreated not found or error: %s", esp_err_to_name(err));
        // If the database is not created, create it
    }
   
    // Fetch energy database created flag
    if(flag.energy_database_created == 0) {
        flag.energy_database_created = 1;
        if(create_database_with_default_values){
            energy.install_date = DEFAULT_INSTALL_DATE;
            energy.install_month = DEFAULT_INSTALL_MONTH;
            energy.install_year = DEFAULT_INSTALL_YEAR;
        }
        ESP_LOGI(NVS_TAG, "Creating energy database with default values.");
        nvs_set_u8(nvs_handle, INSTALL_DATE, energy.install_date);
        nvs_set_u8(nvs_handle, INSTALL_MONTH, energy.install_month);
        nvs_set_u16(nvs_handle, INSTALL_YEAR, energy.install_year);
        nvs_set_u8(nvs_handle, ENERGY_DB_CRETAED, flag.energy_database_created);
        
        create_database_with_default_values = false;
        nvs_commit(nvs_handle);
        // If the energy database is not created, create it
        create_energy_database();
    } else {
        ESP_LOGI(NVS_TAG, "Energy database already created.");
    }

    nvs_close(nvs_handle);
}

void fetch_keys_from_cfg_namespace(){
    nvs_handle_t nvs_handle;
    esp_err_t err;
    bool create_database_with_default_values = false;
    size_t size;
    uint8_t temp = 0;
    // Open NVS handle
    err = nvs_open(CONFIGURATIONS, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGI(NVS_TAG,"Error (%s) opening NVS handle!\n", esp_err_to_name(err));
        return;
    }

    //**********************************************************************************/
    //*********************** Code added for Configuration*****************************/
    // General Config
    err = nvs_get_u8(nvs_handle, NVS_KEY_GEN_PHASES, &temp);
    if (err == ESP_OK) {
        core0params.generalConfig.noOfPhases = temp;
        ESP_LOGI(NVS_TAG, "NoOfPhases: %d", temp);
    } else {
        ESP_LOGI(NVS_TAG, "NoOfPhases not found: %s", esp_err_to_name(err));
    }

    err = nvs_get_u8(nvs_handle, NVS_KEY_GEN_PF_TYPE, &temp);
    if (err == ESP_OK) {
        core0params.generalConfig.fixedPFType = temp;
        ESP_LOGI(NVS_TAG, "FPF Type: %d", temp);
    } else {
        ESP_LOGI(NVS_TAG, "FPF Type not found: %s", esp_err_to_name(err));
    }

    err = nvs_get_u32(nvs_handle, NVS_KEY_GEN_PWR, &core0params.generalConfig.ratedPower);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "RatedPower: %lu", core0params.generalConfig.ratedPower);
    } else {
        ESP_LOGI(NVS_TAG, "RatedPower not found: %s", esp_err_to_name(err));
    }

    err = nvs_get_u8(nvs_handle, NVS_KEY_GEN_MPPT, &core0params.generalConfig.noOfMPPTTrackers);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "MPPTTrackers: %d", core0params.generalConfig.noOfMPPTTrackers);
    } else {
        ESP_LOGI(NVS_TAG, "MPPTTrackers not found: %s", esp_err_to_name(err));
    }

    err = nvs_get_u8(nvs_handle, NVS_KEY_GEN_MODE, &core0params.generalConfig.inverterMode);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "InverterMode: %d", core0params.generalConfig.inverterMode);
    } else {
        ESP_LOGI(NVS_TAG, "InverterMode not found: %s", esp_err_to_name(err));
    }

    err = nvs_get_u8(nvs_handle, NVS_KEY_GEN_MPPTMODE, &temp);
    if (err == ESP_OK) {
        core0params.generalConfig.mpptMode = temp & 0x0F; // mask to keep only lower 4 bits
        ESP_LOGI(NVS_TAG, "MPPTMode: %d", core0params.generalConfig.mpptMode);
    } else {
        ESP_LOGI(NVS_TAG, "MPPTMode not found: %s", esp_err_to_name(err));
    }

    err = nvs_get_u8(nvs_handle, NVS_KEY_GEN_ONOFF, &temp);
    if (err == ESP_OK) {
        core0params.generalConfig.inverterOnOffCommand = temp & 0x01;  // Only use the LSB
        ESP_LOGI(NVS_TAG, "InverterOnOffCmd: %d", core0params.generalConfig.inverterOnOffCommand);
    } else {
        ESP_LOGI(NVS_TAG, "InverterOnOffCmd not found: %s", esp_err_to_name(err));
    }

    err = nvs_get_u8(nvs_handle, NVS_KEY_GEN_ZEC, &temp);
    if (err == ESP_OK) {
        core0params.generalConfig.zecControl = temp & 0x01;  // extract only bit 0
        ESP_LOGI(NVS_TAG, "ZecControl: %d", core0params.generalConfig.zecControl);
    } else {
        ESP_LOGI(NVS_TAG, "ZecControl not found: %s", esp_err_to_name(err));
    }

    err = nvs_get_u32(nvs_handle, NVS_KEY_GEN_APWR, &core0params.generalConfig.activePowerControl);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "ActivePowerCtrl: %lu", core0params.generalConfig.activePowerControl);
    } else {
        ESP_LOGI(NVS_TAG, "ActivePowerCtrl not found: %s", esp_err_to_name(err));
    }

    err = nvs_get_i32(nvs_handle, NVS_KEY_GEN_RPWR, &core0params.generalConfig.reactivePowerControl);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "ReactivePowerCtrl: %" PRId32, core0params.generalConfig.reactivePowerControl);
    } else {
        ESP_LOGI(NVS_TAG, "ReactivePowerCtrl not found: %s", esp_err_to_name(err));
    }

    size = sizeof(core0params.generalConfig.fixedPowerFactor);
    err = nvs_get_blob(nvs_handle, NVS_KEY_GEN_PF, &core0params.generalConfig.fixedPowerFactor, &size);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "FixedPowerFactor: %.2f", core0params.generalConfig.fixedPowerFactor);
    } else {
        ESP_LOGI(NVS_TAG, "FixedPowerFactor not found: %s", esp_err_to_name(err));
    }

    // Startup Settings
    // Fetch pvLowerStart (uint8_t)
    err = nvs_get_u8(nvs_handle, NVS_KEY_STRT_PV_L, &core0params.startupSettings.pvLowerStart);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "pvLowerStart: %d", core0params.startupSettings.pvLowerStart);
    } else {
        ESP_LOGI(NVS_TAG, "pvLowerStart not found or error: %s", esp_err_to_name(err));
    }

    // Fetch pvUpperStart (uint16_t)
    err = nvs_get_u16(nvs_handle, NVS_KEY_STRT_PV_U, &core0params.startupSettings.pvUpperStart);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "pvUpperStart: %d", core0params.startupSettings.pvUpperStart);
    } else {
        ESP_LOGI(NVS_TAG, "pvUpperStart not found or error: %s", esp_err_to_name(err));
    }

    // Fetch gridLowerStart (uint8_t)
    err = nvs_get_u8(nvs_handle, NVS_KEY_STRT_GRD_L, &core0params.startupSettings.gridLowerStart);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "gridLowerStart: %d", core0params.startupSettings.gridLowerStart);
    } else {
        ESP_LOGI(NVS_TAG, "gridLowerStart not found or error: %s", esp_err_to_name(err));
    }

    // Fetch gridUpperStart (uint16_t)
    err = nvs_get_u16(nvs_handle, NVS_KEY_STRT_GRD_U, &core0params.startupSettings.gridUpperStart);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "gridUpperStart: %d", core0params.startupSettings.gridUpperStart);
    } else {
        ESP_LOGI(NVS_TAG, "gridUpperStart not found or error: %s", esp_err_to_name(err));
    }

    // Fetch residualCurrentTripMultiplier (float)
    size = sizeof(core0params.startupSettings.residualCurrentTripMultiplier);
    err = nvs_get_blob(nvs_handle, NVS_KEY_STRT_RCMULT, &core0params.startupSettings.residualCurrentTripMultiplier, &size);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "residualCurrentTripMultiplier: %.3f", core0params.startupSettings.residualCurrentTripMultiplier);
    } else {
        ESP_LOGI(NVS_TAG, "residualCurrentTripMultiplier not found or error: %s", esp_err_to_name(err));
    }

    // Fetch Risop (float)
    size = sizeof(core0params.startupSettings.Risop);
    err = nvs_get_blob(nvs_handle, NVS_KEY_STRT_RISOP, &core0params.startupSettings.Risop, &size);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "Risop: %.3f", core0params.startupSettings.Risop);
    } else {
        ESP_LOGI(NVS_TAG, "Risop not found or error: %s", esp_err_to_name(err));
    }

    // Fetch Rison (float)
    size = sizeof(core0params.startupSettings.Rison);
    err = nvs_get_blob(nvs_handle, NVS_KEY_STRT_RISON, &core0params.startupSettings.Rison, &size);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "Rison: %.3f", core0params.startupSettings.Rison);
    } else {
        ESP_LOGI(NVS_TAG, "Rison not found or error: %s", esp_err_to_name(err));
    }

    // Trip Settings
    // pvOverVoltage (uint16_t)
    err = nvs_get_u16(nvs_handle, NVS_KEY_TRP_PV_OV, &core0params.tripSettings.pvOverVoltage);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "pvOverVoltage: %d", core0params.tripSettings.pvOverVoltage);
    } else {
        ESP_LOGI(NVS_TAG, "pvOverVoltage not found or error: %s", esp_err_to_name(err));
    }

    // dcLinkOverVoltage (uint16_t)
    err = nvs_get_u16(nvs_handle, NVS_KEY_TRP_DC_OV, &core0params.tripSettings.dcLinkOverVoltage);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "dcLinkOverVoltage: %d", core0params.tripSettings.dcLinkOverVoltage);
    } else {
        ESP_LOGI(NVS_TAG, "dcLinkOverVoltage not found or error: %s", esp_err_to_name(err));
    }

    // gridUnderVoltage (uint8_t)
    err = nvs_get_u8(nvs_handle, NVS_KEY_TRP_GRD_UV, &core0params.tripSettings.gridUnderVoltage);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "gridUnderVoltage: %d", core0params.tripSettings.gridUnderVoltage);
    } else {
        ESP_LOGI(NVS_TAG, "gridUnderVoltage not found or error: %s", esp_err_to_name(err));
    }

    // gridUpperVoltage (uint16_t)
    err = nvs_get_u16(nvs_handle, NVS_KEY_TRP_GRD_OV, &core0params.tripSettings.gridUpperVoltage);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "gridUpperVoltage: %d", core0params.tripSettings.gridUpperVoltage);
    } else {
        ESP_LOGI(NVS_TAG, "gridUpperVoltage not found or error: %s", esp_err_to_name(err));
    }

    // gridLowerFrequency (float)
    size = sizeof(core0params.tripSettings.gridLowerFrequency);
    err = nvs_get_blob(nvs_handle, NVS_KEY_TRP_GRD_FL, &core0params.tripSettings.gridLowerFrequency, &size);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "gridLowerFrequency: %.2f", core0params.tripSettings.gridLowerFrequency);
    } else {
        ESP_LOGI(NVS_TAG, "gridLowerFrequency not found or error: %s", esp_err_to_name(err));
    }

    // gridUpperFrequency (float)
    size = sizeof(core0params.tripSettings.gridUpperFrequency);
    err = nvs_get_blob(nvs_handle, NVS_KEY_TRP_GRD_FH, &core0params.tripSettings.gridUpperFrequency, &size);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "gridUpperFrequency: %.2f", core0params.tripSettings.gridUpperFrequency);
    } else {
        ESP_LOGI(NVS_TAG, "gridUpperFrequency not found or error: %s", esp_err_to_name(err));
    }

    // pvSoftwareOverCurrent (uint8_t)
    err = nvs_get_u8(nvs_handle, NVS_KEY_TRP_PV_SW_OC, &core0params.tripSettings.pvSoftwareOverCurrent);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "pvSoftwareOverCurrent: %d", core0params.tripSettings.pvSoftwareOverCurrent);
    } else {
        ESP_LOGI(NVS_TAG, "pvSoftwareOverCurrent not found or error: %s", esp_err_to_name(err));
    }

    // pvHardwareOverCurrent (uint8_t)
    err = nvs_get_u8(nvs_handle, NVS_KEY_TRP_PV_HW_OC, &core0params.tripSettings.pvHardwareOverCurrent);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "pvHardwareOverCurrent: %d", core0params.tripSettings.pvHardwareOverCurrent);
    } else {
        ESP_LOGI(NVS_TAG, "pvHardwareOverCurrent not found or error: %s", esp_err_to_name(err));
    }

    // gridSoftwareOverCurrent (uint8_t)
    err = nvs_get_u8(nvs_handle, NVS_KEY_TRP_GRD_SW_OC, &core0params.tripSettings.gridSoftwareOverCurrent);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "gridSoftwareOverCurrent: %d", core0params.tripSettings.gridSoftwareOverCurrent);
    } else {
        ESP_LOGI(NVS_TAG, "gridSoftwareOverCurrent not found or error: %s", esp_err_to_name(err));
    }

    // gridHardwareOverCurrent (uint8_t)
    err = nvs_get_u8(nvs_handle, NVS_KEY_TRP_GRD_HW_OC, &core0params.tripSettings.gridHardwareOverCurrent);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "gridHardwareOverCurrent: %d", core0params.tripSettings.gridHardwareOverCurrent);
    } else {
        ESP_LOGI(NVS_TAG, "gridHardwareOverCurrent not found or error: %s", esp_err_to_name(err));
    }

    // pvInductorThermalTrip (uint8_t)
    err = nvs_get_u8(nvs_handle, NVS_KEY_TRP_PV_TMP, &core0params.tripSettings.pvInductorThermalTrip);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "pvInductorThermalTrip: %d", core0params.tripSettings.pvInductorThermalTrip);
    } else {
        ESP_LOGI(NVS_TAG, "pvInductorThermalTrip not found or error: %s", esp_err_to_name(err));
    }

    // heatSinkThermalTrip (uint8_t)
    err = nvs_get_u8(nvs_handle, NVS_KEY_TRP_HS_TMP, &core0params.tripSettings.heatSinkThermalTrip);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "heatSinkThermalTrip: %d", core0params.tripSettings.heatSinkThermalTrip);
    } else {
        ESP_LOGI(NVS_TAG, "heatSinkThermalTrip not found or error: %s", esp_err_to_name(err));
    }

    // gridInductorThermalTrip (uint8_t)
    err = nvs_get_u8(nvs_handle, NVS_KEY_TRP_GRD_TMP, &core0params.tripSettings.gridInductorThermalTrip);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "gridInductorThermalTrip: %d", core0params.tripSettings.gridInductorThermalTrip);
    } else {
        ESP_LOGI(NVS_TAG, "gridInductorThermalTrip not found or error: %s", esp_err_to_name(err));
    }

    // restartTimer (uint16_t)
    err = nvs_get_u16(nvs_handle, NVS_KEY_TRP_RST_TM, &core0params.tripSettings.restartTimer);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "restartTimer: %d", core0params.tripSettings.restartTimer);
    } else {
        ESP_LOGI(NVS_TAG, "restartTimer not found or error: %s", esp_err_to_name(err));
    }

    // rcmuTripControl (uint8_t:1)
    err = nvs_get_u8(nvs_handle, NVS_KEY_TRP_RCMU, &temp);
    if (err == ESP_OK) {
        core0params.tripSettings.rcmuTripControl = temp ? 1 : 0;
        ESP_LOGI(NVS_TAG, "rcmuTripControl: %d", core0params.tripSettings.rcmuTripControl);
    } else {
        ESP_LOGI(NVS_TAG, "rcmuTripControl not found or error: %s", esp_err_to_name(err));
    }

    // pvLowPowerTrip (uint32_t)
    err = nvs_get_u32(nvs_handle, NVS_KEY_TRP_PV_LP, &core0params.tripSettings.pvLowPowerTrip);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "pvLowPowerTrip: %lu", core0params.tripSettings.pvLowPowerTrip);
    } else {
        ESP_LOGI(NVS_TAG, "pvLowPowerTrip not found or error: %s", esp_err_to_name(err));
    }

    // 4. Calibration Settings
    // CAL_PVVOFF - int8_t
    err = nvs_get_i8(nvs_handle, NVS_KEY_CAL_PVVOFF, &core0params.calSettings.pvVoltageOffset);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "pvVoltageOffset: %d", core0params.calSettings.pvVoltageOffset);
    } else {
        ESP_LOGI(NVS_TAG, "pvVoltageOffset not found or error: %s", esp_err_to_name(err));
    }

    // CAL_PVCOFF - float
    size = sizeof(core0params.calSettings.pvCurrentOffset);
    err = nvs_get_blob(nvs_handle, NVS_KEY_CAL_PVCOFF, &core0params.calSettings.pvCurrentOffset, &size);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "pvCurrentOffset: %.2f", core0params.calSettings.pvCurrentOffset);
    } else {
        ESP_LOGI(NVS_TAG, "pvCurrentOffset not found or error: %s", esp_err_to_name(err));
    }

    // CAL_DCVOFF - int8_t
    err = nvs_get_i8(nvs_handle, NVS_KEY_CAL_DCVOFF, &core0params.calSettings.dcVoltageOffset);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "dcVoltageOffset: %d", core0params.calSettings.dcVoltageOffset);
    } else {
        ESP_LOGI(NVS_TAG, "dcVoltageOffset not found or error: %s", esp_err_to_name(err));
    }

    // CAL_PDVOFF - int8_t
    err = nvs_get_i8(nvs_handle, NVS_KEY_CAL_PDVOFF, &core0params.calSettings.positiveDcVoltageOffset);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "positiveDcVoltageOffset: %d", core0params.calSettings.positiveDcVoltageOffset);
    } else {
        ESP_LOGI(NVS_TAG, "positiveDcVoltageOffset not found or error: %s", esp_err_to_name(err));
    }

    // CAL_NDVOFF - int8_t
    err = nvs_get_i8(nvs_handle, NVS_KEY_CAL_NDVOFF, &core0params.calSettings.negativeDcVoltageOffset);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "negativeDcVoltageOffset: %d", core0params.calSettings.negativeDcVoltageOffset);
    } else {
        ESP_LOGI(NVS_TAG, "negativeDcVoltageOffset not found or error: %s", esp_err_to_name(err));
    }

    // CAL_RCOFF - float
    size = sizeof(core0params.calSettings.residualCurrentOffset);
    err = nvs_get_blob(nvs_handle, NVS_KEY_CAL_RCOFF, &core0params.calSettings.residualCurrentOffset, &size);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "residualCurrentOffset: %.2f", core0params.calSettings.residualCurrentOffset);
    } else {
        ESP_LOGI(NVS_TAG, "residualCurrentOffset not found or error: %s", esp_err_to_name(err));
    }

    // CAL_PVVMUL - float
    size = sizeof(core0params.calSettings.pvVoltageMultiplier);
    err = nvs_get_blob(nvs_handle, NVS_KEY_CAL_PVVMUL, &core0params.calSettings.pvVoltageMultiplier, &size);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "pvVoltageMultiplier: %.2f", core0params.calSettings.pvVoltageMultiplier);
    } else {
        ESP_LOGI(NVS_TAG, "pvVoltageMultiplier not found or error: %s", esp_err_to_name(err));
    }

    // CAL_PVCMUL - float
    size = sizeof(core0params.calSettings.pvCurrentMultiplier);
    err = nvs_get_blob(nvs_handle, NVS_KEY_CAL_PVCMUL, &core0params.calSettings.pvCurrentMultiplier, &size);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "pvCurrentMultiplier: %.2f", core0params.calSettings.pvCurrentMultiplier);
    } else {
        ESP_LOGI(NVS_TAG, "pvCurrentMultiplier not found or error: %s", esp_err_to_name(err));
    }

    // CAL_DCLMUL - float
    size = sizeof(core0params.calSettings.dcLinkVoltageMultiplier);
    err = nvs_get_blob(nvs_handle, NVS_KEY_CAL_DCLMUL, &core0params.calSettings.dcLinkVoltageMultiplier, &size);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "dcLinkVoltageMultiplier: %.2f", core0params.calSettings.dcLinkVoltageMultiplier);
    } else {
        ESP_LOGI(NVS_TAG, "dcLinkVoltageMultiplier not found or error: %s", esp_err_to_name(err));
    }

    // CAL_PDCLMUL - float
    size = sizeof(core0params.calSettings.positiveDcLinkVoltageMultiplier);
    err = nvs_get_blob(nvs_handle, NVS_KEY_CAL_PDCLMUL, &core0params.calSettings.positiveDcLinkVoltageMultiplier, &size);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "positiveDcLinkVoltageMultiplier: %.2f", core0params.calSettings.positiveDcLinkVoltageMultiplier);
    } else {
        ESP_LOGI(NVS_TAG, "positiveDcLinkVoltageMultiplier not found or error: %s", esp_err_to_name(err));
    }

    // CAL_NDCLMUL - float
    size = sizeof(core0params.calSettings.negativeDcLinkVoltageMultiplier);
    err = nvs_get_blob(nvs_handle, NVS_KEY_CAL_NDCLMUL, &core0params.calSettings.negativeDcLinkVoltageMultiplier, &size);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "negativeDcLinkVoltageMultiplier: %.2f", core0params.calSettings.negativeDcLinkVoltageMultiplier);
    } else {
        ESP_LOGI(NVS_TAG, "negativeDcLinkVoltageMultiplier not found or error: %s", esp_err_to_name(err));
    }


    // CAL_GRDVMUL - float
    size = sizeof(core0params.calSettings.gridVoltageMultiplier);
    err = nvs_get_blob(nvs_handle, NVS_KEY_CAL_GRDVMUL, &core0params.calSettings.gridVoltageMultiplier, &size);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "gridVoltageMultiplier: %.2f", core0params.calSettings.gridVoltageMultiplier);
    } else {
        ESP_LOGI(NVS_TAG, "gridVoltageMultiplier not found or error: %s", esp_err_to_name(err));
    }

    // CAL_GRDCMUL - float
    size = sizeof(core0params.calSettings.gridCurrentMultiplier);
    err = nvs_get_blob(nvs_handle, NVS_KEY_CAL_GRDCMUL, &core0params.calSettings.gridCurrentMultiplier, &size);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "gridCurrentMultiplier: %.2f", core0params.calSettings.gridCurrentMultiplier);
    } else {
        ESP_LOGI(NVS_TAG, "gridCurrentMultiplier not found or error: %s", esp_err_to_name(err));
    }

    // CAL_ZECCMUL - float
    size = sizeof(core0params.calSettings.zecCurrentMultiplier);
    err = nvs_get_blob(nvs_handle, NVS_KEY_CAL_ZECCMUL, &core0params.calSettings.zecCurrentMultiplier, &size);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "zecCurrentMultiplier: %.2f", core0params.calSettings.zecCurrentMultiplier);
    } else {
        ESP_LOGI(NVS_TAG, "zecCurrentMultiplier not found or error: %s", esp_err_to_name(err));
    }
    //**************************************************************************************** */
    nvs_close(nvs_handle);
}

void fetch_keys_from_energy_namespace(){
    nvs_handle_t nvs_handle;
    esp_err_t err;
    // Open NVS handle
    err = nvs_open(ENERGY_DATA, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(NVS_TAG,"Error (%s) opening NVS handle!\n", esp_err_to_name(err));
        return;
    }

    // Fetch energy date
    err = nvs_get_u8(nvs_handle, ENERGY_DATE, &energy.date);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "EnergyDate: %d", energy.date);
    } else {
        ESP_LOGE(NVS_TAG, "EnergyDate not found or error: %s", esp_err_to_name(err));
    }
    // Fetch energy month
    err = nvs_get_u8(nvs_handle, ENERGY_MONTH, &energy.month);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "EnergyMonth: %d", energy.month);
    } else {
        ESP_LOGE(NVS_TAG, "EnergyMonth not found or error: %s", esp_err_to_name(err));
    }
    // Fetch energy year
    err = nvs_get_u16(nvs_handle, ENERGY_YEAR, &energy.year);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "EnergyYear: %d", energy.year);
    } else {
        ESP_LOGE(NVS_TAG, "EnergyYear not found or error: %s", esp_err_to_name(err));
    }

    if(is_energy_date_today(nvs_handle)){
        ESP_LOGI(NVS_TAG, "Energy data is up to date for today.");
        size_t required_size = sizeof(float);
        float value;

        // Fetch DailyEnergy
        err = nvs_get_blob(nvs_handle, DAILY_ENERGY, &value, &required_size);
        if (err == ESP_OK) {
            energy.daily = value;
            ESP_LOGI(NVS_TAG, "DailyEnergy: %.3f", energy.daily);
        } else {
            ESP_LOGE(NVS_TAG, "DailyEnergy not found or error: %s", esp_err_to_name(err));
        }

        // Fetch MonthlyEnergy
        err = nvs_get_blob(nvs_handle, MONTHLY_ENERGY, &value, &required_size);
        if (err == ESP_OK) {
            energy.monthly = value;
            ESP_LOGI(NVS_TAG, "MonthlyEnergy: %.3f", energy.monthly);
        } else {
            ESP_LOGE(NVS_TAG, "MonthlyEnergy not found or error: %s", esp_err_to_name(err));
        }

        // Fetch YearlyEnergy
        err = nvs_get_blob(nvs_handle, YEARLY_ENERGY, &value, &required_size);
        if (err == ESP_OK) {
            energy.yearly = value;
            ESP_LOGI(NVS_TAG, "YearlyEnergy: %.3f", energy.yearly);
        } else {
            ESP_LOGE(NVS_TAG, "YearlyEnergy not found or error: %s", esp_err_to_name(err));
        }
    }
    nvs_close(nvs_handle);
}

void fetch_keys_from_general_namespace(){
    nvs_handle_t nvs_handle;
    esp_err_t err;
    size_t size;
    bool create_database_with_default_values = false;
    // Open NVS handle
    err = nvs_open(GENERAL_CONFIG, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGI(NVS_TAG,"Error (%s) opening NVS handle!\n", esp_err_to_name(err));
        return;
    }

    // Fetch WIFI SSID
    size = MAX_SSID_LENGTH;
    err = nvs_get_str(nvs_handle, NVS_SSID, NULL, &size);  // Get required size first
    if (err == ESP_OK && size > 0) {
        char *value = malloc(size);
        if (value) {
            err = nvs_get_str(nvs_handle, NVS_SSID, value, &size);
            if (err == ESP_OK) {
                ESP_LOGI(NVS_TAG, "Wifi SSID: %s", value);
            } else {
                ESP_LOGE(NVS_TAG, "Failed to read Wifi SSID (%s)", esp_err_to_name(err));
            }
            strcpy(selected_ssid, value);
            free(value);
        } else {
            ESP_LOGE(NVS_TAG, "Failed to allocate memory");
        }
    }else {
        ESP_LOGW(NVS_TAG, "Wifi SSID: Key not found or empty");
    }

    // Fetch WIFI PASSWORD
    size = MAX_PASSWORD_LENGTH;
    err = nvs_get_str(nvs_handle, NVS_PASSWORD, NULL, &size);  // Get required size first
    if (err == ESP_OK && size > 0) {
        char *value = malloc(size);
        if (value) {
            err = nvs_get_str(nvs_handle, NVS_PASSWORD, value, &size);
            if (err == ESP_OK) {
                ESP_LOGI(NVS_TAG, "Wifi Password: %s", value);
            } else {
                ESP_LOGE(NVS_TAG, "Failed to read Wifi Password (%s)", esp_err_to_name(err));
            }
            strcpy(selected_pass, value);
            free(value);
        } else {
            ESP_LOGE(NVS_TAG, "Failed to allocate memory");
        }
    }else {
        ESP_LOGW(NVS_TAG, "Wifi Password: Key not found or empty");
    }

    // Fetch SERIAL Number
    size = MAX_SERIAL_NUMBER_LENGTH;
    err = nvs_get_str(nvs_handle, NVS_SERIAL_NUMBER, NULL, &size);  // Get required size first
    if (err == ESP_OK && size > 0) {
        char *value = malloc(size);
        if (value) {
            err = nvs_get_str(nvs_handle, NVS_SERIAL_NUMBER, value, &size);
            if (err == ESP_OK) {
                ESP_LOGI(NVS_TAG, "Serial Number: %s", value);
            } else {
                ESP_LOGE(NVS_TAG, "Failed to read Serial Number (%s)", esp_err_to_name(err));
            }
            strcpy(serial_number, value);
            free(value);
            
            flag.is_serial_number_updated = 1;
        } else {
            ESP_LOGE(NVS_TAG, "Failed to allocate memory");
        }
    }else {
        ESP_LOGW(NVS_TAG, "Serial Number: Key not found or empty");
    }

    // Fetch Grid Power Array
    size = sizeof(float)*POWER_ARRAY_LENGTH;
    err = nvs_get_blob(nvs_handle, NVS_GRID_POWER, &grid_power, &size);
    if (err == ESP_OK) {
        ESP_LOGI(NVS_TAG, "Grid Power Array read from NVS");
    } else {
        ESP_LOGI(NVS_TAG, "Grid Power Array not found: %s", esp_err_to_name(err));
    }

    // Close NVS
    nvs_close(nvs_handle);
}

void fetch_keys(){
    fetch_keys_from_energy_namespace();
    fetch_energy_related_keys_from_cfg();
    // fetch_keys_from_cfg_namespace();
    // fetch_keys_from_general_namespace();
}

void open_energy_namespace(){
    nvs_handle_t nvs_handle;
    esp_err_t err;
    // Opening Configurations handle
    err = nvs_open(ENERGY_DATA, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGI(NVS_TAG, "Error opening CONFIGURATIONS handle!\n");
        return;
    }
    err = nvs_set_u8(nvs_handle, ENERGY_DATA, 1);
    err = nvs_commit(nvs_handle);
    nvs_close(nvs_handle);
}

void open_cfg_namespace(){
    nvs_handle_t nvs_handle;
    esp_err_t err;
    // Opening Configurations handle
    err = nvs_open(CONFIGURATIONS, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGI(NVS_TAG, "Error opening CONFIGURATIONS handle!\n");
        return;
    }
    err = nvs_set_u8(nvs_handle, CONFIGURATIONS, 1);
    err = nvs_commit(nvs_handle);
    nvs_close(nvs_handle);
}

void open_general_namespace(){
    nvs_handle_t nvs_handle;
    esp_err_t err;
    // Opening General Configurations handle
    err = nvs_open(GENERAL_CONFIG, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGI(NVS_TAG, "Error opening GENERAL_CONFIG handle!\n");
        return;
    }
    err = nvs_set_u8(nvs_handle, GENERAL_CONFIG, 1);
    err = nvs_commit(nvs_handle);
    nvs_close(nvs_handle);
}

void open_namespace_NVS(){
    // open_cfg_namespace();
    open_energy_namespace();
    // open_general_namespace();
}

void load_NVS_data(){
    vTaskDelay(6000 / portTICK_PERIOD_MS);
    open_namespace_NVS();
    fetch_keys();
}

void load_NVS_config_data(){
    // Time independent data
    // Open Namespace
    open_cfg_namespace();
    open_general_namespace();
    // Fetck Keys
    fetch_keys_from_cfg_namespace();
    fetch_keys_from_general_namespace();
}