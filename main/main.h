#ifndef MAIN_H
#define MAIN_H

#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "cJSON.h"
#include "time.h"
#include "nvs_flash.h"
#include "esp_wifi.h"

extern uint8_t sync_time(void);
extern uint8_t set_time_from_external_rtc(void);
extern char* get_current_timestamp(void);
extern void update_power_array(void);
extern void reset_power_array_func(void);
extern void update_inverter_fault(void);
/* Project details */
#define VERSION "2.19"
#define NOT_SET 0

/* Tags for Logging */
#define CAN_TAG "CAN"
#define NVS_TAG "NVS"
#define TIME_TAG "Time"
#define WIFI_TAG "Wi-Fi"
#define SPIFFS_TAG "SPIFFS"
#define MQTT_TAG "MQTT"
#define BLE_TAG "BLE"
#define ENERGY_TAG "Energy"
#define MAIN_TAG "Main"
#define TEST_TAG "Test"
#define I2C_TAG "I2C"

extern char *json_response;

/* Tasks */
extern void can_task(void *pvParameters);
extern TaskHandle_t process_OCPP_msg_handler;

extern void generateUUID(char *uuid);
extern void print_file_entries(const char* file_path);
extern size_t count_lines_in_file(const char *file_path);
extern int remove_oldest_message(const char *file_path);
extern int compare_timestamps(const char *ts1, const char *ts2);
extern bool is_expired(const char *expiry_date);
extern void log_energy(void);
extern float get_energy_from_date(int date, int month, int year);
extern float* get_energy_values_from_month_and_year(int month, int year, int *count);
extern float* get_energy_values_from_year(int year, int *count);
extern float* get_energy_values_from_year_range(int year_start, int year_end, int *count);

/* Context related functions*/
extern void check_nvs_memory();
extern void load_NVS_data();
extern void load_NVS_config_data();
extern void save_data_to_NVS(const char *namespace_name, const char *key, void *value, size_t length, nvs_type_t datatype);
extern void erase_nvs();
extern void erase_spiffs();
extern void init_spiffs();
extern bool store_message(const char *request_message, const char* file_path);
extern int handle_response_message(const char *response_uuid);
extern void read_entire_file(const char *file_path);
extern char* get_queued_request_messages();
extern char* extract_uuid_from_json_response(const char *json_response);
extern char* get_action_from_uuid(const char *uuid);
extern void delete_entry(const char *msg);
extern bool parseAndUpdateFlags(const char *inputMeasurands, bool updateInNVS);
extern void print_file_entries(const char* file_path);
extern bool delete_request_message(const char *msg);
// NVS namespaces
#define CONFIGURATIONS "Cfg"
// Keys for configurations namespace
#define INSTALL_DATE "InstallDate" 
#define INSTALL_MONTH "InstallMonth"
#define INSTALL_YEAR "InstallYear"
#define ENERGY_DB_CRETAED "EnDbCreated"

#define ENERGY_DATA "EnergyData"
// Keys for energy data namespace
#define DAILY_ENERGY "DailyEnergy"
#define MONTHLY_ENERGY "MonthlyEnergy" 
#define YEARLY_ENERGY "YearlyEnergy"
#define ENERGY_DATE "EnergyDate"
#define ENERGY_MONTH "EnergyMonth"
#define ENERGY_YEAR "EnergyYear"

// Namespace for general data
#define GENERAL_CONFIG "GeneralConfig"
// Keys for general data namespace
#define NVS_SSID "NVS_SSID"
#define NVS_PASSWORD "NVS_Pass"
#define NVS_SERIAL_NUMBER "NVS_SNo"
#define NVS_GRID_POWER "NVS_GridPower"

// Configuration Data
// 1. General Configurations
#define NVS_KEY_GEN_PHASES    "GEN_PHASES"
#define NVS_KEY_GEN_PWR       "GEN_PWR"
#define NVS_KEY_GEN_MPPT      "GEN_MPPT"
#define NVS_KEY_GEN_MODE      "GEN_MODE"
#define NVS_KEY_GEN_MPPTMODE  "GEN_MPMODE"
#define NVS_KEY_GEN_ONOFF     "GEN_ONOFF"
#define NVS_KEY_GEN_ZEC       "GEN_ZEC"
#define NVS_KEY_GEN_APWR      "GEN_APWR"
#define NVS_KEY_GEN_RPWR      "GEN_RPWR"
#define NVS_KEY_GEN_PF        "GEN_PF"
#define NVS_KEY_GEN_PF_TYPE   "GEN_PFTYPE"

