#ifndef FORM_MESSAGE_H
#define FORM_MESSAGE_H

#include <stdint.h>
#include "../../components/MQTT_lib/Operations/ValidateMessage.h"

extern char* create_json_call_string(const char *action, cJSON *payload);
extern char* create_json_call_result_string(const char *messageId, cJSON *payload);
extern void send_json_call_error(const char *messageId, ErrorMessageCodeEnumType error_codes);


#endif // FORM_MESSAGE_H