#ifndef VALIDATE_MESSAGE_H
#define VALIDATE_MESSAGE_H

#include <stdint.h>
#include <stddef.h>

// Define ErrorMessageCodeEnumType 
typedef enum {
    VALID_MSG = 0,
    JSON_ARRAY_NOT_FOUND,
    INVALID_JSON_FORMAT,
    JSON_ARRAY_ELEMENTS_OUT_OF_RANGE,
    INVALID_MESSAGE_TYPE_ID,
    INVALID_CALL_ERROR_FORMAT,
    INVALID_MESSAGE_ID,
    INVALID_ACTION,
    INVALID_PAYLOAD,
    NOT_SUPPORTED,
    CHANGE_CONFIGURATION_PAYLOAD_ERROR,
    CHANGE_CONFIGURATION_RANGE_ERROR,
    ENERGY_DATA_PAYLOAD_ERROR,
    ENERGY_DATA_RANGE_ERROR,
    FAILED_TO_ALLOCATE_MEMORY,
    FAILED_TO_FETCH_ENERGY,
    INVALID_DATA_REQUESTED,
    INVALID_YEAR_DATA_REQUESTED,
    INVALID_MONTH_DATA_REQUESTED,
    INVALID_DATE_DATA_REQUESTED,
    INVALID_MSG = 255,
} ErrorMessageCodeEnumType;

// Define ConnectorStatusEnumType
typedef enum {
    CALL_ =4,
    CALL_RESULT_= 3, 
    CALL_ERROR_ = 5,
} MSGSizeEnumType;

// Define ConnectorStatusEnumType
typedef enum {
    CALL =2,
    CALL_RESULT= 3, 
    CALL_ERROR = 4,
} MSGEnumType;

extern ErrorMessageCodeEnumType validate_json_string(char *msg, char **error_uuid);


#endif // VALIDATE_MESSAGE_H