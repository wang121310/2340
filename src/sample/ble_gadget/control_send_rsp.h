/**
*****************************************************************************************
*     Copyright(c) 2020, Realtek Semiconductor Corporation. All rights reserved.
*****************************************************************************************
   * @file      control_send_rsp.h
   * @brief     Respond to control stream manully, following Alexa procedure
   * @author    Astor
   * @date      2020-04-01
   * @version   v1.0
   **************************************************************************************
   * @attention
   * <h2><center>&copy; COPYRIGHT 2020 Realtek Semiconductor Corporation</center></h2>
   **************************************************************************************
  */


#include "controlEnvelope.pb.h"

void send_control_rsp(Command cmd, bool status);
