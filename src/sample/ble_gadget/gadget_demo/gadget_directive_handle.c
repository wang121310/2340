/*
 * Copyright (C) 2019 Amazon.com, Inc. or its affiliates.  All rights reserved.
 *
 * PROPRIETARY/CONFIDENTIAL.  USE IS SUBJECT TO LICENSE TERMS.
 */

#include <stdio.h>

#include "gadget_directive_handle.h"
#include "trace.h"
#include "string.h"
#include "gpio_handle.h"
#include "gadget_app.h"
/*
    Section: Gadget Include
*/
#include "pb_encode.h"
#include "pb_decode.h"
#include "directiveParser.pb.h"
#include "eventParser.pb.h"
#include "controlEnvelope.pb.h"
#include "alexaDiscoveryDiscoverResponseEvent.pb.h"
#include "alexaDiscoveryDiscoverDirective.pb.h"
#include "alexaGadgetMusicDataTempoDirective.pb.h"
#include "alertsDeleteAlertDirective.pb.h"
#include "alertsSetAlertDirective.pb.h"
#include "alexaGadgetSpeechDataSpeechmarksDirective.pb.h"
#include "alexaGadgetStateListenerStateUpdateDirective.pb.h"
#include "notificationsSetIndicatorDirective.pb.h"
#include "notificationsClearIndicatorDirective.pb.h"
#include "customBlinkDirective.pb.h"
#include "customBlinkEvent.pb.h"
#include "customBlinkDirectivePayload.pb.h"
#include "crypto.h"
#include "cJSON.h"
#include "GadgetCommon.h"

/*
    Section: Gadget Globals
*/

directive_DirectiveParserProto directive_parser_envelope =
    directive_DirectiveParserProto_init_default;
alexaDiscovery_DiscoverDirectiveProto discover_directive_envelope =
    alexaDiscovery_DiscoverDirectiveProto_init_default;
alexaDiscovery_DiscoverResponseEventProto discover_response_event_envelope =
    alexaDiscovery_DiscoverResponseEventProto_init_default;
alerts_DeleteAlertDirectiveProto deletealert_envelope =
    alerts_DeleteAlertDirectiveProto_init_default;
alerts_SetAlertDirectiveProto setalert_envelope = alerts_SetAlertDirectiveProto_init_default;
alexaGadgetMusicData_TempoDirectiveProto tempo_envelope =
    alexaGadgetMusicData_TempoDirectiveProto_init_default;
alexaGadgetSpeechData_SpeechmarksDirectiveProto speechmarks_envelope =
    alexaGadgetSpeechData_SpeechmarksDirectiveProto_init_default;
alexaGadgetStateListener_StateUpdateDirectiveProto stateupdate_envelope =
    alexaGadgetStateListener_StateUpdateDirectiveProto_init_default;
notifications_SetIndicatorDirectiveProto setnotifications_envelope =
    notifications_SetIndicatorDirectiveProto_init_default;
notifications_ClearIndicatorDirectiveProto clearnotifications_envelope =
    notifications_ClearIndicatorDirectiveProto_init_default;
custom_customBlinkDirectiveProto customblink_envelope =
    custom_customBlinkDirectiveProto_init_default;
customEvent_CustomBlinkEventProto custom_event_envelope =
    customEvent_CustomBlinkEventProto_init_default;
ControlEnvelope control_envelope =
    ControlEnvelope_init_default;

