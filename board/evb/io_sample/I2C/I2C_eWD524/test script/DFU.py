# -*- coding: utf-8 -*-
"""
Created on Tue Aug  7 09:58:44 2018

@author: ken_mei
"""
import serial
import threading,time
import serial.tools.list_ports
import os
import random
import string

#show All com in list
for i in range(len(serial.tools.list_ports.comports())):       
    print(serial.tools.list_ports.comports()[i])


ser_p=serial.Serial("COM14",115200,timeout = 0.5)


cmd_list =  [ [0x03,0x01,0x12,0x00,0x00],#'ENTER IAP': 0
                         [0x03,0x02,0x12,4,0,0,0,0x1E,0],                    #'READ MSG 0~0x1d': 1
                         [0x03,0x02,0x12,4,0,0xE2,2,0x1E,0],                 #'READ MSG 0x2e2~0x2ff': 2
                         [0x03,0x03,0x12,0x04,0x00,0x00,0x06,0xc0,0],        #'DFU_CLEAR_ROM': 3
              [0x03,0x04,0x12,0x02,0x00,0x60,0x06],               #'DFU_WRITE_START':          4
                         [0x03,0x05,0x12,0x20,0x00],                         #'DFU_WRITE_DATA':5
              [0x03,0x06,0x12,0x00,0x00],                         #'DFU_WRITE_END':            6
              [0x03,0x04,0x12,0x02,0x00,0x00,0x06],               #'DFU_WRITE_START':          7
                         [0x03,0x05,0x12,0x20,0x00],                         #'DFU_WRITE_DATA':8
              [0x03,0x06,0x12,0x00,0x00],                         #'DFU_WRITE_END':            9
              [0x03,0x07,0x12,0x02,0x00,0x00,0x06],               #'DFU_READ_START':           A
              [0x03,0x08,0x12,0x00,0x00],                         #'DFU_READ_DATA':            B
              [0x03,0x09,0x12,0x00,0x00],                         #'DFU_EXIT_IAP':             C
                         ]
def crc16(arr):
    a = 0xFFFF
    b = 0xA001
    for byte in arr:
        a ^= byte
        for i in range(8):
            last = a % 2
            a >>= 1
            if last == 1:
                a ^= b
    return [a&0xff,a>>8]

ser_p.write(cmd_list[0]+crc16(cmd_list[0]))
time.sleep(0.5)
rlen = ser_p.inWaiting()
data = ser_p.read(rlen)
print(bytes(list(data)))

ser_p.write(cmd_list[1]+crc16(cmd_list[1]))
time.sleep(0.5)
rlen = ser_p.inWaiting()
data = ser_p.read(rlen)
print(list(data))

ser_p.write(cmd_list[2]+crc16(cmd_list[2]))
time.sleep(0.5)
rlen = ser_p.inWaiting()
data = ser_p.read(rlen)
print(list(data))

f=open('f:/eWD524.pgd', 'rb')


ser_p.write(cmd_list[3]+crc16(cmd_list[3])) #clear
time.sleep(0.5)
rlen = ser_p.inWaiting()
data = ser_p.read(rlen)
print(list(data))


ser_p.write(cmd_list[4]+crc16(cmd_list[4])) #write start 0x660
time.sleep(0.5)
rlen = ser_p.inWaiting()
data = ser_p.read(rlen)
print(list(data))

f.seek(0xcc0)
pay_load = list(f.read())
pay_loadlen=len(pay_load)
print(pay_loadlen)
payloadidx=0


