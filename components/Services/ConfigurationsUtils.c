#include "esp_timer.h"  // Include for esp_timer_get_time()
#include "../../main/main.h"  // Include for save_data_to_NVS function prototype
#include "nvs_flash.h"  // Include for NVS functions
#include "esp_log.h"  // Include for logging
#include <sys/stat.h> // for stat()
#include "esp_spiffs.h"

/**
 * @brief Initializes the updateParams structure to default values.
 *
 * This function resets the `updateParams` structure by:
 * - Setting the count of pending updates to 0.
 * - Clearing source, NVS update flag, and modified flag.
 * - Resetting all flags in the `configurationParam` sub-structure to 0,
 *   indicating that no configuration fields are pending update.
 *
 * It is typically called at startup or after a successful save operation
 * to ensure the update tracking structure is clean and ready for new changes.
 *
 * @note This function does not affect the actual configuration values,
 *       only the update tracking mechanism.
 */
void initialize_updateParams(void)
{
    updateParams.count = 0;
    updateParams.source = 0;
    updateParams.nvsUpdate = 0;
    updateParams.mqttUpdate = 0;

    // updateParams.modifiedFlag = 0;

    // Set all flags in configurationParam to 0
    configurationParamStruct *cfg = &updateParams.configurationParam;
    
    cfg->inverterOnOff = 0;
    cfg->mpptMode = 0;
    cfg->gridLowerStart = 0;
    cfg->gridUpperStart = 0;
    cfg->pvLowerStart = 0;
    cfg->pvUpperStart = 0;
    cfg->residualCurrentScale = 0;
    cfg->zeroExportControl = 0;
    cfg->fixedPFType = 0;

    cfg->risoNUpper = 0;
    cfg->risoPUpper = 0;
    cfg->gridUndervoltage = 0;
    cfg->gridOvervoltage = 0;
    cfg->gridLowerFreq = 0;
    cfg->gridUpperFreq = 0;
    cfg->pvOvervoltage = 0;
    cfg->dcLinkOvervoltage = 0;

    cfg->pvSwOvercurrent = 0;
    cfg->pvHwOvercurrent = 0;
    cfg->gridSwOvercurrent = 0;
    cfg->gridHwOvercurrent = 0;
    cfg->pvInductorThermalTrip = 0;
    cfg->heatsinkThermalTrip = 0;
    cfg->gridInductorThermalTrip = 0;
    cfg->restartTimer = 0;

    cfg->gridVoltageScale = 0;
    cfg->gridCurrentScale = 0;
    cfg->pvVoltageScale = 0;
    cfg->pvVoltageOffset = 0;
    cfg->pvCurrentScale = 0;
    cfg->pvCurrentOffset = 0;
    cfg->dcLinkVoltageScale = 0;
    cfg->dcVoltageOffset = 0;

    cfg->dcLinkPosVoltageScale = 0;
    cfg->dcPosVoltageOffset = 0;
    cfg->dcLinkNegVoltageScale = 0;
    cfg->dcNegVoltageOffset = 0;
    cfg->zecCurrentScale = 0;
    cfg->residualCurrentOffset = 0;
    cfg->inverterMode = 0;
    cfg->activePowerControl = 0;

    cfg->reactivePowerControl = 0;
    cfg->fixedPowerFactor = 0;
    cfg->inverterRatedPower = 0;
    cfg->pvLowPowerTrip = 0;
    cfg->rcmuTrip = 0;
    cfg->numMpptTrackers = 0;
    cfg->numOfPhases = 0;
}

/**
 * @brief Writes updated configuration parameters to NVS.
 *
 * This function checks which configuration parameters have been modified
 * by evaluating the flags in the `updateParams.configurationParam` structure.
 * For each parameter with its corresponding flag set to 1, the function saves
 * the updated value to Non-Volatile Storage (NVS) using the `save_data_to_NVS()` helper.
 * 
 * After a parameter is saved, its flag is cleared and the `updateParams.count`
 * is decremented. This ensures only modified parameters are written and tracked.
 *
 * The function uses appropriate NVS data types like `NVS_TYPE_U8`, `NVS_TYPE_U16`,
 * `NVS_TYPE_U32`, `NVS_TYPE_I8`, and `NVS_TYPE_BLOB` based on the parameter type.
 *
 * @note Ensure the NVS handle is opened before calling this function and closed afterward. (Done in helper function)
 */