uint8_t buffer[600];
uint8_t gadgetDSN[32] = AMA_LOCAL_DEVICE_SERIAL;
char *gadgetAmazonDeviceType = AMA_LOCAL_DEVICE_TYPE;
char *gadgetAmazonDeviceToken = AMA_DEVICE_TOKEN;
uint8_t hashOutBuffer[32];
uint32_t ulHashLength = sizeof(hashOutBuffer);
char hexArray[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
bool isTimerExist = false;
AMAData local_data;
/*
    Section: Business Logic
*/

void gadget_set_name(char *deviceName)
{
// Use device name as DSN for demo purpose.
    size_t max_len = sizeof(gadgetDSN);
    strncpy(gadgetDSN, deviceName, max_len);
    gadgetDSN[max_len - 1] = '\0';
}

static void createDeviceSecret(char *deviceDSN, char *amazonDeviceToken, char *deviceSecret,
                               uint8_t deviceSecretLength)
{
    uint32_t index = 0;
    uint8_t xErrCode = 0;
    uint8_t *hashInBuffer = NULL;
//    char c;

    hashInBuffer = (uint8_t *) malloc(sizeof(uint8_t) * (strlen(deviceDSN) + strlen(
                                                             amazonDeviceToken)));
    for (index = 0; index < strlen(deviceDSN); index++)
    {
        hashInBuffer[index] = *(deviceDSN + index);
    }
    for (index = 0; index < strlen(amazonDeviceToken); index++)
    {
        hashInBuffer[strlen(deviceDSN) + index] = *(amazonDeviceToken + index);
    }

    xComputeSHA256Hash(hashInBuffer, strlen(deviceDSN) + strlen(amazonDeviceToken), &hashOutBuffer,
                       &ulHashLength);
    if (xErrCode == 0)
    {
        APP_PRINT_INFO0("\nHASH SUCCESS\n");
        int v;
        for (index = 0; index < 32; index++)
        {
            v = hashOutBuffer[index] & 0xFF;
            *(deviceSecret + (index * 2)) = hexArray[v >> 4];
            *(deviceSecret + (index * 2 + 1)) = hexArray[v & 0x0F];
        }
        *(deviceSecret + (index * 2)) = '\0';
    }
    else
    {
        APP_PRINT_INFO0("\nHASH ERROR\n");
    }

    free(hashInBuffer);
    hashInBuffer = NULL;
    return;
}

uint16_t encode_sample_discover_response_event(void)
{
    uint8_t capabilities_count;
    uint8_t supportedtypes_count;
    uint8_t deviceSecretLength = 32;
    //Add an extra byte at the end to put a null terminator
    uint8_t *deviceSecret = (uint8_t *) calloc(sizeof(uint8_t), deviceSecretLength * 2 + 1);

    APP_PRINT_INFO0("\nCreating discover response event:\n");
    pb_ostream_t stream = pb_ostream_from_buffer(buffer, sizeof(buffer));
    strcpy(discover_response_event_envelope.event.header.namespace, "Alexa.Discovery");
    strcpy(discover_response_event_envelope.event.header.name, "Discover.Response");

    discover_response_event_envelope.event.payload.endpoints_count = 1;
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].endpointId, gadgetDSN); //dsn
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].friendlyName,
           AMA_LOCAL_DEVICE_NAME); //gadgetname
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].description,
           "Bee2DK"); //not used in discovery
    //strcpy(discover_response_event_envelope.event.payload.endpoints[0].manufacturerName, "TestManu"); //manufacturer
    capabilities_count = 0;
    supportedtypes_count = 0;
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].type,
           "AlexaInterface");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].interface,
           "Alexa.Gadget.StateListener");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].version,
           "1.0");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].configuration.supportedTypes[supportedtypes_count++].name,
           "timeinfo");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].configuration.supportedTypes[supportedtypes_count++].name,
           "timers");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].configuration.supportedTypes[supportedtypes_count++].name,
           "alarms");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].configuration.supportedTypes[supportedtypes_count++].name,
           "reminders");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].configuration.supportedTypes[supportedtypes_count++].name,
           "wakeword");
    discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].configuration.supportedTypes_count
        = supportedtypes_count;
    capabilities_count++;
    supportedtypes_count = 0;
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].type,
           "AlexaInterface");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].interface,
           "Alerts");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].version,
           "1.1");
    discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].configuration.supportedTypes_count
        = supportedtypes_count;
    capabilities_count++;
    supportedtypes_count = 0;
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].type,
           "AlexaInterface");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].interface,
           "Notifications");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].version,
           "1.0");
    discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].configuration.supportedTypes_count
        = supportedtypes_count;
    capabilities_count++;
    supportedtypes_count = 0;
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].type,
           "AlexaInterface");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].interface,
           "Alexa.Gadget.MusicData");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].version,
           "1.0");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].configuration.supportedTypes[supportedtypes_count++].name,
           "tempo");
    discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].configuration.supportedTypes_count
        = supportedtypes_count;
    capabilities_count++;
    supportedtypes_count = 0;
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].type,
           "AlexaInterface");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].interface,
           "Alexa.Gadget.SpeechData");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].version,
           "1.0");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].configuration.supportedTypes[supportedtypes_count++].name,
           "viseme");
    discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].configuration.supportedTypes_count
        = supportedtypes_count;
    capabilities_count++;
    supportedtypes_count = 0;

    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].type,
           "AlexaInterface");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].interface,
           "Custom.Blink");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].version,
           "1.0");
    discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].configuration.supportedTypes_count
        = supportedtypes_count;
    capabilities_count++;
    supportedtypes_count = 0;