while 1:
    print(pay_loadlen-payloadidx)
    if pay_loadlen-payloadidx >= 32:
        data_list = cmd_list[5]
        #data_list[3] = 0
        #data_list[4] = 2
        data_list = data_list+pay_load[payloadidx:payloadidx+32]
        data_list = data_list +crc16(data_list)
        ser_p.write(data_list)
        payloadidx = payloadidx+32
        
        time.sleep(0.01)
        rlen = ser_p.inWaiting()
        data = ser_p.read(rlen)
        print(list(data))
    else:
        
        #data_list = cmd_list[1]
        #data_list[3] = (pay_loadlen-payloadidx)&0xff
        #data_list[4] = (pay_loadlen-payloadidx)>>8
        #data_list = data_list+pay_load[payloadidx:pay_loadlen]
        #data_list = data_list +crc16(data_list)
        #ser_p.write(data_list)
        #time.sleep(0.5)
        #rlen = ser_p.inWaiting()
        #data = ser_p.read(rlen)
        #print(list(data))
        
        break

ser_p.write(cmd_list[6]+crc16(cmd_list[6])) #write end
time.sleep(0.5)
rlen = ser_p.inWaiting()
data = ser_p.read(rlen)
print(list(data))

ser_p.write(cmd_list[7]+crc16(cmd_list[7])) #write start 0x600
time.sleep(0.5)
rlen = ser_p.inWaiting()
data = ser_p.read(rlen)
print(list(data))

f.seek(0xc00)
pay_load = list(f.read(0xc0))
pay_loadlen=len(pay_load)
print(pay_loadlen)
payloadidx=0

while 1:
    print(pay_loadlen-payloadidx)
    if pay_loadlen-payloadidx >= 32:
        data_list = cmd_list[8]
        #data_list[3] = 0
        #data_list[4] = 2
        data_list = data_list+pay_load[payloadidx:payloadidx+32]
        data_list = data_list +crc16(data_list)
        ser_p.write(data_list)
        payloadidx = payloadidx+32
        
        time.sleep(0.01)
        rlen = ser_p.inWaiting()
        data = ser_p.read(rlen)
        print(list(data))
    else:
        
        #data_list = cmd_list[1]
        #data_list[3] = (pay_loadlen-payloadidx)&0xff
        #data_list[4] = (pay_loadlen-payloadidx)>>8
        #data_list = data_list+pay_load[payloadidx:pay_loadlen]
        #data_list = data_list +crc16(data_list)
        #ser_p.write(data_list)
        #time.sleep(0.5)
        #rlen = ser_p.inWaiting()
        #data = ser_p.read(rlen)
        #print(list(data))
        break
    
ser_p.write(cmd_list[9]+crc16(cmd_list[9])) #write end
time.sleep(0.5)
rlen = ser_p.inWaiting()
data = ser_p.read(rlen)
print(list(data))

f.seek(0xc00)
pay_load = list(f.read())
pay_loadlen=len(pay_load)
print(pay_loadlen)
payloadidx=0
ser_p.write(cmd_list[10]+crc16(cmd_list[10])) #read start 0x600
time.sleep(0.5)
rlen = ser_p.inWaiting()
data = ser_p.read(rlen)
print(list(data))

while 1:
    print(pay_loadlen-payloadidx)
    if pay_loadlen-payloadidx > 128:
        ser_p.write(cmd_list[11]+crc16(cmd_list[11]))                
        time.sleep(0.2)
        rlen = ser_p.inWaiting()
        data = ser_p.read(rlen)
        #print(list(pay_load[payloadidx:payloadidx+128]))
        #print(list(data[5:5+128]))
        if list(pay_load[payloadidx:payloadidx+128]) != list(data[5:5+128]):
            break
        payloadidx = payloadidx+128
    else:
        """
        ser_p.write(cmd_list[11]+crc16(cmd_list[11]))
        time.sleep(1)
        rlen = ser_p.inWaiting()
        data = ser_p.read(rlen)
        print(list(data))
        if pay_load[payloadidx:pay_loadlen] != data[5:5+pay_loadlen-payloadidx]:
            print("End Error")
            break
            """
        print("End")
        break

ser_p.write(cmd_list[12]+crc16(cmd_list[12])) #exit iap
time.sleep(0.5)
rlen = ser_p.inWaiting()
print(rlen)

data = ser_p.read(rlen)
print(list(data))

f.close()
