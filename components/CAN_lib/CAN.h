#ifndef CAN_H
#define CAN_H

#include <stdint.h>
#include "../../main/main.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"
#include <string.h>
#include "stdio.h"
#include "math.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

typedef enum {
    PARAM_INVERTER_ON_OFF = 1,                  // 1: ON=1, OFF=0
    PARAM_MPPT_MODE,                            // 2
    PARAM_GRID_LOWER_START,                     // 3: 180–210 V
    PARAM_GRID_UPPER_START,                     // 4: 250–280 V
    PARAM_PV_LOWER_START,                       // 5: 50–250 V
    PARAM_PV_UPPER_START,                       // 6: 350–999 V
    PARAM_RESIDUAL_CURRENT_SCALE,               // 7: 1.0–2.0 (res 0.01)
    PARAM_ZERO_EXPORT_CONTROL,                  // 8
    PARAM_RISO_N_UPPER,                         // 9: in kOhm
    PARAM_RISO_P_UPPER,                         // 10: in kOhm
    PARAM_GRID_UNDERVOLTAGE,                    // 11: 180–210 V
    PARAM_GRID_OVERVOLTAGE,                     // 12: 250–280 V
    PARAM_GRID_LOWER_FREQ,                      // 13: 44–47 Hz
    PARAM_GRID_UPPER_FREQ,                      // 14: 52–65 Hz
    PARAM_PV_OVERVOLTAGE,                       // 15: 400–999 V
    PARAM_DC_LINK_OVERVOLTAGE,                  // 16: 400–500 V
    PARAM_PV_SW_OVERCURRENT,                    // 17: 10–100 A
    PARAM_PV_HW_OVERCURRENT,                    // 18: 10–100 A
    PARAM_GRID_SW_OVERCURRENT,                  // 19: 10–100 A
    PARAM_GRID_HW_OVERCURRENT,                  // 20: 10–100 A
    PARAM_PV_INDUCTOR_THERMAL_TRIP,             // 21: 75–130 °C
    PARAM_HEATSINK_THERMAL_TRIP,                // 22: 50–90 °C
    PARAM_GRID_INDUCTOR_THERMAL_TRIP,           // 23: 75–130 °C
    PARAM_RESTART_TIMER,                        // 24: in seconds
    PARAM_GRID_VOLTAGE_SCALE,                   // 25: 0.9–1.1 (res 0.01)
    PARAM_GRID_CURRENT_SCALE,                   // 26: 0.9–1.1 (res 0.01)
    PARAM_PV_VOLTAGE_SCALE,                     // 27: 0.9–1.1 (res 0.01)
    PARAM_PV_VOLTAGE_OFFSET,                    // 28: -10 to 10 V
    PARAM_PV_CURRENT_SCALE,                     // 29: 0.9–1.1 (res 0.01)
    PARAM_PV_CURRENT_OFFSET,                    // 30: -1.00 to 1.00 A
    PARAM_DC_LINK_VOLTAGE_SCALE,                // 31: 0.9–1.1 (res 0.01)
    PARAM_DC_VOLTAGE_OFFSET,                    // 32: -10 to 10 V
    PARAM_DC_LINK_POS_VOLTAGE_SCALE,            // 33: 0.9–1.1 (res 0.01)
    PARAM_DC_POS_VOLTAGE_OFFSET,                // 34: -10 to 10 V
    PARAM_DC_LINK_NEG_VOLTAGE_SCALE,            // 35: 0.9–1.1 (res 0.01)
    PARAM_DC_NEG_VOLTAGE_OFFSET,                // 36: -10 to 10 V
    PARAM_ZEC_CURRENT_SCALE,                    // 37: 0.9–1.1 (res 0.01)
    PARAM_RESIDUAL_CURRENT_OFFSET,              // 38: -1.0 to 1.0 (res 0.01)
    PARAM_INVERTER_MODE,                        // 39: Inverter Mode (enum or bitfield based)
    PARAM_ACTIVE_POWER_CONTROL,                 // 40: 100–1,000,000 W
    PARAM_REACTIVE_POWER_CONTROL,               // 41: -1,000,000 to +1,000,000 W
    PARAM_FIXED_POWER_FACTOR,                   // 42: -1.0 to 1.0 (res 0.01)
    PARAM_INVERTER_RATED_POWER,                 // 43: Set via Serial Number
    PARAM_PV_LOW_POWER_TRIP,                    // 44: in W
    PARAM_RCMU_TRIP,                            // 45: Trip flag/control
    PARAM_NUM_MPPT_TRACKERS,                    // 46: number of MPPT trackers
    PARAM_NUM_OF_PHASES,                        // 47: number of phases      
    PARAM_FPF_TYPE,                             // 48: Fixed Power Factor Type (0: Lagging, 1: Leading)
} ConfigParamEnum;

// CAN Application code specific structure
typedef struct{
    uint8_t txStartupMsgEnable : 1;
    uint8_t txResetDone : 1;
    uint8_t txChangeCfgEnable : 1;
    uint8_t startupMsgFlag : 1;
    uint8_t changeCfgParam;
}canTxFlagsStruct;
extern canTxFlagsStruct canTxFlags;
extern configurationDataStruct canTxParameters;
extern uint8_t internetStatus;
extern pecParametersStruct pecParameters;

// CAN Identifiers
#define pecPeriodicMsg  0x01
#define changeConfigMsg 0x02
#define startupMsg      0x03
#define ackReqCmdMsg    0x04
#define mcuPeriodicMsg  0x05

#define ackDSP          0x00
#define reqDSP          0x01
#define commandDSP      0x02
#define dataDSP         0x03
#define dataMCU         0x03

// #define configData
#define performReset    0x01
#define reqStartupData 0x01

// Data DSP Enum Values
#define energyOneMinuteData 0x01


extern void timer_init(void);
extern TaskHandle_t can_task_handler;
extern TaskHandle_t energy_task_handler;
extern void can_task(void *pvParameters); 
extern void energy_task(void *pvParameters); 

extern uint8_t testStatusFlag;

#define ENABLE       1
#define DISABLE      0

#define COUNT_TWO_SEC 2000

#endif