// 2. Start
#define NVS_KEY_STRT_PV_L     "STRT_PVL"
#define NVS_KEY_STRT_PV_U     "STRT_PVU"
#define NVS_KEY_STRT_GRD_L    "STRT_GRDL"
#define NVS_KEY_STRT_GRD_U    "STRT_GRDU"
#define NVS_KEY_STRT_RCMULT   "STRT_RCMULT"
#define NVS_KEY_STRT_RISOP    "STRT_RISOP"
#define NVS_KEY_STRT_RISON    "STRT_RISON"

// 3. Trip Settings
#define NVS_KEY_TRP_PV_OV     "TRP_PVOV"
#define NVS_KEY_TRP_DC_OV     "TRP_DCOV"
#define NVS_KEY_TRP_GRD_UV    "TRP_GRDUV"
#define NVS_KEY_TRP_GRD_OV    "TRP_GRDOV"
#define NVS_KEY_TRP_GRD_FL    "TRP_GRDFL"
#define NVS_KEY_TRP_GRD_FH    "TRP_GRDFH"
#define NVS_KEY_TRP_PV_SW_OC  "TRP_PVSWOC"
#define NVS_KEY_TRP_PV_HW_OC  "TRP_PVHWOC"
#define NVS_KEY_TRP_GRD_SW_OC "TRP_GRDSWOC"
#define NVS_KEY_TRP_GRD_HW_OC "TRP_GRDHWOC"
#define NVS_KEY_TRP_PV_TMP    "TRP_PVTMP"
#define NVS_KEY_TRP_HS_TMP    "TRP_HSTMP"
#define NVS_KEY_TRP_GRD_TMP   "TRP_GRDTMP"
#define NVS_KEY_TRP_RST_TM    "TRP_RSTTM"
#define NVS_KEY_TRP_RCMU      "TRP_RCMU"
#define NVS_KEY_TRP_PV_LP     "TRP_PVLP"

// 4. Calibration
#define NVS_KEY_CAL_PVVOFF    "CAL_PVVOFF"
#define NVS_KEY_CAL_PVCOFF    "CAL_PVCOFF"
#define NVS_KEY_CAL_DCVOFF    "CAL_DCVOFF"
#define NVS_KEY_CAL_PDVOFF    "CAL_PDVOFF"
#define NVS_KEY_CAL_NDVOFF    "CAL_NDVOFF"
#define NVS_KEY_CAL_RCOFF     "CAL_RCOFF"

#define NVS_KEY_CAL_PVVMUL    "CAL_PVVMUL"
#define NVS_KEY_CAL_PVCMUL    "CAL_PVCMUL"
#define NVS_KEY_CAL_DCLMUL    "CAL_DCLMUL"
#define NVS_KEY_CAL_PDCLMUL   "CAL_PDCLMUL"
#define NVS_KEY_CAL_NDCLMUL   "CAL_NDCLMUL"
#define NVS_KEY_CAL_GRDVMUL   "CAL_GRDVMUL"
#define NVS_KEY_CAL_GRDCMUL   "CAL_GRDCMUL"
#define NVS_KEY_CAL_ZECCMUL   "CAL_ZECCMUL"


/* Date and Time related variables */
extern void set_esp32_time_from_string(const char *timestamp);
extern char* read_esp32_time();
extern int compare_timestamps(const char *ts1, const char *ts2);

// Enum for RSSI categories
typedef enum {
    POOR = 1,
    FAIR,
    GOOD,
    EXCELLENT
} SignalStrength;

/* SPIFFS related variables */
#define RETRY_INTERVAL        20
#define RETRY_INTERVAL_10_SEC 10
#define NO_OF_RETRIES         3

#define MAX_REQUEST_MESSAGES  100

extern size_t file_entries;
extern uint8_t powerArrayDate;
extern int fault_entries;

extern uint8_t phase_info_mutex;
extern uint8_t phase_info_core0;

extern bool isInvalidTime;

/* Files */
#define REQ_FILE_PATH "/spiffs/req.txt"
#define TEMP_REQ_FILE_PATH "/spiffs/temp.txt"
#define ENERGY_PATH "/spiffs/energy.txt"

#define MAX_FAULT_ENTRIES 50
#define FAULT_LOG_PATH "/spiffs/fault_log.txt"
#define TEMP_FAULT_LOG_PATH "/spiffs/fault_log_temp.txt"

/* Websocket related variables */
#define SEND_TIMEOUT pdMS_TO_TICKS(100)  // 100 ms timeout
typedef struct {
    uint8_t internet_status : 1;
    uint8_t websocket_status : 1;
    uint8_t rssi : 3;
} StatusFlags;
extern StatusFlags temp;