//    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].type, "AlexaInterface");
//    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].interface, "Custom.Event");
//    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].version, "1.0");
//    strcpy(discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].configuration.supportedTypes[supportedtypes_count++].name,
//           "flash");
//    discover_response_event_envelope.event.payload.endpoints[0].capabilities[capabilities_count].configuration.supportedTypes_count = supportedtypes_count;
//    capabilities_count++;
//    supportedtypes_count = 0;

    discover_response_event_envelope.event.payload.endpoints[0].capabilities_count = capabilities_count;
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].additionalIdentification.firmwareVersion,
           "1");
    //Compute hash
    createDeviceSecret(gadgetDSN, gadgetAmazonDeviceToken, deviceSecret, deviceSecretLength);
    strncpy(discover_response_event_envelope.event.payload.endpoints[0].additionalIdentification.deviceToken,
            deviceSecret, deviceSecretLength * 2 + 1);
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].additionalIdentification.deviceTokenEncryptionType,
           "1");
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].additionalIdentification.amazonDeviceType,
           gadgetAmazonDeviceType);
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].additionalIdentification.modelName,
           AMA_LOCAL_DEVICE_MODEL);
    strcpy(discover_response_event_envelope.event.payload.endpoints[0].additionalIdentification.radioAddress,
           "default");
    bool status = pb_encode(&stream, alexaDiscovery_DiscoverResponseEventProto_fields,
                            &discover_response_event_envelope);
    if (!status)
    {
        free(deviceSecret);
        deviceSecret = NULL;
        APP_PRINT_INFO1("%s: Error encoding message\n", TRACE_STRING(__FUNCTION__));
        return 0;
    }
    APP_PRINT_INFO1("bytes written:%zu\n", stream.bytes_written);
    free(deviceSecret);
    deviceSecret = NULL;
    return (uint16_t)stream.bytes_written;
}

uint16_t encode_custom_blink_event(void)
{
    pb_ostream_t stream = pb_ostream_from_buffer(buffer, sizeof(buffer));
    strcpy(custom_event_envelope.event.header.namespace, "Custom.Blink");
    strcpy(custom_event_envelope.event.header.name, "ReportBlink");
    uint8_t pl[] = {'{',
                    '"', 's', 't', 'a', 'r', 't', '"', ':', '"', 'T', 'r', 'u', 'e', '"',
                    '}'
                   };
    memcpy(custom_event_envelope.event.payload.bytes, pl, sizeof(pl));
    custom_event_envelope.event.payload.size = sizeof(pl);

    bool status = pb_encode(&stream, customEvent_CustomBlinkEventProto_fields,
                            &custom_event_envelope);
    if (!status)
    {
        APP_PRINT_INFO1("%s: Error encoding message\n", TRACE_STRING(__FUNCTION__));
        return 0;
    }
    return (uint16_t)stream.bytes_written;
}


void gadget_discovery_request(AMAData *data)
{
    APP_PRINT_INFO0("********************************************\n");
    APP_PRINT_INFO0("***********   DISCOVERY REQUEST   **********\n");
    APP_PRINT_INFO0("********************************************\n");

    pb_istream_t stream_discovery = pb_istream_from_buffer(data->data, data->length);
    pb_decode(&stream_discovery, alexaDiscovery_DiscoverDirectiveProto_fields,
              &discover_directive_envelope);
    APP_PRINT_INFO1("scope type: %d", discover_directive_envelope.directive.payload.scope.type);
    APP_PRINT_INFO1("scope token: %d", discover_directive_envelope.directive.payload.scope.token);
    uint16_t encoded_length = encode_sample_discover_response_event();

    APP_PRINT_INFO1("Post encoding. Buffer size received: %d\n", encoded_length);

    AMAData *tx_data = malloc(sizeof(AMAData) + encoded_length);
    tx_data->device = data->device;
    local_data.device = data->device;
    tx_data->stream = data->stream;
    tx_data->length = encoded_length;
    memcpy(tx_data->data, &buffer, encoded_length);
    gadget_send_data(tx_data);
    free(tx_data);
//    start_conn_update();
//    ChangeConnectionParameter(24, 0, 4000);
}

