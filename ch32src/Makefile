all : flash

TARGET:=main
ADDITIONAL_C_FILES+=i2c_master.c

TARGET_MCU?=CH32V003

include ../../ch32fun/ch32fun.mk

flash : cv_flash
clean : cv_clean

