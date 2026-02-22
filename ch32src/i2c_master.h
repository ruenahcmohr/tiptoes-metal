#ifndef _I2CMASTER_H
  #define _I2CMASTER_H
  
  #include "ch32fun.h"
    /************************************************************************* 
    * Title:    C include file for the I2C master interface 
    *           (i2cmaster.S or twimaster.c)
    * Author:   Peter Fleury <pfleury@gmx.ch>
    * File:     $Id: i2cmaster.h,v 1.12 2015/09/16 09:27:58 peter Exp $
    * Software: AVR-GCC 4.x
    * Target:   any AVR device
    * Usage:    see Doxygen manual
    **************************************************************************/

    // ******----- Adapt these SCA and SCL port and pin definition to your target !!
    //
    
    #include <stdint.h>
    
    #define SDA PC1 
    #define SCL PC2


    // ******----------------------------------------------------------------------

    #define ClkLow()     funDigitalWrite( SCL,     FUN_LOW )
    #define ClkHigh()    funDigitalWrite( SCL,     FUN_HIGH )
    #define IsClkLow()  !funDigitalRead( SCL )

    #define DatLow()     funDigitalWrite( SDA,     FUN_LOW )
    #define DatHigh()    funDigitalWrite( SDA,     FUN_HIGH )
    #define IsDatHigh()  funDigitalRead( SDA )
    
    #define I2C_READ    1
    #define I2C_WRITE   0

    void    i2c_init      ( void);
    void    i2c_stop      ( void);
    void    i2c_start     ( uint8_t addr);
    uint8_t i2c_rep_start ( uint8_t addr);
    void    i2c_start_wait( uint8_t addr);
    uint8_t i2c_write     ( uint8_t data);
    uint8_t i2c_readAck   ( void);
    uint8_t i2c_readNak   ( void);
    uint8_t i2c_read      ( uint8_t ack);

    #define i2c_readAck()  i2c_read(0)
    #define i2c_readNak()  i2c_read(1)        


#endif