void gadget_set_alert(AMAData *data)
{
    APP_PRINT_INFO0("********************************************\n");
    APP_PRINT_INFO0("*************  ALERTS SETALERT  ************\n");
    APP_PRINT_INFO0("********************************************\n");

    // Parse the set alert payload now
    pb_istream_t stream_setalert = pb_istream_from_buffer(data->data, data->length);
    pb_decode(&stream_setalert, alerts_SetAlertDirectiveProto_fields, &setalert_envelope);
//    uint8_t *temp = (uint8_t *)&customblink_envelope.directive.payload;
    APP_PRINT_INFO1("AlertSet: %s", TRACE_STRING(setalert_envelope.directive.payload.scheduledTime));
    isTimerExist = true;
}

void gadget_delete_alert(AMAData *data)
{
    APP_PRINT_INFO0("********************************************\n");
    APP_PRINT_INFO0("************  ALERTS DELETEALERT  **********\n");
    APP_PRINT_INFO0("********************************************\n");
    // Parse the delete alert payload now
    pb_istream_t stream_deletealert = pb_istream_from_buffer(data->data, data->length);
    pb_decode(&stream_deletealert, alerts_DeleteAlertDirectiveProto_fields, &deletealert_envelope);
}

void gadget_notification_set_indicator(AMAData *data)
{
    APP_PRINT_INFO0("********************************************\n");
    APP_PRINT_INFO0("********  NOTIFICATION SETINDICATOR  *******\n");
    APP_PRINT_INFO0("********************************************\n");

    // Parse the notification payload now
    pb_istream_t stream_setnotification = pb_istream_from_buffer(data->data, data->length);
    pb_decode(&stream_setnotification, notifications_SetIndicatorDirectiveProto_fields,
              &setnotifications_envelope);
    APP_PRINT_INFO4("visualIndicator:%d, audioIndicator=%d, assetId=%s, url=%s\n",
                    setnotifications_envelope.directive.payload.persistVisualIndicator,
                    setnotifications_envelope.directive.payload.playAudioIndicator,
                    TRACE_STRING(setnotifications_envelope.directive.payload.asset.assetId),
                    TRACE_STRING(setnotifications_envelope.directive.payload.asset.url));
}

void gadget_notification_clear_indicator(AMAData *data)
{
    APP_PRINT_INFO0("********************************************\n");
    APP_PRINT_INFO0("*******  NOTIFICATION CLEARINDICATOR  ******\n");
    APP_PRINT_INFO0("********************************************\n");

    // Parse the notification payload now
    pb_istream_t stream_clearnotification = pb_istream_from_buffer(data->data, data->length);
    pb_decode(&stream_clearnotification, notifications_ClearIndicatorDirectiveProto_fields,
              &clearnotifications_envelope);
}

void gadget_state_listener_state_update(AMAData *data)
{
    APP_PRINT_INFO0("********************************************\n");
    APP_PRINT_INFO0("******   STATE LISTENER STATE UPDATE   *****\n");
    APP_PRINT_INFO0("********************************************\n");

    // Parse the state update payload now
    pb_istream_t stateupdate_stream = pb_istream_from_buffer(data->data, data->length);
    pb_decode(&stateupdate_stream, alexaGadgetStateListener_StateUpdateDirectiveProto_fields,
              &stateupdate_envelope);
    int states_count = stateupdate_envelope.directive.payload.states_count;
    for (int i = 0; i < states_count; ++i)
    {
        APP_PRINT_INFO2("state name: %s, state value: %s\n",
                        TRACE_STRING(stateupdate_envelope.directive.payload.states[i].name),
                        TRACE_STRING(stateupdate_envelope.directive.payload.states[i].value));
    }
}