#define MSG_BUFFER 1500
#define TOTAL_LINE 2048

// buffer related constants
#define DEQUE_MSG_BUFFER 2000

/* internet and Network related variables */
#define TOTAL_NAP 8
//status
#define wait_30s_connection 1
#define disconnected 2
#define ssids_not_exchanged_yet 3
#define ssids_exchanged 4
#define connection_established 5
#define internet_is_active 6
// JAP connected 
#define connected 1
#define not_connected 2
extern wifi_ap_record_t scanned_networks[];
extern TaskHandle_t core_0_task_handler;

// Declaration of the enums for the GTSI universal charger starts from here 

// Enum for device type
typedef enum {
    DC = 1,
    Type2AC,
    AC001,
    GTSI
} deviceType;

// Enum for numberOfPhases
typedef enum {
    singlePhase = 1,
    threePhase
} numOfPhases;

// Enum for configMonth
typedef enum {
    Jan = 1,
    Feb,
    Mar, 
    Apr,
    May, 
    Jun, 
    July, 
    Aug, 
    Sept, 
    Oct, 
    Nov, 
    Dec
} month_name;

// first Time Configuration variables
typedef struct{
    bool first_time_configured;
    deviceType device_type;
    char date[10];
    char time[10];
    numOfPhases num_of_phases;
    uint8_t num_of_pvStrings:4;
    uint8_t num_of_mppts:4;
    uint8_t dynamic_power_sharing:2;
    char rated_power[10];
    char serial_number[20]; 
}firstTimeConfig;

extern firstTimeConfig FirstTimeConfig;
// Energy related variables
typedef struct{
    float daily;
    float monthly;
    float yearly;
    uint8_t date;
    uint8_t month;
    uint16_t year;
    uint16_t end_year;
    uint8_t install_date;
    uint8_t install_month;
    uint16_t install_year;
    uint8_t delete_date;
    uint8_t delete_month;
    uint16_t delete_year; 
    uint8_t updated_install_date : 1;
}EnergyData;
extern EnergyData energy;
extern EnergyData localEnergy;
extern bool is_energy_date_today(nvs_handle_t nvs_handle);
extern void create_energy_database(); 

#define DEFAULT_INSTALL_DATE 1
#define DEFAULT_INSTALL_MONTH 6
#define DEFAULT_INSTALL_YEAR 2025
#define ENERGY_MAX_YEARS 25
// Energy related variables
typedef struct{
    uint8_t is_date_time_set : 1;
    uint8_t is_nvs_data_loaded : 1;
    uint8_t is_external_date_time_set : 1;
    uint8_t energy_database_created;
    // Added for testing
    uint8_t is_mqtt_broker_connected:1;
    uint8_t is_serial_number_updated:1;
    uint8_t is_mqtt_initialized:1;
    uint8_t is_wifi_initialized:1;
    uint8_t is_nvs_config_data_loaded:1;
}Flags;
extern Flags flag;

// Source of Configuration change
#define LAGGING_FPF    0
#define LEADING_FPF    1

// Configuration Parameters
typedef struct{
    uint8_t noOfPhases:1;
    uint32_t ratedPower; 
    uint8_t noOfMPPTTrackers;           // Value 1-10
    uint8_t inverterMode;               // Inverter Mode (1-4)
    uint8_t mpptMode: 4;                
    uint8_t inverterOnOffCommand: 1;    // Bit 1
    uint8_t zecControl:1;
    uint32_t activePowerControl;             // Range 100 - 1000000 W
    int32_t reactivePowerControl;        // Range -1000000 to 1000000 W (offset: 1000000, multiplier: 1)
    float fixedPowerFactor;             // Range -1.0 to 1.0 with resolution of 0.01 (offset: 0, multiplier: 100)
    uint8_t fixedPFType:1;
}generalConfigStruct;

typedef struct{
    uint8_t pvLowerStart;          // Range 50-250 V
    uint16_t pvUpperStart;         // Range 350-999 V
    uint8_t gridLowerStart;        // Range 180-210 V
    uint16_t gridUpperStart;        // Range 250-280 V
    float residualCurrentTripMultiplier;
    float Risop;
    float Rison;
}startupStruct;    

