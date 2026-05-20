#ifndef TTC_PROFILE_H
#define TTC_PROFILE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include <profile_server.h>

/*******************************************************************************
 * MACROS
 */

#define DECLARE_SERV_UUID16(uuid16)           ((const uint8_t[]){ LO_WORD(uuid16), HI_WORD(uuid16) })
#define DECLARE_CHAR_UUID16(uuid16)           ((const uint8_t[]){ LO_WORD(uuid16), HI_WORD(uuid16) })
#define DECLARE_CHAR_DESC(desc)               ((const uint8_t*)(desc))

/*******************************************************************************
 * TYPEDEFS
 */

typedef struct
{
    const uint8_t *uuid;            /* 特征 UUID */
    const uint8_t *desc;            /* 特征描述 */
    uint8_t        prop;            /* 特征属性 */
} ttcProfileChar_t;

typedef struct
{
    const uint8_t    *service;      /* 服务 UUID */
    ttcProfileChar_t *character;    /* 特征表 */
} ttcProfileServTable_t;

/*******************************************************************************
 * CONSTANTS
 */

#define TTC_PT_IDX_TC_WRITE_CHAR       2
#define TTC_PT_IDX_TC_NOTIFY_CHAR      4
#define TTC_PT_IDX_TC_NOTIFY_CCCD      5
#define TTC_PT_IDX_REG_WRITE_CHAR      7
#define TTC_PT_IDX_REG_READ_CHAR       9
#define TTC_PT_IDX_REG_WR_CHAR         11

/*******************************************************************************
 * FUNCTIONS
 */

T_SERVER_ID ttc_profile_add_service(void);
bool ttc_profile_send_notify(uint8_t conn_id, T_SERVER_ID srv_id,
                             uint16_t char_idx, uint8_t *p_data, uint16_t len);

#ifdef __cplusplus
}
#endif

#endif /* TTC_PROFILE_H */