void gadget_speech_data_speech_marks(AMAData *data)
{
    APP_PRINT_INFO0("********************************************\n");
    APP_PRINT_INFO0("**********  SPEECHDATA SPEECHMARKS  ********\n");
    APP_PRINT_INFO0("********************************************\n");

    // Parse the speechmarks payload now
    pb_istream_t speechmarks_stream = pb_istream_from_buffer(data->data, data->length);
    pb_decode(&speechmarks_stream, alexaGadgetSpeechData_SpeechmarksDirectiveProto_fields,
              &speechmarks_envelope);
    int speechmarks_count = speechmarks_envelope.directive.payload.speechmarksData_count;
    APP_PRINT_INFO1("player offset: %d\n",
                    speechmarks_envelope.directive.payload.playerOffsetInMilliSeconds);
    for (int i = 0; i < speechmarks_count; ++i)
    {
        APP_PRINT_INFO1("speechmark type: %s\n",
                        TRACE_STRING(speechmarks_envelope.directive.payload.speechmarksData[i].type));
        APP_PRINT_INFO1("speechmark value: %s\n",
                        TRACE_STRING(speechmarks_envelope.directive.payload.speechmarksData[i].value));
        APP_PRINT_INFO1("speechmark start offset: %d\n",
                        speechmarks_envelope.directive.payload.speechmarksData[i].startOffsetInMilliSeconds);
    }
}

void gadget_music_data_tempo(AMAData *data)
{
    APP_PRINT_INFO0("********************************************\n");
    APP_PRINT_INFO0("************   MUSICDATA TEMPO   ***********\n");
    APP_PRINT_INFO0("********************************************\n");

    // Parse the tempo payload now
    pb_istream_t tempo_stream = pb_istream_from_buffer(data->data, data->length);
    pb_decode(&tempo_stream, alexaGadgetMusicData_TempoDirectiveProto_fields, &tempo_envelope);
    APP_PRINT_INFO1("Tempo Envelope Payload Tempo Value: %s\n",
                    TRACE_STRING(tempo_envelope.directive.payload.tempoData[0].value));
}

#include <profile_server.h>
void gadget_custom_skill_blink(AMAData *data)
{
//    APP_PRINT_INFO0("********************************************\n");
//    APP_PRINT_INFO0("*************   CUSTOM BLINK   *************\n");
//    APP_PRINT_INFO0("********************************************\n");
    pb_istream_t custom_stream = pb_istream_from_buffer(data->data, data->length);
    pb_decode(&custom_stream, custom_customBlinkDirectiveProto_fields, &customblink_envelope);
//    APP_PRINT_INFO0("Header name: %s\n", customblink_envelope.directive.header.name);
//    APP_PRINT_INFO0("Header namespace: %s\n", customblink_envelope.directive.header.namespace);
    cJSON *root = cJSON_Parse((char *)customblink_envelope.directive.payload.bytes);
    cJSON *item = cJSON_GetObjectItem(root, "start_blink");
    bool start_blink = item->valueint;
    uint16_t intervalMs = item->next->valueint;
    cJSON_Delete(root);
    APP_PRINT_INFO2("parse result %d and %d", start_blink, intervalMs);
    if (start_blink)
    {
        start_led_flash();
    }
    else
    {
        stop_led_flash();
    }

//    APP_PRINT_INFO0("Post encoding. Buffer size received: %d\n", encoded_length);
    local_data.device = data->device;
    local_data.stream = data->stream;
//    uint16_t encoded_length = encode_custom_blink_event();
//    AMAData *tx_data = malloc(sizeof(AMAData) + encoded_length);
//    tx_data->device = data->device;
//    tx_data->stream = data->stream;
//    tx_data->length = encoded_length;
//    memcpy(tx_data->data, &buffer, encoded_length);
//    gadget_send_data(tx_data);
////    os_delay(1000);
////    gadget_send_data(tx_data);
//    APP_PRINT_ERROR1("Send result %b", TRACE_BINARY(sizeof(AMAData) + encoded_length, tx_data));
//    free(tx_data);
}