void update_config_nvs(){
    uint8_t temp = 0;

    // General Config
    if(updateParams.configurationParam.numOfPhases){
        temp = core0params.generalConfig.noOfPhases;
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_GEN_PHASES, &temp, sizeof(temp), NVS_TYPE_U8);
    }
    if(updateParams.configurationParam.fixedPFType){
        temp = core0params.generalConfig.fixedPFType;
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_GEN_PF_TYPE, &temp, sizeof(temp), NVS_TYPE_U8);
    }
    if(updateParams.configurationParam.inverterRatedPower){
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_GEN_PWR, &core0params.generalConfig.ratedPower, sizeof(core0params.generalConfig.ratedPower), NVS_TYPE_U32);
    }
    if(updateParams.configurationParam.numMpptTrackers){
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_GEN_MPPT, &core0params.generalConfig.noOfMPPTTrackers, sizeof(core0params.generalConfig.noOfMPPTTrackers), NVS_TYPE_U8);
    }
    if(updateParams.configurationParam.inverterMode){
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_GEN_MODE, &core0params.generalConfig.inverterMode, sizeof(core0params.generalConfig.inverterMode), NVS_TYPE_U8);
    }
    if(updateParams.configurationParam.mpptMode){
        temp = core0params.generalConfig.mpptMode;
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_GEN_MPPTMODE, &temp, sizeof(temp), NVS_TYPE_U8);
    }
    if(updateParams.configurationParam.inverterOnOff){
        temp = core0params.generalConfig.inverterOnOffCommand;
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_GEN_ONOFF, &temp, sizeof(temp), NVS_TYPE_U8);
    }
    if(updateParams.configurationParam.zeroExportControl){
        temp = core0params.generalConfig.zecControl;
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_GEN_ZEC, &temp, sizeof(temp), NVS_TYPE_U8);
    }
    if(updateParams.configurationParam.activePowerControl){
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_GEN_APWR, &core0params.generalConfig.activePowerControl, sizeof(core0params.generalConfig.activePowerControl), NVS_TYPE_U32);
    }
    if(updateParams.configurationParam.reactivePowerControl){
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_GEN_RPWR, &core0params.generalConfig.reactivePowerControl, sizeof(core0params.generalConfig.reactivePowerControl), NVS_TYPE_I32);
    }
    if(updateParams.configurationParam.fixedPowerFactor){
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_GEN_PF, &core0params.generalConfig.fixedPowerFactor, sizeof(core0params.generalConfig.fixedPowerFactor), NVS_TYPE_BLOB);
    }

    // Startup Settings
    if(updateParams.configurationParam.pvLowerStart){
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_STRT_PV_L, &core0params.startupSettings.pvLowerStart, sizeof(core0params.startupSettings.pvLowerStart), NVS_TYPE_U8);
    }
    if(updateParams.configurationParam.pvUpperStart){
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_STRT_PV_U, &core0params.startupSettings.pvUpperStart, sizeof(core0params.startupSettings.pvUpperStart), NVS_TYPE_U16);
    }
    if(updateParams.configurationParam.gridLowerStart){
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_STRT_GRD_L, &core0params.startupSettings.gridLowerStart, sizeof(core0params.startupSettings.gridLowerStart), NVS_TYPE_U8);
    }
    if(updateParams.configurationParam.gridUpperStart){
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_STRT_GRD_U, &core0params.startupSettings.gridUpperStart, sizeof(core0params.startupSettings.gridUpperStart), NVS_TYPE_U16);
    }
    if(updateParams.configurationParam.residualCurrentScale){
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_STRT_RCMULT, &core0params.startupSettings.residualCurrentTripMultiplier, sizeof(core0params.startupSettings.residualCurrentTripMultiplier), NVS_TYPE_BLOB);
    }
    if(updateParams.configurationParam.risoPUpper){
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_STRT_RISOP, &core0params.startupSettings.Risop, sizeof(core0params.startupSettings.Risop), NVS_TYPE_BLOB);
    }
    if(updateParams.configurationParam.risoNUpper){
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_STRT_RISON, &core0params.startupSettings.Rison, sizeof(core0params.startupSettings.Rison), NVS_TYPE_BLOB);
    }

    // Trip Settings
    if (updateParams.configurationParam.pvOvervoltage) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_TRP_PV_OV, &core0params.tripSettings.pvOverVoltage, sizeof(core0params.tripSettings.pvOverVoltage), NVS_TYPE_U16);
    }
    if (updateParams.configurationParam.dcLinkOvervoltage) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_TRP_DC_OV, &core0params.tripSettings.dcLinkOverVoltage, sizeof(core0params.tripSettings.dcLinkOverVoltage), NVS_TYPE_U16);
    }
    if (updateParams.configurationParam.gridUndervoltage) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_TRP_GRD_UV, &core0params.tripSettings.gridUnderVoltage, sizeof(core0params.tripSettings.gridUnderVoltage), NVS_TYPE_U8);
    }
    if (updateParams.configurationParam.gridOvervoltage) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_TRP_GRD_OV, &core0params.tripSettings.gridUpperVoltage, sizeof(core0params.tripSettings.gridUpperVoltage), NVS_TYPE_U16);
    }
    if (updateParams.configurationParam.gridLowerFreq) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_TRP_GRD_FL, &core0params.tripSettings.gridLowerFrequency, sizeof(core0params.tripSettings.gridLowerFrequency), NVS_TYPE_BLOB);
    }
    if (updateParams.configurationParam.gridUpperFreq) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_TRP_GRD_FH, &core0params.tripSettings.gridUpperFrequency, sizeof(core0params.tripSettings.gridUpperFrequency), NVS_TYPE_BLOB);
    }
    if (updateParams.configurationParam.pvSwOvercurrent) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_TRP_PV_SW_OC, &core0params.tripSettings.pvSoftwareOverCurrent, sizeof(core0params.tripSettings.pvSoftwareOverCurrent), NVS_TYPE_U8);
    }
    if (updateParams.configurationParam.pvHwOvercurrent) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_TRP_PV_HW_OC, &core0params.tripSettings.pvHardwareOverCurrent, sizeof(core0params.tripSettings.pvHardwareOverCurrent), NVS_TYPE_U8);
    }
    if (updateParams.configurationParam.gridSwOvercurrent) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_TRP_GRD_SW_OC, &core0params.tripSettings.gridSoftwareOverCurrent, sizeof(core0params.tripSettings.gridSoftwareOverCurrent), NVS_TYPE_U8);
    }
    if (updateParams.configurationParam.gridHwOvercurrent) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_TRP_GRD_HW_OC, &core0params.tripSettings.gridHardwareOverCurrent, sizeof(core0params.tripSettings.gridHardwareOverCurrent), NVS_TYPE_U8);
    }
    if (updateParams.configurationParam.pvInductorThermalTrip) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_TRP_PV_TMP, &core0params.tripSettings.pvInductorThermalTrip, sizeof(core0params.tripSettings.pvInductorThermalTrip), NVS_TYPE_U8);
    }
    if (updateParams.configurationParam.heatsinkThermalTrip) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_TRP_HS_TMP, &core0params.tripSettings.heatSinkThermalTrip, sizeof(core0params.tripSettings.heatSinkThermalTrip), NVS_TYPE_U8);
    }
    if (updateParams.configurationParam.gridInductorThermalTrip) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_TRP_GRD_TMP, &core0params.tripSettings.gridInductorThermalTrip, sizeof(core0params.tripSettings.gridInductorThermalTrip), NVS_TYPE_U8);
    }
    if (updateParams.configurationParam.restartTimer) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_TRP_RST_TM, &core0params.tripSettings.restartTimer, sizeof(core0params.tripSettings.restartTimer), NVS_TYPE_U16);
    }
    if (updateParams.configurationParam.rcmuTrip) {
        temp = core0params.tripSettings.rcmuTripControl;
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_TRP_RCMU, &temp, sizeof(temp), NVS_TYPE_U8);
    }
    if (updateParams.configurationParam.pvLowPowerTrip) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_TRP_PV_LP, &core0params.tripSettings.pvLowPowerTrip, sizeof(core0params.tripSettings.pvLowPowerTrip), NVS_TYPE_U32);
    }

    // Calibration Settings
    if (updateParams.configurationParam.pvVoltageOffset) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_CAL_PVVOFF, &core0params.calSettings.pvVoltageOffset, sizeof(core0params.calSettings.pvVoltageOffset), NVS_TYPE_I8);
    }
    if (updateParams.configurationParam.pvCurrentOffset) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_CAL_PVCOFF, &core0params.calSettings.pvCurrentOffset, sizeof(core0params.calSettings.pvCurrentOffset), NVS_TYPE_BLOB);
    }
    if (updateParams.configurationParam.dcVoltageOffset) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_CAL_DCVOFF, &core0params.calSettings.dcVoltageOffset, sizeof(core0params.calSettings.dcVoltageOffset), NVS_TYPE_I8);
    }
    if (updateParams.configurationParam.dcPosVoltageOffset) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_CAL_PDVOFF, &core0params.calSettings.positiveDcVoltageOffset, sizeof(core0params.calSettings.positiveDcVoltageOffset), NVS_TYPE_I8);
    }
    if (updateParams.configurationParam.dcNegVoltageOffset) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_CAL_NDVOFF, &core0params.calSettings.negativeDcVoltageOffset, sizeof(core0params.calSettings.negativeDcVoltageOffset), NVS_TYPE_I8);
    }
    if (updateParams.configurationParam.residualCurrentOffset) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_CAL_RCOFF, &core0params.calSettings.residualCurrentOffset, sizeof(core0params.calSettings.residualCurrentOffset), NVS_TYPE_BLOB);
    }
    if (updateParams.configurationParam.pvVoltageScale) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_CAL_PVVMUL, &core0params.calSettings.pvVoltageMultiplier, sizeof(core0params.calSettings.pvVoltageMultiplier), NVS_TYPE_BLOB);
    }
    if (updateParams.configurationParam.pvCurrentScale) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_CAL_PVCMUL, &core0params.calSettings.pvCurrentMultiplier, sizeof(core0params.calSettings.pvCurrentMultiplier), NVS_TYPE_BLOB);
    }
    if (updateParams.configurationParam.dcLinkVoltageScale) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_CAL_DCLMUL, &core0params.calSettings.dcLinkVoltageMultiplier, sizeof(core0params.calSettings.dcLinkVoltageMultiplier), NVS_TYPE_BLOB);
    }
    if (updateParams.configurationParam.dcLinkPosVoltageScale) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_CAL_PDCLMUL, &core0params.calSettings.positiveDcLinkVoltageMultiplier, sizeof(core0params.calSettings.positiveDcLinkVoltageMultiplier), NVS_TYPE_BLOB);
    }
    if (updateParams.configurationParam.dcLinkNegVoltageScale) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_CAL_NDCLMUL, &core0params.calSettings.negativeDcLinkVoltageMultiplier, sizeof(core0params.calSettings.negativeDcLinkVoltageMultiplier), NVS_TYPE_BLOB);
    }
    if (updateParams.configurationParam.gridVoltageScale) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_CAL_GRDVMUL, &core0params.calSettings.gridVoltageMultiplier, sizeof(core0params.calSettings.gridVoltageMultiplier), NVS_TYPE_BLOB);
    }
    if (updateParams.configurationParam.gridCurrentScale) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_CAL_GRDCMUL, &core0params.calSettings.gridCurrentMultiplier, sizeof(core0params.calSettings.gridCurrentMultiplier), NVS_TYPE_BLOB);
    }
    if (updateParams.configurationParam.zecCurrentScale) {
        save_data_to_NVS(CONFIGURATIONS, NVS_KEY_CAL_ZECCMUL, &core0params.calSettings.zecCurrentMultiplier, sizeof(core0params.calSettings.zecCurrentMultiplier), NVS_TYPE_BLOB);
    }
}