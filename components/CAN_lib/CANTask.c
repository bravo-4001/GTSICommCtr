/**
 * File: CAN Task
 * Author: Shikha Singhal
*/

#include "CAN.h"
#include "CANFunctions.h"
#include <stdio.h>
#include "../../main/main.h"

QueueHandle_t energy_queue = NULL;
canTxFlagsStruct canTxFlags = {
    .changeCfgParam = 0,
    .startupMsgFlag = 0,
    .txChangeCfgEnable = 0,
    .txStartupMsgEnable = 0,
    .txResetDone = 1
};
configurationDataStruct canTxParameters = {0};

uint8_t internetStatus = 0;
uint8_t sequenceNumberTx = 0;

uint32_t energyToBeStored = 0;

// CAN Variables
pecParametersStruct pecParameters = {0};
// Added for testing purposes
// pecParametersStruct pecParameters = {
//     .phaseIndependentData = {
//         .gridStatus = 1,
//         .pvStatus = 1,
//         .inverterStatus = 1,
//         .inverterFault = 0
//     },
//     .gridVoltages = {230.5f, 231.0f, 229.8f},
//     .gridCurrents = {10.2f, 10.5f, 10.3f},
//     .gridFrequencies = {50.0f, 50.1f, 50.0f},
//     .solarPower = 5000.1f,
//     .gridPower = 4800.2f,
//     .reactivePower = -200.0f,
//     .dcLinkVoltage = 400.3f,
//     .residualCurrent = 8888.1f,
//     .vdcp = 660.7f,
//     .vdcn = 980.9f,
//     .iLoad = {71.5f, 10.2f, 13.4f},
//     .tempHeatSink = 45.5f,
//     .tempGridInd = 50.5f,
//     .tempPVInd = 48.9f,
//     .Risop = 6000.3f,
//     .Rison = 65678.9f,
//     .vpv = {300.6f, 310.7f, 5.6f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
//     .ipv = {5.0f, 5.2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
//     .majorSWVersion = 1,
//     .minorSWVersion = 0,
//     .canComm = 1,
//     .dataReceived = 1
// };

TaskHandle_t can_task_handler = NULL;
// Will be exchanged via mutex
updateParamsStruct canUpdateParams;

uint8_t currentFaultType = 0;
uint8_t previousFaultStatus = 0;

uint8_t testStatusFlag = 0;
uint32_t testCounterVal = 0;
uint8_t phase_info_core1 = NOT_RECEIVED; // Default phase info for core 1
uint8_t startup_seq0_data = 0; 
// static bool led_state = false;  // Maintains LED state