typedef struct{
    uint16_t pvOverVoltage;        // Range 400-999 V
    uint16_t dcLinkOverVoltage;     // Range 400-500 V (offset: 400)
    uint8_t gridUnderVoltage;      // Range 180-210 V
    uint16_t gridUpperVoltage;      // Range 250-280 V (offset: 250)
    float gridLowerFrequency;    // Range 44-47 Hz
    float gridUpperFrequency;    // Range 52-65 Hz
    uint8_t pvSoftwareOverCurrent; // Range 10-100 A
    uint8_t pvHardwareOverCurrent;     // Range 10-100 A
    uint8_t gridSoftwareOverCurrent;   // Range 10-100 A
    uint8_t gridHardwareOverCurrent;   // Range 10-100 A
    uint8_t pvInductorThermalTrip;         // Range 50-100 deg C
    uint8_t heatSinkThermalTrip;       // Range 50-90 deg C
    uint8_t gridInductorThermalTrip;      // Range 75-130 deg C
    uint16_t restartTimer;               // Restart Timer (in sec)
    uint8_t rcmuTripControl:1;
    uint32_t pvLowPowerTrip;
}tripStruct;

typedef struct{
    // Offsets
    int8_t pvVoltageOffset;            // Range -10 to 10 V with resolution of 1 V (offset: 10, multiplier: 1)
    float pvCurrentOffset;             // Range -1.00 to 1.00 A with resolution of 0.01 A (offset: 100, multiplier: 100)
    int8_t dcVoltageOffset;            // Range -10 to 10 V with resolution of 1 V (offset: 10, multiplier: 1)
    int8_t positiveDcVoltageOffset;          // Range -10 to 10 V with resolution of 1 V (offset: 10, multiplier: 1)
    int8_t negativeDcVoltageOffset;          // Range -10 to 10 V with resolution of 1 V (offset: 10, multiplier: 1)
    float residualCurrentOffset;

    // Multipliers
    float pvVoltageMultiplier;        // Range 0.9 - 1.1 with resolution of 0.01 (multiplier: 100)
    float pvCurrentMultiplier;        // Range 0.9 - 1.1 with resolution of 0.01 (multiplier: 100)
    float dcLinkVoltageMultiplier;     // Range 0.9 - 1.1 with resolution of 0.01 (multiplier: 100)
    float positiveDcLinkVoltageMultiplier;   // Range 0.9 - 1.1 with resolution of 0.01 (multiplier: 100)
    float negativeDcLinkVoltageMultiplier;   // Range 0.9 - 1.1 with resolution of 0.01 (multiplier: 100)
    
    float gridVoltageMultiplier;    // Range 0.9 - 1.1 with resolution of 0.01 (multiplier: 100)
    float gridCurrentMultiplier;      // Range 0.9 - 1.1 with resolution of 0.01 (multiplier: 100)
    float zecCurrentMultiplier;
}calibrationStruct;

typedef struct{
    generalConfigStruct generalConfig;
    startupStruct startupSettings;
    tripStruct tripSettings;
    calibrationStruct calSettings;
}configurationDataStruct;

extern configurationDataStruct core0params;
extern configurationDataStruct mutexConfigurationData;

// Live Parameters
typedef struct{
    uint8_t gridStatus : 1;
    uint8_t pvStatus : 1;
    uint8_t inverterStatus : 1;
    uint8_t inverterFault : 5;
}phaseIndependentDataStruct;

typedef struct{
    phaseIndependentDataStruct phaseIndependentData;
    float gridVoltages[3];
    float gridCurrents[3];
    float gridFrequencies[3];
    // Powers
    float solarPower;
    float gridPower;
    float reactivePower;
    // DC Link Voltage
    float dcLinkVoltage;
    // Residual Current
    float residualCurrent;
    // DC Link Voltages
    float vdcp;
    float vdcn;
    float iLoad[3];
    // Temperatures
    float tempHeatSink;
    float tempGridInd;
    float tempPVInd;
    // IMD Resistances
    float Risop;
    float Rison;
    // PV Voltages
    // Vpv1 to Vpv10
    float vpv[10];
    // Ipv1 to Ipv10
    float ipv[10];
    
    uint8_t majorSWVersion;
    uint8_t minorSWVersion;

    uint8_t canComm:1;
    uint8_t dataReceived:1;
}pecParametersStruct;

extern pecParametersStruct pecParams;
extern pecParametersStruct mutexPecParams; 

