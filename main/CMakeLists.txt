# idf_component_register(SRCS
#                     INCLUDE_DIRS ".")

set(EMBED_FILES "") # Initialize an empty list for files to embed

# Conditionally append files to the list based on configuration
# if(CONFIG_WS_OVER_TLS_MUTAL_AUTH)
#     list(APPEND EMBED_FILES
#         "certs/client_cert.pem"
#         "certs/ca_cert.pem"
#         "certs/client_key.pem")
#endif()

# For testing purpose we are using CA of wss://echo.websocket.events
# if(CONFIG_WS_OVER_TLS_SERVER_AUTH)
    # list(APPEND EMBED_FILES
    #     "certs/ca_certificate_public_domain.pem")
    # target_add_binary_data(${COMPONENT_TARGET} "certs/ca_certificate_public_domain.pem" TEXT)
# endif()

# Register the componentS with source files, include dirs, and any conditionally added embedded files
idf_component_register(SRCS "main.c"
                            "../components/BLE_lib/BleFunctions.c"
                            "../components/MQTT_lib/Operations/FormMessage.c"
                            "../components/MQTT_lib/Operations/ValidateMessage.c"
                            "../components/MQTT_lib/MQTT/MQTTtask.c"
                            "../components/NVS_lib/FetchNVSData.c"
                            "../components/CAN_lib/CANUtils.c"
                            "../components/CAN_lib/CANTask.c"
                            "../components/NVS_lib/SaveNVSData.c"
                            "../components/SPIFFS_lib/SPIFFSUtils.c"
                            "../components/WiFi_lib/WiFiUtils.c"
                            "../components/SPIFFS_lib/EnqueueingMsg.c"
                            "../components/SPIFFS_lib/DequeueingMsg.c" 
                            "../components/CAN_lib/CANFunctions.c"
                            "../components/Services/EnergyLogging.c"
                            "../components/MQTT_lib/Messages/ConfigurationData.c"
                            "../components/Services/TimestampUtils.c"
                            "../components/I2C_lib/I2CFunctions.c"
                            "../components/MQTT_lib/Messages/InverterFaultData.c"
                            "../components/MQTT_lib/Messages/InverterPeriodicData.c"
                            "../components/MQTT_lib/Messages/GridPowerPeriodicData.c"
                            "../components/MQTT_lib/Messages/EnergyData.c"   
                            "../components/Services/ConfigurationsUtils.c"    
                            "../components/Services/GeneralConfigUtils.c"    
                            "../components/Services/FaultLogging.c"
                        INCLUDE_DIRS "."
                        EMBED_TXTFILES "${EMBED_FILES}")