void button_press_event(void)
{
    uint16_t encoded_length = encode_custom_blink_event();
    AMAData *tx_data = malloc(sizeof(AMAData) + encoded_length);
    tx_data->device = local_data.device;
    tx_data->stream = local_data.stream;
    tx_data->length = encoded_length;
    memcpy(tx_data->data, &buffer, encoded_length);
    gadget_send_data(tx_data);
    free(tx_data);
}

void gadget_received_data(AMAData *data)
{
//    APP_PRINT_INFO2("Received Stream [%d] Length [%d]\n", data->stream, data->length);
    pb_istream_t stream = pb_istream_from_buffer(data->data, data->length);
    pb_decode(&stream, directive_DirectiveParserProto_fields, &directive_parser_envelope);
    // https://github.com/alexa/alexa-gadgets-sample-code/blob/master/AlexaGadgetsProtobuf/examples/proto_sample.c

    if (0 == strcmp(directive_parser_envelope.directive.header.name, "Discover") &&
        (0 == strcmp(directive_parser_envelope.directive.header.namespace, "Alexa.Discovery")))
    {
        gadget_discovery_request(data);
    }
    else if (0 == strcmp(directive_parser_envelope.directive.header.name, "SetAlert") &&
             (0 == strcmp(directive_parser_envelope.directive.header.namespace, "Alerts")))
    {
        gadget_set_alert(data);
    }
    else if (0 == strcmp(directive_parser_envelope.directive.header.name, "DeleteAlert") &&
             (0 == strcmp(directive_parser_envelope.directive.header.namespace, "Alerts")))
    {
        gadget_delete_alert(data);
    }
    else if (0 == strcmp(directive_parser_envelope.directive.header.name, "SetIndicator") &&
             (0 == strcmp(directive_parser_envelope.directive.header.namespace, "Notifications")))
    {
        gadget_notification_set_indicator(data);
    }
    else if (0 == strcmp(directive_parser_envelope.directive.header.name, "ClearIndicator") &&
             (0 == strcmp(directive_parser_envelope.directive.header.namespace, "Notifications")))
    {
        gadget_notification_clear_indicator(data);
    }
    else if (0 == strcmp(directive_parser_envelope.directive.header.name, "StateUpdate") &&
             (0 == strcmp(directive_parser_envelope.directive.header.namespace, "Alexa.Gadget.StateListener")))
    {
        gadget_state_listener_state_update(data);
    }
    else if (0 == strcmp(directive_parser_envelope.directive.header.name, "Speechmarks") &&
             (0 == strcmp(directive_parser_envelope.directive.header.namespace, "Alexa.Gadget.SpeechData")))
    {
        gadget_speech_data_speech_marks(data);
    }
    else if (0 == strcmp(directive_parser_envelope.directive.header.name, "Tempo") &&
             (0 == strcmp(directive_parser_envelope.directive.header.namespace, "Alexa.Gadget.MusicData")))
    {
        gadget_music_data_tempo(data);
    }
    else if (0 == strcmp(directive_parser_envelope.directive.header.name, "BlinkStart") &&
             (0 == strcmp(directive_parser_envelope.directive.header.namespace, "Custom.Blink")))
    {
        APP_PRINT_ERROR0("Enter custom");
        APP_PRINT_ERROR1("custom data %b", TRACE_BINARY(sizeof(AMAData) + data->length, data));
        gadget_custom_skill_blink(data);
//        gadget_discovery_request(data);
//        APP_PRINT_INFO0("Custom Directive Envelope Payload Value: %s\n", directive_parser_envelope.directive.payload.bytes);

    }
    else
    {
        APP_PRINT_INFO0("********************************************\n");
        APP_PRINT_INFO0("**************   UNSUPPORTED   *************\n");
        APP_PRINT_INFO1("Header name: %s\n", TRACE_STRING(directive_parser_envelope.directive.header.name));
        APP_PRINT_INFO1("Header namespace: %s\n",
                        TRACE_STRING(directive_parser_envelope.directive.header.namespace));
        APP_PRINT_INFO0("********************************************\n");
        APP_PRINT_INFO0("Error: do not have parsing code for this directive, check directive name\n");
    }
}

AMADevice get_local_device(void)
{
    return local_data.device;
}

