#ifndef _CTS_DEFINE_H_
#define _CTS_DEFINE_H_

#include <stdint.h>
#include <stdbool.h>

/** @defgroup Current Time Service define file
  * @brief Current Time service define file
  * @{
  */

/*============================================================================*
 *                         Macros
 *============================================================================*/
/** @defgroup CTS_Common_Exported_Macros CTS Common Exported Macros
  * @{
  */

/** @details
   Set CTS_LOCAL_TIME_INFORMATION_SUPPORT to 1 to support local time information characteristic,
   otherwise set it to 0.
*/
#define CTS_LOCAL_TIME_INFORMATION_SUPPORT              1

/** @brief service related UUIDs. */

#define GATT_UUID_CURRENT_TIME                          0x1805
#define GATT_UUID_CHAR_CURRENT_TIME                     0x2A2B
#define GATT_UUID_CHAR_LOCAL_TIME_INFORMATION           0x2A0F

typedef struct
{
    uint8_t manual_time_update: 1;
    uint8_t external_refer_time_update: 1;
    uint8_t time_zone_change: 1;
    uint8_t dst_change: 1;
    uint8_t rfu: 4;
} T_CTS_ADJUST_REASON;

typedef struct
{
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hours;
    uint8_t minutes;
    uint8_t seconds;
    uint8_t day_of_week;
    uint8_t fractions_256;
    T_CTS_ADJUST_REASON adjust_reason;
} T_CTS_CURRENT_TIME;

typedef enum
{
    STANDARD_TIME = 0,
    HALF_AN_HOUR_DAYLIGHT_TIME = 2,
    DAYLIGHT_TIME = 4,
    DOUBLE_DAYLIGHT_TIME = 8,
    DST_OFFSET_UNKNOWN = 255
} T_CTS_DST_OFFSET_VALUE;

typedef struct
{
    uint8_t time_zone;
    uint8_t dst_offset;
} T_CTS_LOCAL_TIME_INFO;

/** @} End of CTS_Common_Exported_Macros */

/** @} End of CTS_DEFINE */

#endif