// ANSI color code for yellow text--> Added for printPecParameters 
#define ANSI_YELLOW "\033[1;33m"
#define ANSI_RESET "\033[0m"
// char* TAG = "TEST";
void printPecParameters(const pecParametersStruct *pecParameters) {
    ESP_LOGI(TEST_TAG, "%s=== PEC Parameters Debug Info ===%s", ANSI_YELLOW, ANSI_RESET);

    ESP_LOGI(TEST_TAG, "%sCAN Communication: %d%s",
             ANSI_YELLOW, pecParameters->canComm, ANSI_RESET);

    ESP_LOGI(TEST_TAG, "%sPhase Independent Data: GridStatus=%u, PVStatus=%u, InverterStatus=%u, InverterFault=%u%s",
             ANSI_YELLOW, pecParameters->phaseIndependentData.gridStatus,
             pecParameters->phaseIndependentData.pvStatus,
             pecParameters->phaseIndependentData.inverterStatus,
             pecParameters->phaseIndependentData.inverterFault, ANSI_RESET);

    ESP_LOGI(TEST_TAG, "%sGrid Voltages: A=%.2f V, B=%.2f V, C=%.2f V%s",
             ANSI_YELLOW, pecParameters->gridVoltages[0], pecParameters->gridVoltages[1], pecParameters->gridVoltages[2], ANSI_RESET);

    ESP_LOGI(TEST_TAG, "%sGrid Currents: A=%.2f A, B=%.2f A, C=%.2f A%s",
             ANSI_YELLOW, pecParameters->gridCurrents[0], pecParameters->gridCurrents[1], pecParameters->gridCurrents[2], ANSI_RESET);
    
    ESP_LOGI(TEST_TAG, "%sGrid Frequencies: A=%.2f A, B=%.2f A, C=%.2f A%s",
             ANSI_YELLOW, pecParameters->gridFrequencies[0], pecParameters->gridFrequencies[1], pecParameters->gridFrequencies[2], ANSI_RESET);

    ESP_LOGI(TEST_TAG, "%sPowers: Solar=%.3f kW, Grid=%.3f kW, Reactive=%.3f kVAR%s",
             ANSI_YELLOW, pecParameters->solarPower, pecParameters->gridPower, pecParameters->reactivePower, ANSI_RESET);

    ESP_LOGI(TEST_TAG, "%sDC Link Voltage: %.2f V%s", ANSI_YELLOW, pecParameters->dcLinkVoltage, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sResidual Current: %.2f mA%s", ANSI_YELLOW, pecParameters->residualCurrent, ANSI_RESET);

    ESP_LOGI(TEST_TAG, "%sDC Voltages: Vdcp=%.2f V, Vdcn=%.2f V, Load Current=%.2f A%s",
             ANSI_YELLOW, pecParameters->vdcp, pecParameters->vdcn, pecParameters->iLoad[0], ANSI_RESET);

    ESP_LOGI(TEST_TAG, "%sTemperatures (°C x10): HeatSink=%.2f, Grid Inductor=%.2f, PV Inductor=%.2f%s",
             ANSI_YELLOW, pecParameters->tempHeatSink, pecParameters->tempGridInd, pecParameters->tempPVInd, ANSI_RESET);

    ESP_LOGI(TEST_TAG, "%sIMD Resistances: Riso_p=%.2f kΩ, Riso_n=%.2f kΩ%s",
             ANSI_YELLOW, pecParameters->Risop, pecParameters->Rison, ANSI_RESET);

    ESP_LOGI(TEST_TAG, "%sPV Voltages:%s", ANSI_YELLOW, ANSI_RESET);
    for (int i = 0; i < canTxParameters.generalConfig.noOfMPPTTrackers; i++) {
        ESP_LOGI(TEST_TAG, "%s  Vpv%d = %.2f V%s", ANSI_YELLOW, i + 1, pecParameters->vpv[i], ANSI_RESET);
    }

    ESP_LOGI(TEST_TAG, "%sPV Currents:%s", ANSI_YELLOW, ANSI_RESET);
    for (int i = 0; i < canTxParameters.generalConfig.noOfMPPTTrackers; i++) {
        ESP_LOGI(TEST_TAG, "%s  Ipv%d = %.2f A%s", ANSI_YELLOW, i + 1, pecParameters->ipv[i], ANSI_RESET);
    }

    ESP_LOGI(TEST_TAG, "%sSoftware Version: v%d.%d%s",
             ANSI_YELLOW, pecParameters->majorSWVersion, pecParameters->minorSWVersion, ANSI_RESET);

    ESP_LOGI(TEST_TAG, "%sTest Counter Value: %lu%s", ANSI_YELLOW, testCounterVal, ANSI_RESET);

    ESP_LOGI(TEST_TAG, "%s==================================%s", ANSI_YELLOW, ANSI_RESET);
}

void printConfigurationParameters(const configurationDataStruct *config) {
    ESP_LOGI(TEST_TAG, "%s=== Configuration Parameters Debug Info ===%s", ANSI_YELLOW, ANSI_RESET);

    // General Configuration
    ESP_LOGI(TEST_TAG, "%s[General Config]%s", ANSI_YELLOW, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sNo of Phases: %s%s", ANSI_YELLOW, 
             config->generalConfig.noOfPhases == 0 ? "Single Phase" : "Three Phase", ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sRated Power: %lu W%s", ANSI_YELLOW, config->generalConfig.ratedPower, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sNo of MPPT Trackers: %u%s", ANSI_YELLOW, config->generalConfig.noOfMPPTTrackers, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sInverter Mode: %u%s", ANSI_YELLOW, config->generalConfig.inverterMode, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sMPPT Mode: %u%s", ANSI_YELLOW, config->generalConfig.mpptMode, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sInverter ON/OFF Command: %u%s", ANSI_YELLOW, config->generalConfig.inverterOnOffCommand, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sZEC Control: %s%s", ANSI_YELLOW, 
             config->generalConfig.zecControl ? "ENABLED" : "DISABLED", ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sActive Power Control: %lu W%s", ANSI_YELLOW, config->generalConfig.activePowerControl, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sReactive Power Control: %ld VAR%s", ANSI_YELLOW, config->generalConfig.reactivePowerControl, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sFixed Power Factor: %.2f%s", ANSI_YELLOW, config->generalConfig.fixedPowerFactor, ANSI_RESET);

    // Startup Settings
    ESP_LOGI(TEST_TAG, "%s[Startup Settings]%s", ANSI_YELLOW, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sPV Lower Start: %u V, PV Upper Start: %u V%s", ANSI_YELLOW, 
             config->startupSettings.pvLowerStart, config->startupSettings.pvUpperStart, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sGrid Lower Start: %u V, Grid Upper Start: %u V%s", ANSI_YELLOW, 
             config->startupSettings.gridLowerStart, config->startupSettings.gridUpperStart, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sResidual Current Trip Multiplier: %.2f%s", ANSI_YELLOW, 
             config->startupSettings.residualCurrentTripMultiplier, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sRiso+: %.2f kΩ, Riso-: %.2f kΩ%s", ANSI_YELLOW, 
             config->startupSettings.Risop, config->startupSettings.Rison, ANSI_RESET);

    // Trip Settings
    ESP_LOGI(TEST_TAG, "%s[Trip Settings]%s", ANSI_YELLOW, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sPV Over Voltage: %u V, DC Link Over Voltage: %u V%s", ANSI_YELLOW, 
             config->tripSettings.pvOverVoltage, config->tripSettings.dcLinkOverVoltage, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sGrid Under Voltage: %u V, Grid Over Voltage: %u V%s", ANSI_YELLOW, 
             config->tripSettings.gridUnderVoltage, config->tripSettings.gridUpperVoltage, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sPV Software Overcurrent: %u A, PV Hardware Overcurrent: %u A%s", ANSI_YELLOW, 
             config->tripSettings.pvSoftwareOverCurrent, config->tripSettings.pvHardwareOverCurrent, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sGrid Software Overcurrent: %u A, Grid Hardware Overcurrent: %u A%s", ANSI_YELLOW, 
             config->tripSettings.gridSoftwareOverCurrent, config->tripSettings.gridHardwareOverCurrent, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sPV Low Power Trip: %lu W%s", ANSI_YELLOW, config->tripSettings.pvLowPowerTrip, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sGrid Frequency Range: %.2f - %.2f Hz%s", ANSI_YELLOW, 
             config->tripSettings.gridLowerFrequency, config->tripSettings.gridUpperFrequency, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sThermal Trips: PV Inductor=%d°C, HeatSink=%d°C, Grid Inductor=%d°C%s", ANSI_YELLOW, 
             config->tripSettings.pvInductorThermalTrip,
             config->tripSettings.heatSinkThermalTrip,
             config->tripSettings.gridInductorThermalTrip, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sRestart Timer: %d s%s", ANSI_YELLOW, config->tripSettings.restartTimer, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sRCMU Trip Control: %s%s", ANSI_YELLOW, 
             config->tripSettings.rcmuTripControl ? "ENABLED" : "DISABLED", ANSI_RESET);

    // Calibration Settings
    ESP_LOGI(TEST_TAG, "%s[Calibration Settings]%s", ANSI_YELLOW, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sOffsets: PV_V=%d, PV_I=%.2f, DC_V=%d, +DC_V=%d, -DC_V=%d, Res_I=%.2f%s", ANSI_YELLOW, 
             config->calSettings.pvVoltageOffset, config->calSettings.pvCurrentOffset,
             config->calSettings.dcVoltageOffset, config->calSettings.positiveDcVoltageOffset,
             config->calSettings.negativeDcVoltageOffset, config->calSettings.residualCurrentOffset, ANSI_RESET);

    ESP_LOGI(TEST_TAG, "%sMultipliers: PV_V=%.2f, PV_I=%.2f, DC_Link=%.2f, +DC_Link=%.2f, -DC_Link=%.2f, Grid_V=%.2f, Grid_I=%.2f, ZEC_I=%.2f%s",
             ANSI_YELLOW,
             config->calSettings.pvVoltageMultiplier, config->calSettings.pvCurrentMultiplier,
             config->calSettings.dcLinkVoltageMultiplier, config->calSettings.positiveDcLinkVoltageMultiplier,
             config->calSettings.negativeDcLinkVoltageMultiplier, config->calSettings.gridVoltageMultiplier,
             config->calSettings.gridCurrentMultiplier, config->calSettings.zecCurrentMultiplier, ANSI_RESET);

    ESP_LOGI(TEST_TAG, "%s=============================================%s", ANSI_YELLOW, ANSI_RESET);
}

void printUpdateParams(const updateParamsStruct *params) {
    ESP_LOGI(TEST_TAG, "%s=== Update Params Debug Info ===%s", ANSI_YELLOW, ANSI_RESET);

    ESP_LOGI(TEST_TAG, "%sCount: %u%s", ANSI_YELLOW, params->count, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sSource: %u%s", ANSI_YELLOW, params->source, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sNVS Update: %u%s", ANSI_YELLOW, params->nvsUpdate, ANSI_RESET);
    ESP_LOGI(TEST_TAG, "%sModified Flag: %u%s", ANSI_YELLOW, params->modifiedFlag, ANSI_RESET);

    ESP_LOGI(TEST_TAG, "%s==============================%s", ANSI_YELLOW, ANSI_RESET);
}

/**
 * @brief Triggers a configuration change message on CAN if any parameter update is pending.
 *
 * This function checks each field in `canUpdateParams.configurationParam` for a non-zero flag.
 * If set, it updates `canTxFlags.changeCfgParam`, sets `txChangeCfgEnable`, clears the flag,
 * and decrements the update count.
 */
void trigger_can_config_update(void){
    // Code to trigger change configuration message on CAN: START
    if(canUpdateParams.count == 0 || canTxFlags.txChangeCfgEnable == 1)
        return;

    if(canUpdateParams.configurationParam.inverterOnOff){
        canTxFlags.changeCfgParam = PARAM_INVERTER_ON_OFF;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.inverterOnOff = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.mpptMode){
        canTxFlags.changeCfgParam = PARAM_MPPT_MODE;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.mpptMode = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.gridLowerStart){
        canTxFlags.changeCfgParam = PARAM_GRID_LOWER_START;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.gridLowerStart = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.gridUpperStart){
        canTxFlags.changeCfgParam = PARAM_GRID_UPPER_START;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.gridUpperStart = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.pvLowerStart){
        canTxFlags.changeCfgParam = PARAM_PV_LOWER_START;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.pvLowerStart = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.pvUpperStart){
        canTxFlags.changeCfgParam = PARAM_PV_UPPER_START;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.pvUpperStart = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.residualCurrentScale){
        canTxFlags.changeCfgParam = PARAM_RESIDUAL_CURRENT_SCALE;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.residualCurrentScale = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.zeroExportControl){
        canTxFlags.changeCfgParam = PARAM_ZERO_EXPORT_CONTROL;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.zeroExportControl = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.risoNUpper){
        canTxFlags.changeCfgParam = PARAM_RISO_N_UPPER;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.risoNUpper = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.risoPUpper){
        canTxFlags.changeCfgParam = PARAM_RISO_P_UPPER;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.risoPUpper = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.gridUndervoltage){
        canTxFlags.changeCfgParam = PARAM_GRID_UNDERVOLTAGE;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.gridUndervoltage = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.gridOvervoltage){
        canTxFlags.changeCfgParam = PARAM_GRID_OVERVOLTAGE;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.gridOvervoltage = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.gridLowerFreq){
        canTxFlags.changeCfgParam = PARAM_GRID_LOWER_FREQ;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.gridLowerFreq = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.gridUpperFreq){
        canTxFlags.changeCfgParam = PARAM_GRID_UPPER_FREQ;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.gridUpperFreq = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.pvOvervoltage){
        canTxFlags.changeCfgParam = PARAM_PV_OVERVOLTAGE;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.pvOvervoltage = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.dcLinkOvervoltage){
        canTxFlags.changeCfgParam = PARAM_DC_LINK_OVERVOLTAGE;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.dcLinkOvervoltage = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.pvSwOvercurrent){
        canTxFlags.changeCfgParam = PARAM_PV_SW_OVERCURRENT;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.pvSwOvercurrent = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.pvHwOvercurrent){
        canTxFlags.changeCfgParam = PARAM_PV_HW_OVERCURRENT;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.pvHwOvercurrent = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.gridSwOvercurrent){
        canTxFlags.changeCfgParam = PARAM_GRID_SW_OVERCURRENT;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.gridSwOvercurrent = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.gridHwOvercurrent){
        canTxFlags.changeCfgParam = PARAM_GRID_HW_OVERCURRENT;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.gridHwOvercurrent = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.pvInductorThermalTrip){
        canTxFlags.changeCfgParam = PARAM_PV_INDUCTOR_THERMAL_TRIP;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.pvInductorThermalTrip = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.heatsinkThermalTrip){
        canTxFlags.changeCfgParam = PARAM_HEATSINK_THERMAL_TRIP;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.heatsinkThermalTrip = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.gridInductorThermalTrip){
        canTxFlags.changeCfgParam = PARAM_GRID_INDUCTOR_THERMAL_TRIP;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.gridInductorThermalTrip = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.restartTimer){
        canTxFlags.changeCfgParam = PARAM_RESTART_TIMER;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.restartTimer = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.gridVoltageScale){
        canTxFlags.changeCfgParam = PARAM_GRID_VOLTAGE_SCALE;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.gridVoltageScale = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.gridCurrentScale){
        canTxFlags.changeCfgParam = PARAM_GRID_CURRENT_SCALE;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.gridCurrentScale = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.pvVoltageScale){
        canTxFlags.changeCfgParam = PARAM_PV_VOLTAGE_SCALE;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.pvVoltageScale = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.pvVoltageOffset){
        canTxFlags.changeCfgParam = PARAM_PV_VOLTAGE_OFFSET;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.pvVoltageOffset = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.pvCurrentScale){
        canTxFlags.changeCfgParam = PARAM_PV_CURRENT_SCALE;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.pvCurrentScale = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.pvCurrentOffset){
        canTxFlags.changeCfgParam = PARAM_PV_CURRENT_OFFSET;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.pvCurrentOffset = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.dcLinkVoltageScale){
        canTxFlags.changeCfgParam = PARAM_DC_LINK_VOLTAGE_SCALE;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.dcLinkVoltageScale = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.dcVoltageOffset){
        canTxFlags.changeCfgParam = PARAM_DC_VOLTAGE_OFFSET;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.dcVoltageOffset = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.dcLinkPosVoltageScale){
        canTxFlags.changeCfgParam = PARAM_DC_LINK_POS_VOLTAGE_SCALE;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.dcLinkPosVoltageScale = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.dcPosVoltageOffset){
        canTxFlags.changeCfgParam = PARAM_DC_POS_VOLTAGE_OFFSET;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.dcPosVoltageOffset = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.dcLinkNegVoltageScale){
        canTxFlags.changeCfgParam = PARAM_DC_LINK_NEG_VOLTAGE_SCALE;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.dcLinkNegVoltageScale = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.dcNegVoltageOffset){
        canTxFlags.changeCfgParam = PARAM_DC_NEG_VOLTAGE_OFFSET;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.dcNegVoltageOffset = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.zecCurrentScale){
        canTxFlags.changeCfgParam = PARAM_ZEC_CURRENT_SCALE;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.zecCurrentScale = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.residualCurrentOffset){
        canTxFlags.changeCfgParam = PARAM_RESIDUAL_CURRENT_OFFSET;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.residualCurrentOffset = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.inverterMode){
        canTxFlags.changeCfgParam = PARAM_INVERTER_MODE;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.inverterMode = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.activePowerControl){
        canTxFlags.changeCfgParam = PARAM_ACTIVE_POWER_CONTROL;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.activePowerControl = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.reactivePowerControl){
        canTxFlags.changeCfgParam = PARAM_REACTIVE_POWER_CONTROL;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.reactivePowerControl = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.fixedPowerFactor){
        canTxFlags.changeCfgParam = PARAM_FIXED_POWER_FACTOR;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.fixedPowerFactor = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.inverterRatedPower){
        canTxFlags.changeCfgParam = PARAM_INVERTER_RATED_POWER;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.inverterRatedPower = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.pvLowPowerTrip){
        canTxFlags.changeCfgParam = PARAM_PV_LOW_POWER_TRIP;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.pvLowPowerTrip = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.rcmuTrip){
        canTxFlags.changeCfgParam = PARAM_RCMU_TRIP;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.rcmuTrip = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.numMpptTrackers){
        canTxFlags.changeCfgParam = PARAM_NUM_MPPT_TRACKERS;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.numMpptTrackers = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.numOfPhases){
        canTxFlags.changeCfgParam = PARAM_NUM_OF_PHASES;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.numOfPhases = 0;
        canUpdateParams.count--;
    }
    else if(canUpdateParams.configurationParam.fixedPFType){
        canTxFlags.changeCfgParam = PARAM_FPF_TYPE;
        canTxFlags.txChangeCfgEnable = 1;
        canUpdateParams.configurationParam.fixedPFType = 0;
        canUpdateParams.count--;
    }
}

/**
 * @brief Monitors CAN communication health based on data reception.
 *
 * This function checks whether any CAN data has been received recently.
 * If no data has been received continuously for 2 seconds 
 * (determined by the `COUNT_TWO_SEC` constant and periodic calling), 
 * it flags CAN communication as lost by setting `pecParameters.canComm` to 0.
 *
 * If data is received (`pecParameters.dataReceived == 1`), it resets the counter, 
 * marks communication as active (`pecParameters.canComm = 1`), 
 * and clears the data received flag.
 *
 * This function should be called periodically, typically every 10 ms or similar,
 * so that `COUNT_TWO_SEC` corresponds to 2 seconds worth of calls.
 *
 * @note This function uses a static counter (`counter2sec`) to track elapsed time.
 */
void check_CAN_fine(void){
    static uint16_t counter2sec = 0;
    if(pecParameters.dataReceived == 0){
        counter2sec++;
        if(counter2sec >= COUNT_TWO_SEC){
            counter2sec = 0;
            pecParameters.canComm = 0;
        }
    }
    else{
        counter2sec = 0;
        pecParameters.canComm = 1;
        pecParameters.dataReceived = 0;
    }
}

void process_data_received(twai_message_t *rx_message){
    static uint16_t oneMinuteCounter = 0;
    static float power = 0.0f;
    static float energy = 0.0f;
    switch (rx_message->identifier){
        case ackReqCmdMsg:{
            /* code */
            switch(rx_message->data[0]){
                case dataDSP:{
                    if(rx_message->data[1] == energyOneMinuteData){
                        float energyToSend = (float)((rx_message->data[4] << 16) | (rx_message->data[3] << 8) | rx_message->data[2])*0.01f;       //energy value is received in Wh
                        // ESP_LOGI(CAN_TAG, "Energy Data Received: %.2f Wh", energyToSend);
                        if (energy_queue != NULL) {
                            xQueueOverwrite(energy_queue, &energyToSend);  // overwrite if only latest needed
                        }

                        if (energy_task_handler != NULL) {
                            xTaskNotifyGive(energy_task_handler);
                        }

                        // Flags to send acknowledgement back to DSP
                        canTxFlags.txStartupMsgEnable = 1;
                        sequenceNumberTx = 0;
                        startup_seq0_data = energyOneMinuteData;
                    }
                    break;
                }// end of case dataDSP
                case commandDSP:{
                    /* code */
                    if(rx_message->data[1] == performReset){
                        // Command Reset 
                        ESP_LOGE(CAN_TAG, "Triggering software reset");
                        vTaskDelay(1000 / portTICK_PERIOD_MS); // Allow log to flush
                        esp_restart();
                    }
                    break;
                }// end of case commandDSP
                case ackDSP:{
                    ESP_LOGI(CAN_TAG,"DSP Ack Received");
                    switch (rx_message->data[1]){
                        case startupMsg:{
                            /* code */
                            if(rx_message->data[2] == 0){
                                // Clear Reset done Flag
                                canTxFlags.txResetDone = 0;
                                ESP_LOGI(CAN_TAG,"Reset Done Ack Received");
                            }// end of sequence number 0
                            else{
                                ESP_LOGI(CAN_TAG,"Startup Frame Ack Received");
                                //rx_message.data[2 is sequence number for which ack is received
                                if(rx_message->data[2] == 8){
                                    canTxFlags.txStartupMsgEnable = 0;
                                    sequenceNumberTx = 0;
                                }
                                else
                                    sequenceNumberTx = rx_message->data[2]+1;
                            }// end of sequence number values
                            break;
                        }// end of case startupMsg
                        case changeConfigMsg:{
                            if(rx_message->data[2] == canTxFlags.changeCfgParam){
                                // Stop CAN Transmission
                                canTxFlags.txChangeCfgEnable = 0;
                                canTxFlags.changeCfgParam = 0;
                            }
                            break;
                        }// end of case changeConfigMsg
                        default:
                            break;
                    }// end of switch (CAN identifier)
                    break;
                }// end of ackDSP case
                case reqDSP:{
                    if(rx_message->data[1] == reqStartupData){
                        ESP_LOGI(CAN_TAG,"Startup data request received");
                        if(canTxParameters.generalConfig.noOfMPPTTrackers > 0){
                            canTxFlags.txStartupMsgEnable = 1;
                            if(sequenceNumberTx == 0)
                            sequenceNumberTx = 1;
                        }
                    }
                    break;
                }// end of reqDSP case
                default:
                    ESP_LOGW(CAN_TAG,"In Default for CAN Identifier");
                    break;
            }// end of switch statement
            break;
        }// end of ackReqCmdMsg received
        case pecPeriodicMsg:{
            // Temporary value of variables divided into 2 sequences
            static uint16_t tempIpv2 = 0;
            static uint16_t tempVpv6 = 0;
            static uint16_t tempIpv9 = 0;
            switch(rx_message->data[0]){
                case 1:{
                    // Byte 1 --> Sequence Number 1
                    // Bytes 2-4 --> Grid Power(kw) 
                    // Bytes 5-7 --> Reactive Power (kVAR)
                    // Byte 8 --> Version Minor Number
                    pecParameters.gridPower = ((float)((rx_message->data[3] << 16) | (rx_message->data[2] << 8) | rx_message->data[1]))*0.001f;
                    pecParameters.reactivePower = ((float)((rx_message->data[6] << 16) | (rx_message->data[5] << 8) | rx_message->data[4]))*0.001f;
                    pecParameters.minorSWVersion = rx_message->data[7];                   
                    break;
                }// end of case 1
                case 2:{
                    // Byte 1 --> Sequence Number 2
                    // Bytes 2-3 --> Grid Current A
                    // Bytes 4-5 --> Grid Current B
                    // Bytes 6-7 --> Grid Current C
                    // Byte 8 --> Version Major Number
                    pecParameters.gridCurrents[0] = ((float)((rx_message->data[2] << 8) | rx_message->data[1]) * 0.1f);
                    if (!(rx_message->data[3] == 0xFF && rx_message->data[4] == 0xFF))
                        pecParameters.gridCurrents[1] = ((float)((rx_message->data[4] << 8) | rx_message->data[3]) * 0.1f);
                    if (!(rx_message->data[6] == 0xFF && rx_message->data[5] == 0xFF))
                        pecParameters.gridCurrents[2] = ((float)((rx_message->data[6] << 8) | rx_message->data[5]) * 0.1f);
                    pecParameters.majorSWVersion = rx_message->data[7];
                    break;
                }// end of case 2
                case 3:{
                    // Byte 1 --> Sequence Number 3
                    // Byte-2 
                    // - Bit1 --> Grid Status: 1 (Grid Present), 0 (Grid Absent)
                    // - Bit 2 --> PV Status: 1 (PV Present), 0 (PV Absent)
                    // - Bit 3 --> Inverter ON: 1 (ON), 0 (OFF)
                    // - Bits 4-8 --> Inverter Fault Status
                    previousFaultStatus = pecParameters.phaseIndependentData.inverterFault;
                    pecParameters.phaseIndependentData.gridStatus     = (rx_message->data[1] & 0x01);           // gridStatus is the least significant bit
                    pecParameters.phaseIndependentData.pvStatus       = (rx_message->data[1] >> 1) & 0x01;       // pvStatus is the next bit
                    pecParameters.phaseIndependentData.inverterStatus = (rx_message->data[1] >> 2) & 0x01;       // inverterStatus is the third bit
                    pecParameters.phaseIndependentData.inverterFault  = (rx_message->data[1] >> 3) & 0x1F;       // inverterFault uses the remaining 5 bits

                    // Bytes 3-4 --> Grid Voltage A
                    // Bytes 5-6 --> Grid Voltage B
                    // Bytes 7-8 --> Grid Voltage C
                    pecParameters.gridVoltages[0] = ((float)((rx_message->data[3] << 8) | rx_message->data[2]) * 0.1f);
                    if (!(rx_message->data[4] == 0xFF && rx_message->data[5] == 0xFF))
                        pecParameters.gridVoltages[1] = ((float)((rx_message->data[5] << 8) | rx_message->data[4]) * 0.1f);
                    if (!(rx_message->data[5] == 0xFF && rx_message->data[6] == 0xFF))
                        pecParameters.gridVoltages[2] = ((float)((rx_message->data[7] << 8) | rx_message->data[6]) * 0.1f);
                    break;
                }// end of case 3
                case 4:{
                    // Sequence Number 4
                    // Bytes 2-4 --> Solar Power(kW)
                    // Bytes 5-6 --> DC Link Voltage
                    // Bytes 7-8 --> Residual Current
                    pecParameters.solarPower = ((float)((rx_message->data[3] << 16) | (rx_message->data[2] << 8) | rx_message->data[1])) * 0.001f;
                    pecParameters.dcLinkVoltage = ((float)((rx_message->data[5] << 8) | rx_message->data[4]) * 0.1f);
                    pecParameters.residualCurrent = ((float)((rx_message->data[7] << 8) | rx_message->data[6])) - 1000.0f;

                    break;
                }// end of case 4
                case 5:{
                    // Sequence Number 5
                    // Byte 1   --> Sequence Number
                    // Bytes 2-3 --> Vdcp
                    // Bytes 4-5 --> Vdcn
                    // Bytes 6-8 --> Not Used
                    if (!(rx_message->data[1] == 0xFF && rx_message->data[2] == 0xFF))
                        pecParameters.vdcp = ((float)((rx_message->data[2] << 8) | rx_message->data[1]) * 0.1f);
                    if (!(rx_message->data[3] == 0xFF && rx_message->data[4] == 0xFF))
                        pecParameters.vdcn = ((float)((rx_message->data[4] << 8) | rx_message->data[3]) * 0.1f);

                    break;
                }// end of case 5
                case 6:{
                    // Sequence Number 6
                    // Byte 1   --> Sequence Number
                    // Bytes 2-3 --> Heat Sink Temperature (×10)
                    // Bytes 4-5 --> Grid Inductor Temperature (×10)
                    // Bytes 6-7 --> PV Inductor Temperature (×10)
                    // Byte 8   --> Phase (0: Single Phase, 1: Three Phase)
                    pecParameters.tempHeatSink = ((float)((rx_message->data[2] << 8) | rx_message->data[1]) * 0.1f);
                    pecParameters.tempGridInd  = ((float)((rx_message->data[4] << 8) | rx_message->data[3]) * 0.1f);
                    pecParameters.tempPVInd    = ((float)((rx_message->data[6] << 8) | rx_message->data[5]) * 0.1f);
                    phase_info_core1 = rx_message->data[7]; 
                    break;
                }// end of case 6
                case 7:{
                    // Sequence Number 7
                    // Byte 1   --> Sequence Number
                    // Bytes 2-4 --> R_iso_n (kΩ ×10)
                    // Bytes 5-7 --> R_iso_p (kΩ ×10)
                    // Byte 8 --> Not used
                    pecParameters.Rison = ((float)((rx_message->data[3] << 16) | (rx_message->data[2] << 8) | rx_message->data[1]) * 0.1f);
                    pecParameters.Risop = ((float)((rx_message->data[6] << 16) | (rx_message->data[5] << 8) | rx_message->data[4]) * 0.1f);
                    testCounterVal = ((rx_message->data[6] << 16) | (rx_message->data[5] << 8) | rx_message->data[4]);

                    break;
                }// end of case 7
                case 8:{
                    // Byte 1 --> Sequence Number
                    // Bytes 2-3 --> Grid Voltage A
                    // Bytes 4-5 --> Grid Voltage B
                    // Bytes 6-7 --> Grid Voltage C
                    // Byte 8 --> Not Used
                    pecParameters.gridFrequencies[0] = ((float)((rx_message->data[2] << 8) | rx_message->data[1]) * 0.01f);
                    if (!(rx_message->data[3] == 0xFF && rx_message->data[4] == 0xFF))
                        pecParameters.gridFrequencies[1] = ((float)((rx_message->data[4] << 8) | rx_message->data[3]) * 0.01f);
                    if (!(rx_message->data[5] == 0xFF && rx_message->data[6] == 0xFF))
                        pecParameters.gridFrequencies[2] = ((float)((rx_message->data[6] << 8) | rx_message->data[5]) * 0.01f);

                    break;
                }// end of case 8
                case 9:{
                    // Sequence Number 9
                    // Bytes 2-3 --> Load Current Phase A
                    // Bytes 4-5 --> Load Current Phase B   
                    // Bytes 6-7 --> Load Current Phase C
                    // Byte 8 --> Not Used
                    pecParameters.iLoad[0] = ((float)((rx_message->data[2] << 8) | rx_message->data[1]) * 0.01f);
                    if (!(rx_message->data[3] == 0xFF && rx_message->data[4] == 0xFF))
                        pecParameters.iLoad[1] = ((float)((rx_message->data[4] << 8) | rx_message->data[3]) * 0.01f);
                    if (!(rx_message->data[5] == 0xFF && rx_message->data[6] == 0xFF))
                        pecParameters.iLoad[2] = ((float)((rx_message->data[6] << 8) | rx_message->data[5]) * 0.01f);
                    break;
                }// end of case 9
                case 10:{
                    // Sequence Number 10
                    // Bytes 2-3 --> Vpv1
                    // Bytes 4-5 --> Ipv1
                    // Bytes 6-7 --> Vpv2
                    // Byte 8 --> Ipv2 (Lower Byte)
                    pecParameters.vpv[0] = (float)(((rx_message->data[2] << 8) | rx_message->data[1]) * 0.1f);
                    pecParameters.ipv[0] = (float)(((rx_message->data[4] << 8) | rx_message->data[3]) * 0.1f);
                    if (!(rx_message->data[5] == 0xFF && rx_message->data[6] == 0xFF))
                        pecParameters.vpv[1] = (float)(((rx_message->data[6] << 8) | rx_message->data[5]) * 0.1f);
                    tempIpv2 = 0;
                    tempIpv2 = rx_message->data[7];

                    break;
                }// end of case 10
                case 11:{
                    // Sequence Number 11
                    // Byte 2 --> Ipv2(Upper Byte)
                    // Byte 3-4 --> Vpv3
                    // Bytes 5-6 --> Ipv3
                    // Bytes 7-8 --> Vpv4
                    tempIpv2 = (rx_message->data[1] << 8) | tempIpv2;
                    if (tempIpv2 != 0xFFFF)
                        pecParameters.ipv[1] = (float)(tempIpv2) * 0.1;
                    if (!(rx_message->data[2] == 0xFF && rx_message->data[3] == 0xFF))
                        pecParameters.vpv[2] = (float)(((rx_message->data[3] << 8) | rx_message->data[2]) * 0.1);
                    if (!(rx_message->data[4] == 0xFF && rx_message->data[5] == 0xFF))
                        pecParameters.ipv[2] = (float)(((rx_message->data[5] << 8) | rx_message->data[4]) * 0.1);
                    if (!(rx_message->data[6] == 0xFF && rx_message->data[7] == 0xFF))
                        pecParameters.vpv[3] = (float)(((rx_message->data[7] << 8) | rx_message->data[6]) * 0.1);

                    break;
                }// end of case 11
                case 12:{
                    // Sequence Number 12
                    // Bytes 2-3 --> Ipv4
                    // Bytes 4-5 --> Vpv5
                    // Bytes 6-7 --> Ipv5
                    // Byte 8 --> Vpv6 (Lower Byte)
                    if (!(rx_message->data[1] == 0xFF && rx_message->data[2] == 0xFF))
                        pecParameters.ipv[3] = (float)(((rx_message->data[2] << 8) | rx_message->data[1]) * 0.1f);
                    if (!(rx_message->data[3] == 0xFF && rx_message->data[4] == 0xFF))
                        pecParameters.vpv[4] = (float)(((rx_message->data[4] << 8) | rx_message->data[3]) * 0.1f);
                    if (!(rx_message->data[5] == 0xFF && rx_message->data[6] == 0xFF))
                        pecParameters.ipv[4] = (float)(((rx_message->data[6] << 8) | rx_message->data[5]) * 0.1f);

                    tempVpv6 = 0;
                    tempVpv6 = rx_message->data[7];

                    break;
                }// end of case 12
                case 13:{
                    // Sequence Number 13
                    // Byte 2 --> Vpv6(Upper Byte)
                    // Byte 3-4 --> Ipv6
                    // Bytes 5-6 --> Vpv7
                    // Bytes 7-8 --> Ipv
                    tempVpv6 = (rx_message->data[1] << 8) | tempVpv6;
                    if (tempVpv6 != 0xFFFF)
                        pecParameters.vpv[5] = (float)(tempVpv6) * 0.1;
                    if (!(rx_message->data[2] == 0xFF && rx_message->data[3] == 0xFF))
                        pecParameters.ipv[5] = (float)(((rx_message->data[3] << 8) | rx_message->data[2]) * 0.1f);
                    if (!(rx_message->data[4] == 0xFF && rx_message->data[5] == 0xFF))
                        pecParameters.vpv[6] = (float)(((rx_message->data[5] << 8) | rx_message->data[4]) * 0.1f);
                    if (!(rx_message->data[6] == 0xFF && rx_message->data[7] == 0xFF))
                        pecParameters.ipv[6] = (float)(((rx_message->data[7] << 8) | rx_message->data[6]) * 0.1f);
                    break;
                }// end of case 13
                case 14:{
                    // Sequence Number 14
                    // Bytes 2-3 --> Vpv8
                    // Bytes 4-5 --> Ipv8
                    // Bytes 6-7 --> Vpv9
                    // Byte 8 --> Ipv9 (Lower Byte)
                    if (!(rx_message->data[1] == 0xFF && rx_message->data[2] == 0xFF))
                        pecParameters.vpv[7] = (float)(((rx_message->data[2] << 8) | rx_message->data[1]) * 0.1f);
                    if (!(rx_message->data[3] == 0xFF && rx_message->data[4] == 0xFF))
                        pecParameters.ipv[7] = (float)(((rx_message->data[4] << 8) | rx_message->data[3]) * 0.1f);
                    if (!(rx_message->data[5] == 0xFF && rx_message->data[6] == 0xFF))
                        pecParameters.vpv[8] = (float)(((rx_message->data[6] << 8) | rx_message->data[5]) * 0.1f);

                    tempIpv9 = 0;
                    tempIpv9 = rx_message->data[7];

                    break;
                }// end of case 14
                case 15:{
                    // Sequence Number 15
                    // Byte 2 --> Ipv9(Upper Byte)
                    // Byte 3-4 --> Vpv10
                    // Bytes 5-6 --> Ipv10
                    tempIpv9 = (rx_message->data[1] << 8) | tempIpv9;

                    if (tempIpv9 != 0xFFFF)
                        pecParameters.ipv[8] = (float)(tempIpv9) * 0.1;
                    if (!(rx_message->data[2] == 0xFF && rx_message->data[3] == 0xFF))
                        pecParameters.vpv[9] = (float)(((rx_message->data[3] << 8) | rx_message->data[2]) * 0.1f);
                    if (!(rx_message->data[4] == 0xFF && rx_message->data[5] == 0xFF))
                        pecParameters.ipv[9] = (float)(((rx_message->data[5] << 8) | rx_message->data[4]) * 0.1f);

                    break;
                }// end of case 15
                default:
                    break;
            }// end of switch statement
            break;
        }// end of pecPeriodicMsg received
        default:
            break;
    }// end of switch statement CAN Identifier       
}

void can_task(void *pvParameters){
    static uint8_t CANTxData[8]; 
    static uint8_t localModifiedFlag = 0;

    CAN_Init();
    pecParameters.canComm = 0; // Set CAN communication as Faulty initially
    pecParameters.dataReceived = 0; // Set data received flag to 0 initially
    energy_queue = xQueueCreate(1, sizeof(float));  // depth 1 for latest energy

    while(1){
        // check if any configuration is changed and needs to be sent to DSP
        trigger_can_config_update();
        // Wait for notification from timer callback
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        // Check whether CAN Communication is healthy or not
        check_CAN_fine();
        /*********************** CAN Reception Code : START *********************************/
        static twai_message_t rx_message;
        if(twai_receive(&rx_message, 0) == ESP_OK){
            pecParameters.dataReceived = 1;
            process_data_received(&rx_message);
        }// end of if CAN message is received
        /*********************** CAN Reception Code : END ********************************/
        
        /*********************** CAN Transmission Code : START ********************************/
        static uint16_t timer10ms = 0;
        static uint16_t timer1s = 0;
        static uint8_t messageSent = 0;
        static uint8_t n=0;
        timer1s++;
        timer10ms++;
        if(timer1s >= 1000){
            timer1s = 0;
            CANTxData[0] = dataMCU;  
            CANTxData[1] = internetStatus; 
            for(n=2;n<8;n++)
                CANTxData[n] = 0xFF;

            messageSent = CANSendMessage(mcuPeriodicMsg,8,CANTxData);
            if(messageSent == 0)
                ESP_LOGI(CAN_TAG,"MCU Periodic sent Success");
            else
                ESP_LOGI(CAN_TAG,"MCU periodic Tx Failed");
        }
        else if(timer10ms >= 10){
            // Transmit CAN data every 10ms
            timer10ms = 0;

            static uint8_t tempInt = 0;
            if(canTxFlags.txResetDone){
                messageSent = 0;
               
                CANTxData[0] = 0;  
                CANTxData[1] = 0; 
                for(n=2;n<8;n++)
                    CANTxData[n] = 0xFF;

                messageSent = CANSendMessage(startupMsg,8,CANTxData);
                if(messageSent == 0)
                    ESP_LOGI(CAN_TAG,"Reset Done Sent Success");
                else
                    ESP_LOGI(CAN_TAG,"Reset Done Tx Failed");
            }// end of txResetDone
            else if(canTxFlags.txStartupMsgEnable){
                if(sequenceNumberTx == 0){
                    /* Data in Sequence Number 0
                    * Byte 1: Sequence Number (indicates Sequence Number 0)
                    * Byte 2: Startup Data (0: Reset Done (handled in above code, rest enum values handled here))
                    * Bytes 3-8: Not Used
                    */
                   CANTxData[0] = sequenceNumberTx;  
                   CANTxData[1] = startup_seq0_data; 
                   for(n=2;n<8;n++){
                      CANTxData[n] = 0xFF;
                   }

                   // This message is currently used as acknowledment --> reset flags 
                   canTxFlags.txStartupMsgEnable = 0;
                   startup_seq0_data = 0;
                }// end of sequence 0
                else if(sequenceNumberTx == 1){
                    /* Data in Sequence Number 1
                    * Byte 1: Sequence Number
                    * Byte 2:
                    *   - Bit 1: Inverter ON/OFF command (0 : OFF, 1: ON)
                    *   - Bit 2: RCMU Trip
                    *   - Bit 3: Zero Export Control (Enable/Disable)
                    *   - Bit 4: Not Used
                    *   - Bits 5-8: MPPT Mode (Value can be 1-10)
                    * Byte 3: Grid LowerStart (180-210 V)
                    * Byte 4: Grid UpperStart (250-280 V) (Offset: 250) --> Value at transmitter will be ActualValue*Multiplier-Offset
                    * Byte 5: PV LowerStart (50-250 V)
                    * Bytes 6-7: PV UpperStart (350-999 V)
                    * Byte 8: Grid UnderVoltage (180-210 V)
                    */

                    CANTxData[0] = sequenceNumberTx;  
                    CANTxData[1] = (canTxParameters.generalConfig.inverterOnOffCommand & 0x01) | ((canTxParameters.tripSettings.rcmuTripControl & 0x01) << 1) | ((canTxParameters.generalConfig.zecControl & 0x01) << 2) | ((canTxParameters.generalConfig.noOfPhases & 0x01) << 3) | ((canTxParameters.generalConfig.mpptMode & 0x0F) << 4);
                    CANTxData[2] = canTxParameters.startupSettings.gridLowerStart;
                    CANTxData[3] = (uint8_t)(canTxParameters.startupSettings.gridUpperStart-250);
                    // Added for testing
                    // CANTxData[3] = (uint8_t)(canTxParameters.startupSettings.gridUpperStart);
                    CANTxData[4] = canTxParameters.startupSettings.pvLowerStart;
                    CANTxData[5] = (canTxParameters.startupSettings.pvUpperStart & 0xFF);         // Lower byte
                    CANTxData[6] = (canTxParameters.startupSettings.pvUpperStart >> 8) & 0xFF;    // Upper byte
                    CANTxData[7] = canTxParameters.tripSettings.gridUnderVoltage; 
                }// end of sequence 1
                else if(sequenceNumberTx == 2){
                    /* Data in Sequence Number 2
                    * Byte 1: Sequence Number (indicates Sequence Number 2)
                    * Byte 2: Grid OverVoltage (250-280 V)
                    *         - Value at transmitter: (ActualValue * Multiplier) - Offset
                    *         - Example: ActualValue = 250 V
                    * Byte 3: Grid UnderFrequency (44-47 Hz)
                    * Byte 4: Grid OverFrequency (52-65 Hz)
                    * Bytes 5-6: PV OverVoltage (400-999 V)
                    * Byte 7: DC Link OverVoltage (400-500 V)
                    *         - Value at transmitter: (ActualValue * Multiplier) - Offset
                    *         - Example: ActualValue = 400 V
                    * Byte 8: PV Software OverCurrent (10-100 A)
                    *         - Example: ActualValue = 0 A
                    */
                    CANTxData[0] = sequenceNumberTx;  // Sequence Number
                    CANTxData[1] = (uint8_t)(canTxParameters.tripSettings.gridUpperVoltage - 250);
                    // Added for testing
                    // CANTxData[1] = (uint8_t)(canTxParameters.tripSettings.gridUpperVoltage);
                    CANTxData[2] = (uint8_t)(canTxParameters.tripSettings.gridLowerFrequency*10.0f-400.0f);
                    CANTxData[3] = (uint8_t)(canTxParameters.tripSettings.gridUpperFrequency*10.0f-400.0f);
                    CANTxData[4] = (canTxParameters.tripSettings.pvOverVoltage & 0xFF);        // Lower byte
                    CANTxData[5] = (canTxParameters.tripSettings.pvOverVoltage >> 8) & 0xFF;   // Upper byte
                    CANTxData[6] = (uint8_t)(canTxParameters.tripSettings.dcLinkOverVoltage - 400);
                    CANTxData[7] = canTxParameters.tripSettings.pvSoftwareOverCurrent;
                }// end of sequence 2
                else if(sequenceNumberTx == 3){
                    /* Data in Sequence Number 3
                    * Byte 1: Sequence Number (indicates Sequence Number 3)
                    * Byte 2: PV Hardware OverCurrent (10-100 A)
                    *         - Multiplier: 1
                    *         - Example: ActualValue = 0 A
                    *         - Note: To be implemented once changed
                    * Byte 3: Grid Software OverCurrent (10-100 A)
                    *         - Multiplier: 1
                    *         - Example: ActualValue = 0 A
                    * Byte 4: Grid Hardware OverCurrent (10-100 A)
                    *         - Multiplier: 1
                    *         - Example: ActualValue = 0 A
                    * Byte 5: Device ThermalTrip (50-100 °C)
                    *         - Multiplier: 1
                    *         - Example: ActualValue = 0 °C
                    *         - Note: Considered as PV inductor temperature
                    * Byte 6: HeatSink Thermal Trip (50-90 °C)
                    *         - Multiplier: 1
                    *         - Example: ActualValue = 0 °C
                    * Byte 7: Magnetics Thermal Trip (75-130 °C)
                    *         - Multiplier: 1
                    *         - Example: ActualValue = 0 °C
                    *         - Note: Considered as Grid inductor temperature
                    * Byte 8: Grid Voltage (0.9-1.1 with resolution of 0.01)
                    *         - Multiplier: 100
                    *         - Offset: 0
                    *         - Value at transmitter: (ActualValue * Multiplier) + Offset
                    *         - Example: ActualValue = 0
                    */

                    CANTxData[0] = sequenceNumberTx;  // Sequence Number
                    CANTxData[1] = canTxParameters.tripSettings.pvHardwareOverCurrent;
                    CANTxData[2] = canTxParameters.tripSettings.gridSoftwareOverCurrent;
                    CANTxData[3] = canTxParameters.tripSettings.gridHardwareOverCurrent;
                    CANTxData[4] = canTxParameters.tripSettings.pvInductorThermalTrip;
                    CANTxData[5] = canTxParameters.tripSettings.heatSinkThermalTrip;
                    CANTxData[6] = canTxParameters.tripSettings.gridInductorThermalTrip;
                    CANTxData[7] = (uint8_t)(roundf(canTxParameters.calSettings.gridVoltageMultiplier * 100));
                
                }// end of sequence 3
                else if(sequenceNumberTx == 4){
                    /* Data in Sequence Number 4: Value at Transmitter end will be: (ActualValue*Multiplier+Offset)
                    * Byte 1: Sequence Number
                    * Byte 2: Grid Current Calibration (0.9 - 1.1 with resolution of 0.01) (Offset: 0, Multiplier: 100) 
                    * Byte 3: PV Voltage Calibration (0.9-1.1 with resolution of 0.01) (Offset: 0, Multiplier: 100) 
                    * Byte 4: PV Voltage Offset (-10 to 10 V with resolution of 1V) (Offset: 10, Multiplier: 1) 
                    * Byte 5: PV Current Calibration (0.9 - 1.1 with resolution of 0.01) (Offset: 1, Multiplier: 100) 
                    * Byte 6: PV Current offset (-1.00 to 1.00 A with resolution of 0.01A) (Offset: 100, Multiplier: 100) 
                    * Byte 7: DC Link Voltage Multiplier (0.9 - 1.1 with resolution of 0.01) (Offset: 0, Multiplier: 100) 
                    * Byte 8: DC Voltage Offset (-10 to 10 V with resolution of 1V) (Offset: 10, Multiplier: 1) 
                    */
                    CANTxData[0] = sequenceNumberTx;  // Sequence Number
                    CANTxData[1] = (uint8_t)(roundf(canTxParameters.calSettings.gridCurrentMultiplier * 100));
                    CANTxData[2] = (uint8_t)(roundf(canTxParameters.calSettings.pvVoltageMultiplier * 100));
                    CANTxData[3] = (uint8_t)((canTxParameters.calSettings.pvVoltageOffset + 10) * 1);
                    CANTxData[4] = (uint8_t)(roundf(canTxParameters.calSettings.pvCurrentMultiplier * 100));
                    CANTxData[5] = (uint8_t)(roundf((canTxParameters.calSettings.pvCurrentOffset + 1.00f) * 100));
                    CANTxData[6] = (uint8_t)(roundf(canTxParameters.calSettings.dcLinkVoltageMultiplier * 100));
                    CANTxData[7] = (uint8_t)((canTxParameters.calSettings.dcVoltageOffset + 10) * 1);
                }// end of sequence 4
                else if(sequenceNumberTx == 5){
                    /* Data in Sequence Number 5: Value at Transmitter end will be: (ActualValue*Multiplier+Offset)
                    * Byte 1: Sequence Number
                    * Byte 2: Positive DC Link Voltage Multiplier (0.9 - 1.1 with resolution of 0.01) (Offset: 0, Multiplier: 100) 
                    * Byte 3: Positive DC Voltage Offset (-10 to 10 V with resolution of 1V) (Offset: 10, Multiplier: 1) 
                    * Byte 4: Negative DC Link Voltage Multiplier (0.9 - 1.1 with resolution of 0.01) (Offset: 0, Multiplier: 100) 
                    * Byte 5: Negative DC Voltage Offset (-10 to 10 V with resolution of 1V) (Offset: 10, Multiplier: 1) 
                    * Bytes 6-8: Active Power Control (100 - 1000000 W)
                    */
                    CANTxData[0] = sequenceNumberTx;  // Sequence Number
                    CANTxData[1] = (uint8_t)(roundf(canTxParameters.calSettings.positiveDcLinkVoltageMultiplier * 100));
                    CANTxData[2] = (uint8_t)((canTxParameters.calSettings.positiveDcVoltageOffset + 10) * 1);
                    CANTxData[3] = (uint8_t)(roundf(canTxParameters.calSettings.negativeDcLinkVoltageMultiplier * 100));
                    CANTxData[4] = (uint8_t)((canTxParameters.calSettings.negativeDcVoltageOffset + 10) * 1);
                    CANTxData[5] = (uint8_t)(canTxParameters.generalConfig.activePowerControl & 0xFF);         // Lower byte
                    CANTxData[6] = (uint8_t)((canTxParameters.generalConfig.activePowerControl >> 8) & 0xFF);  // Middle byte
                    CANTxData[7] = (uint8_t)((canTxParameters.generalConfig.activePowerControl >> 16) & 0xFF); // Upper byte
                }// end of sequence 5
                else if(sequenceNumberTx == 6){
                    /* Data in Sequence Number 6
                    * Byte 1: Sequence Number
                    * Byte 2: ZECCurrentMultiplier (0.9-1.1, res 0.01) (Offset: 0) --> Value at transmitter: ActualValue*100+Offset
                    * Byte 3: Residual Current Offset (0.9-1.1, res 0.01) (Offset: 100) --> Value at transmitter: ActualValue*100+Offset
                    * Byte 4: Inverter Mode (1: UnityPowerFactor, 2: ActivePowerControl, 3: ReactivePowerControl, 4: FixedPowerFactor)
                    * Byte 5: Fixed Power Factor (-1.0 to 1.0, res 0.01) (Offset: 100) --> Value at transmitter: ActualValue*100+Offset
                    * Byte 6: Restart Timer (seconds)
                    * Byte 7: Number of MPPT Trackers (1-10)
                    * Byte 8: Fixed power factor (leading 1/lagging 0 ) 
                    */

                    // ESP_LOGI("CAN Tx","tempValue: %u",tempValue);
                    float tempVal = roundf(((fabsf(canTxParameters.generalConfig.fixedPowerFactor))+1.0f)*100.0f);

                    CANTxData[0] = sequenceNumberTx;  // Sequence Number
                    CANTxData[1] = (uint8_t)(roundf(canTxParameters.calSettings.zecCurrentMultiplier * 100.0f));
                    CANTxData[2] = (uint8_t)(roundf(canTxParameters.calSettings.residualCurrentOffset * 100.0f)) + 100;
                    CANTxData[3] = canTxParameters.generalConfig.inverterMode;
                    CANTxData[4] = (uint8_t)(tempVal); //FPF val
                    CANTxData[5] = canTxParameters.tripSettings.restartTimer & 0xFF;       
                    CANTxData[6] = canTxParameters.generalConfig.noOfMPPTTrackers;
                    CANTxData[7] = canTxParameters.generalConfig.fixedPFType;
                }// end of sequence 6
                else if(sequenceNumberTx == 7){
                    /* Data in Sequence Number 7
                    * Byte 1: Sequence Number
                    * Bytes 2-4: Reactive Power Control (-1000000 to 1000000 W) (Offset: 1000000) --> Value at transmitter: ActualValue*1+Offset
                    * Bytes 5-7: Rated Power for the inverter (Offset: 0) --> Value at transmitter: ActualValue*1+Offset
                    * Byte 8: Residual Current Trip Multiplier (Offset: 100) --> Value at transmitter: ActualValue*1+Offset
                    */
                    uint32_t tempValue = (uint32_t)(canTxParameters.generalConfig.reactivePowerControl + 1000000);
                    
                    CANTxData[0] = sequenceNumberTx;  // Sequence Number
                    CANTxData[1] = tempValue & 0xFF;         // Least significant byte
                    CANTxData[2] = (tempValue >> 8) & 0xFF;  // Middle byte
                    CANTxData[3] = (tempValue >> 16) & 0xFF; // Most significant byte
                    CANTxData[4] = canTxParameters.generalConfig.ratedPower & 0xFF;         // Least significant byte
                    CANTxData[5] = (canTxParameters.generalConfig.ratedPower >> 8) & 0xFF;  // Middle byte
                    CANTxData[6] = (canTxParameters.generalConfig.ratedPower >> 16) & 0xFF; // Most significant byte
                    CANTxData[7] = (uint8_t)(roundf(canTxParameters.startupSettings.residualCurrentTripMultiplier * 100.0f));
                }// end of sequence 7
                else if(sequenceNumberTx == 8){
                    /* Data in Sequence Number 8
                    * Byte 1: Sequence Number
                    * Bytes 2-3: RIsoN Limit --> Value at transmitter: ActualValue*10
                    * Bytes 4-5: RIsoP Limit --> Value at transmitter: ActualValue*10
                    * Bytes 6-8: PV Low Power Trip (W)
                    */
                    uint16_t RisopInt =  (uint16_t)(roundf((canTxParameters.startupSettings.Risop*10.0f)));
                    uint16_t RisonInt =  (uint16_t)(roundf((canTxParameters.startupSettings.Rison*10.0f)));
                    uint32_t lowPowerInt = (uint32_t)(canTxParameters.tripSettings.pvLowPowerTrip);

                    CANTxData[0] = sequenceNumberTx;  // Sequence Number      
                    CANTxData[1] = RisonInt & 0xFF;  
                    CANTxData[2] = (RisonInt >> 8) & 0xFF; 
                    CANTxData[3] = RisopInt & 0xFF;  
                    CANTxData[4] = (RisopInt >> 8) & 0xFF; 
                    CANTxData[5] = lowPowerInt & 0xFF;  
                    CANTxData[6] = (lowPowerInt >> 8) & 0xFF; 
                    CANTxData[7] = (lowPowerInt >> 16) & 0xFF; 
                }// end of sequence 8
                messageSent = CANSendMessage(startupMsg,8,CANTxData);
                if(messageSent == 0)
                    // ESP_LOGI(CAN_TAG,"startupMsg Tx success");
                    ESP_LOGI(CAN_TAG, "startupMsg sequenceNumberTx sent success = %u", sequenceNumberTx);                
                else
                    ESP_LOGI(CAN_TAG,"startupMsg Tx Failed");
            }
            else if(canTxFlags.txChangeCfgEnable){
                switch (canTxFlags.changeCfgParam){
                    case PARAM_INVERTER_ON_OFF: {
                        // Handle ON/OFF command
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = canTxParameters.generalConfig.inverterOnOffCommand; 
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_INVERTER_ON_OFF
                    case PARAM_MPPT_MODE: {
                        // Handle MPPT mode setting
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = canTxParameters.generalConfig.mpptMode; 
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_MPPT_MODE
                    case PARAM_GRID_LOWER_START: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = canTxParameters.startupSettings.gridLowerStart; 
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_GRID_LOWER_START
                    case PARAM_GRID_UPPER_START: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = (canTxParameters.startupSettings.gridUpperStart - 250); 
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_GRID_UPPER_START
                    case PARAM_PV_LOWER_START: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = canTxParameters.startupSettings.pvLowerStart; 
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_PV_LOWER_START
                    case PARAM_PV_UPPER_START: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = (canTxParameters.startupSettings.pvUpperStart & 0xFF); // Lower byte
                        CANTxData[2] = (canTxParameters.startupSettings.pvUpperStart >> 8) & 0xFF;    // Upper byte 
                        for(n=3;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_PV_UPPER_START
                    case PARAM_RESIDUAL_CURRENT_SCALE: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = (uint8_t)((roundf)(canTxParameters.startupSettings.residualCurrentTripMultiplier*100.0f));
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_RESIDUAL_CURRENT_LOWER
                    case PARAM_ZERO_EXPORT_CONTROL: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = canTxParameters.generalConfig.zecControl;
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_RESIDUAL_CURRENT_UPPER
                    case PARAM_RISO_N_UPPER: {
                        uint16_t RisonInt = (uint16_t)(canTxParameters.startupSettings.Rison*10);
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = (RisonInt & 0xFF);          // Lower byte
                        CANTxData[2] = (RisonInt >> 8) & 0xFF;     // Upper byte 
                        for(n=3;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_RISO_N_UPPER
                    case PARAM_RISO_P_UPPER: {
                        uint16_t RisopInt = (uint16_t)(canTxParameters.startupSettings.Risop*10);
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = (RisopInt & 0xFF);          // Lower byte
                        CANTxData[2] = (RisopInt >> 8) & 0xFF;     // Upper byte 
                        for(n=3;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_RISO_P_UPPER
                    case PARAM_GRID_UNDERVOLTAGE: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = canTxParameters.tripSettings.gridUnderVoltage; 
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_GRID_UNDERVOLTAGE
                    case PARAM_GRID_OVERVOLTAGE: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = (canTxParameters.tripSettings.gridUpperVoltage - 250); 
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_GRID_OVERVOLTAGE
                    case PARAM_GRID_LOWER_FREQ: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = (uint8_t)(canTxParameters.tripSettings.gridLowerFrequency*10.0f-400.0f); 
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_GRID_LOWER_FREQ
                    case PARAM_GRID_UPPER_FREQ: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = (uint8_t)(canTxParameters.tripSettings.gridUpperFrequency*10.0f-400.0f);
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_GRID_UPPER_FREQ
                    case PARAM_PV_OVERVOLTAGE: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = (canTxParameters.tripSettings.pvOverVoltage & 0xFF);          // Lower byte
                        CANTxData[2] = (canTxParameters.tripSettings.pvOverVoltage >> 8) & 0xFF;     // Upper byte 
                        for(n=3;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_PV_OVERVOLTAGE
                    case PARAM_DC_LINK_OVERVOLTAGE: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = (canTxParameters.tripSettings.dcLinkOverVoltage - 400); 
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_DC_LINK_OVERVOLTAGE
                    case PARAM_PV_SW_OVERCURRENT: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = canTxParameters.tripSettings.pvSoftwareOverCurrent; 
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_PV_SW_OVERCURRENT
                    case PARAM_PV_HW_OVERCURRENT: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = canTxParameters.tripSettings.pvHardwareOverCurrent; 
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_PV_HW_OVERCURRENT
                    case PARAM_GRID_SW_OVERCURRENT: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = canTxParameters.tripSettings.gridSoftwareOverCurrent; 
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_GRID_SW_OVERCURRENT
                    case PARAM_GRID_HW_OVERCURRENT: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = canTxParameters.tripSettings.gridHardwareOverCurrent; 
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_GRID_HW_OVERCURRENT
                    case PARAM_PV_INDUCTOR_THERMAL_TRIP: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = canTxParameters.tripSettings.pvInductorThermalTrip; 
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_DEVICE_THERMAL_TRIP
                    case PARAM_HEATSINK_THERMAL_TRIP: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = canTxParameters.tripSettings.heatSinkThermalTrip; 
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_HEATSINK_THERMAL_TRIP
                    case PARAM_GRID_INDUCTOR_THERMAL_TRIP: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = canTxParameters.tripSettings.gridInductorThermalTrip; 
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_MAGNETICS_THERMAL_TRIP
                    case PARAM_RESTART_TIMER: {
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = canTxParameters.tripSettings.restartTimer;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_RESTART_TIMER
                    case PARAM_GRID_VOLTAGE_SCALE: {
                        tempInt = (uint8_t)((roundf)(canTxParameters.calSettings.gridVoltageMultiplier*100.0f));
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = tempInt;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_GRID_VOLTAGE_SCALE
                    case PARAM_GRID_CURRENT_SCALE: {
                        tempInt = (uint8_t)((roundf)(canTxParameters.calSettings.gridCurrentMultiplier*100.0f));
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = tempInt;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_GRID_CURRENT_SCALE
                    case PARAM_PV_VOLTAGE_SCALE: {
                        tempInt = (uint8_t)((roundf)(canTxParameters.calSettings.pvVoltageMultiplier*100.0f));
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = tempInt;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_PV_VOLTAGE_SCALE
                    case PARAM_PV_VOLTAGE_OFFSET: {
                        tempInt = (uint8_t)(canTxParameters.calSettings.pvVoltageOffset + 10);
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = tempInt;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_PV_VOLTAGE_OFFSET
                    case PARAM_PV_CURRENT_SCALE: {
                        tempInt = (uint8_t)((roundf)(canTxParameters.calSettings.pvCurrentMultiplier*100.0f));
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = tempInt;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_PV_CURRENT_SCALE
                    case PARAM_PV_CURRENT_OFFSET: {
                        tempInt = (uint8_t)((roundf)(canTxParameters.calSettings.pvCurrentOffset*100.0f)) + 100;
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = tempInt;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_PV_CURRENT_OFFSET
                    case PARAM_DC_LINK_VOLTAGE_SCALE: {
                        tempInt = (uint8_t)((roundf)(canTxParameters.calSettings.dcLinkVoltageMultiplier*100.0f));
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = tempInt;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_DC_LINK_VOLTAGE_SCALE
                    case PARAM_DC_VOLTAGE_OFFSET: {
                        tempInt = (uint8_t)(canTxParameters.calSettings.dcVoltageOffset + 10);
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = tempInt;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_DC_VOLTAGE_OFFSET
                    case PARAM_DC_LINK_POS_VOLTAGE_SCALE: {
                        tempInt = (uint8_t)((roundf)(canTxParameters.calSettings.positiveDcLinkVoltageMultiplier*100.0f));
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = tempInt;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_DC_LINK_POS_VOLTAGE_SCALE
                    case PARAM_DC_POS_VOLTAGE_OFFSET: {
                        tempInt = (uint8_t)(canTxParameters.calSettings.positiveDcVoltageOffset + 10);
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = tempInt;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_DC_POS_VOLTAGE_OFFSET
                    case PARAM_DC_LINK_NEG_VOLTAGE_SCALE: {
                        tempInt = (uint8_t)((roundf)(canTxParameters.calSettings.negativeDcLinkVoltageMultiplier*100.0f));
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = tempInt;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_DC_LINK_NEG_VOLTAGE_SCALE
                    case PARAM_DC_NEG_VOLTAGE_OFFSET: {
                        tempInt = (uint8_t)(canTxParameters.calSettings.negativeDcVoltageOffset + 10);
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = tempInt;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_DC_NEG_VOLTAGE_OFFSET
                    case PARAM_ZEC_CURRENT_SCALE: {
                        tempInt = (uint8_t)((roundf)(canTxParameters.calSettings.zecCurrentMultiplier*100.0f));
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = tempInt;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_LOAD_CURRENT_SCALE
                    case PARAM_RESIDUAL_CURRENT_OFFSET: {
                        tempInt = (uint8_t)((roundf)(canTxParameters.calSettings.residualCurrentOffset*100.0f)) + 100;
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = tempInt;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_RESIDUAL_CURRENT_SCALE
                    case PARAM_INVERTER_MODE: {
                        // Send Inverter Mode instead
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = canTxParameters.generalConfig.inverterMode;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_UPF_MODE
                    case PARAM_ACTIVE_POWER_CONTROL: {
                        uint32_t powerValInt = canTxParameters.generalConfig.activePowerControl;
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = (powerValInt & 0xFF);          // Lower byte
                        CANTxData[2] = (powerValInt >> 8) & 0xFF;     // Middle byte 
                        CANTxData[3] = (powerValInt >> 16) & 0xFF;     // Middle byte 
                        for(n=4;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_ACTIVE_POWER_CONTROL
                    case PARAM_REACTIVE_POWER_CONTROL: {
                        uint32_t powerValInt = (uint32_t)(canTxParameters.generalConfig.reactivePowerControl + 1000000);
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = (powerValInt & 0xFF);          // Lower byte
                        CANTxData[2] = (powerValInt >> 8) & 0xFF;     // Middle byte 
                        CANTxData[3] = (powerValInt >> 16) & 0xFF;     // Middle byte 
                        for(n=4;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_REACTIVE_POWER_CONTROL
                    case PARAM_FIXED_POWER_FACTOR: {
                        tempInt = (uint8_t)((roundf)((fabsf(canTxParameters.generalConfig.fixedPowerFactor))*100.0f)) + 100;
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = tempInt;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_FIXED_POWER_FACTOR
                    case PARAM_INVERTER_RATED_POWER: {
                        uint32_t powerValInt = canTxParameters.generalConfig.ratedPower;
                        CANTxData[0] = canTxFlags.changeCfgParam;     // Sequence Number
                        CANTxData[1] = (powerValInt & 0xFF);          // Lower byte   
                        CANTxData[2] = (powerValInt >> 8) & 0xFF;     // Middle byte 
                        CANTxData[3] = (powerValInt >> 16) & 0xFF;     // Middle byte 
                        for(n=4;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    } // end of case PARAM_INVERTER_RATED_POWER
                    case PARAM_PV_LOW_POWER_TRIP:{
                        uint32_t powerValInt = canTxParameters.tripSettings.pvLowPowerTrip;
                        CANTxData[0] = canTxFlags.changeCfgParam;     // Sequence Number
                        CANTxData[1] = (powerValInt & 0xFF);          // Lower byte   
                        CANTxData[2] = (powerValInt >> 8) & 0xFF;     // Middle byte 
                        CANTxData[3] = (powerValInt >> 16) & 0xFF;     // Middle byte 
                        for(n=4;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    }// end of case PARAM_PV_LOW_POWER_TRIP
                    case PARAM_RCMU_TRIP:{
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = canTxParameters.tripSettings.rcmuTripControl & 0x01;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    }// end of case PARAM_RCMU_TRIP
                    case PARAM_NUM_MPPT_TRACKERS:{
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = canTxParameters.generalConfig.noOfMPPTTrackers;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    }// end of case PARAM_NUM_MPPT_TRACKERS
                    case PARAM_NUM_OF_PHASES:{
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = canTxParameters.generalConfig.noOfPhases;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    }// end of case PARAM_NUM_OF_PHASES
                    case PARAM_FPF_TYPE:{
                        CANTxData[0] = canTxFlags.changeCfgParam;  // Sequence Number
                        CANTxData[1] = canTxParameters.generalConfig.fixedPFType;    // kept as single byte for now
                        for(n=2;n<8;n++)
                            CANTxData[n] = 0xFF;
                        break;
                    }
                    default: {
                        // Handle unknown parameter
                        break;
                    } // end of default case
                }// end of switch statement
                messageSent = CANSendMessage(changeConfigMsg,8,CANTxData);
                if(messageSent == 0)
                    // ESP_LOGI(CAN_TAG,"startupMsg Tx success");
                    ESP_LOGI(CAN_TAG, "changeCfg parameter sent success = %u", canTxFlags.changeCfgParam);
                else
                    ESP_LOGI(CAN_TAG,"changeCfg Tx Failed");
            }
        }// end of 10ms timer
        /*********************** CAN Transmission Code : END ********************************/
        //Mutex exchange variables 
        if(xSemaphoreTake(mutex, (TickType_t) 0) == pdTRUE){
            // Copy the received CAN message to shared memory
            if(localModifiedFlag != mutexUpdateParam.modifiedFlag && canTxFlags.txChangeCfgEnable == 0){
                memcpy(&canUpdateParams, &mutexUpdateParam, sizeof(updateParamsStruct));
                localModifiedFlag = mutexUpdateParam.modifiedFlag;
            }

            memcpy(&mutexPecParams, &pecParameters,sizeof(pecParametersStruct));
            memcpy(&canTxParameters, &mutexConfigurationData, sizeof(configurationDataStruct));

            // Update the phase info mutex variable
            if(phase_info_core1 != NOT_RECEIVED){
                phase_info_mutex = phase_info_core1;
            }

            // Update internetStatus variable
            if(mutexInternetStatus)
                internetStatus = 1;
            else
                internetStatus = 0;
            // Unlock the mutex after writing to shared memory
            xSemaphoreGive(mutex);
        }

        // // Test code for checking parameters received from DSP
        // static uint16_t timer3sec = 0;
        // static bool testFaultFlag = false;
        // if(testFaultFlag == false){
        //     pecParameters.phaseIndependentData.inverterFault++;
        //     if(pecParameters.phaseIndependentData.inverterFault > 10)
        //         pecParameters.phaseIndependentData.inverterFault = 1;
        // }
        // else{
        //     pecParameters.phaseIndependentData.inverterFault = 0;
        // }
        // timer3sec++;
        // if(timer3sec >= 6000){
        //     timer3sec = 0;
        //     // printUpdateParams(&canUpdateParams);
        //     printPecParameters(&pecParameters);
        //     // printConfigurationParameters(&canTxParameters);
        //     if(testFaultFlag){
        //         testFaultFlag = false;
        //     }
        //     else{
        //         testFaultFlag = true;
        //     }
        // }// end of timer3sec
    }// end of while
}