typedef struct {
    uint8_t inverterOnOff             : 1;
    uint8_t mpptMode                  : 1;
    uint8_t gridLowerStart            : 1;
    uint8_t gridUpperStart            : 1;
    uint8_t pvLowerStart              : 1;
    uint8_t pvUpperStart              : 1;
    uint8_t residualCurrentScale      : 1;
    uint8_t zeroExportControl         : 1;

    uint8_t risoNUpper                : 1;
    uint8_t risoPUpper                : 1;
    uint8_t gridUndervoltage          : 1;
    uint8_t gridOvervoltage           : 1;
    uint8_t gridLowerFreq             : 1;
    uint8_t gridUpperFreq             : 1;
    uint8_t pvOvervoltage             : 1;
    uint8_t dcLinkOvervoltage         : 1;

    uint8_t pvSwOvercurrent           : 1;
    uint8_t pvHwOvercurrent           : 1;
    uint8_t gridSwOvercurrent         : 1;
    uint8_t gridHwOvercurrent         : 1;
    uint8_t pvInductorThermalTrip     : 1;
    uint8_t heatsinkThermalTrip       : 1;
    uint8_t gridInductorThermalTrip   : 1;
    uint8_t restartTimer              : 1;

    uint8_t gridVoltageScale          : 1;
    uint8_t gridCurrentScale          : 1;
    uint8_t pvVoltageScale            : 1;
    uint8_t pvVoltageOffset           : 1;
    uint8_t pvCurrentScale            : 1;
    uint8_t pvCurrentOffset           : 1;
    uint8_t dcLinkVoltageScale        : 1;
    uint8_t dcVoltageOffset           : 1;

    uint8_t dcLinkPosVoltageScale     : 1;
    uint8_t dcPosVoltageOffset        : 1;
    uint8_t dcLinkNegVoltageScale     : 1;
    uint8_t dcNegVoltageOffset        : 1;
    uint8_t zecCurrentScale           : 1;
    uint8_t residualCurrentOffset     : 1;
    uint8_t inverterMode              : 1;
    uint8_t activePowerControl        : 1;

    uint8_t reactivePowerControl      : 1;
    uint8_t fixedPowerFactor          : 1;
    uint8_t fixedPFType               : 1; 
    uint8_t inverterRatedPower        : 1;
    uint8_t pvLowPowerTrip            : 1;
    uint8_t rcmuTrip                  : 1;
    uint8_t numMpptTrackers           : 1;
    uint8_t numOfPhases               : 1;
} configurationParamStruct;

typedef struct{
    uint8_t count;
    uint8_t source:2;
    uint8_t nvsUpdate:1;
    uint8_t modifiedFlag:1;
    uint8_t mqttUpdate:1;
    configurationParamStruct configurationParam;
}updateParamsStruct;
extern updateParamsStruct updateParams; 

extern updateParamsStruct mutexUpdateParam;
// Source of Configuration change
#define SRC_BLE     1
#define SRC_MQTT    2

// Configuration Parameters
#define SINGLE_PHASE 0
#define THREE_PHASE  1
#define NOT_RECEIVED 2

// Configurations Utils
extern void initialize_updateParams(void);
extern void update_config_nvs();
extern SemaphoreHandle_t mutex;

extern char mcuVersion[];

#define MAX_SSID_LENGTH 33
#define MAX_PASSWORD_LENGTH 64
#define MAX_SERIAL_NUMBER_LENGTH 32
#define POWER_ARRAY_LENGTH 288
extern char selected_ssid[];
extern char selected_pass[];

extern void update_wifi_params(void);
extern void update_serial_number(void);
extern void update_installation_date(void);
extern bool connected_internet;
extern bool mutexInternetStatus; 
extern char serial_number[];
extern bool sendFirstTimeMQTTCfgData;
extern bool send_change_cfg_installation_date;
extern float grid_power[];
extern time_t current_time;
extern struct tm timeinfo;
extern void fetch_keys_from_general_namespace();
extern void printUpdateParams(const updateParamsStruct *params);
extern void printPecParameters(const pecParametersStruct *pecParameters);
extern void printConfigurationParameters(const configurationDataStruct *config);

typedef struct{
   uint8_t faultCode:5;
   char occurredAt[25];
   char clearedAt[25];
   uint8_t faultStatus:3;
} inverterFaultStruct;
extern inverterFaultStruct invFault;

#define IDLE     0
#define ONGOING  1
#define CLEARED  2

// Fault logging functions
extern int count_fault_entries(void);
extern void log_fault(inverterFaultStruct *fault);
extern void log_new_fault(inverterFaultStruct *fault);
extern void update_fault_cleared_time_latest(const inverterFaultStruct *fault); 
extern void update_cleared_at_of_latest_fault(const char *new_clearedAt); 
extern inverterFaultStruct* read_all_faults_from_file(int *count_out);
extern void clear_all_faults(void); 

extern QueueHandle_t energy_queue;

#endif  // MAIN_H