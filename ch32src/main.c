/*

  Serial to two servos:
  
  CH32V003J4M6:
    PIN  SIGNAL   FN
     1    PD6     Servo 2
     2    GND
     3    PA2     Servo 0
     4    VCC
     5    PC1     I2C expander SDA
     6    PC2     I2C expander SCL
     7    PC4     Servo 1
     8    PD5     RxD (9600 8N1) [SWIO!]
         
   
   Rue Mohr Feb 21 2026
 
 */
#include "i2c_master.h"
#include "ch32fun.h"
#include <stdio.h>
#include <stdint.h>

#define InBoundsI(v, l, h)        ((v) > (h)) ? (0) : ((v) < (l)) ? (0) : (1)
#define InLimits(v,l,h)      ((v) > (h)) ? 0 : ((v) < (l)) ? 0 : 1

// for linear remapping of number ranges, see arduino map()
// think of a line, between Il,Ol and Ih,Oh, this solves the y for given x position
#define RangeRemap(v,Il,Ih,Ol,Oh) (((((v)-(Il))*((Oh)-(Ol)))/((Ih)-(Il)))+(Ol))

#define Dev8574  0x40

// servos 0-7
#define BASEADDRESS 0

// servos 8-15
//#define BASEADDRESS 8

// servos 16-23
//#define BASEADDRESS 16

// servos 23-31
//#define BASEADDRESS 24

// use defines to make more meaningful names for our GPIO pins
#define SDA PC1
#define SCK PC2


// Incremented in the SysTick IRQ - in this example once per millisecond

volatile uint32_t t1, t2, t3;
volatile uint32_t cycleTime;
volatile uint32_t trackTime;

void  pulseState1(void) ;       
void  pulseState2(void) ;  
void  pulseState3(void) ;
void  pulseState4(void) ;

void SysTick_Handler(void) __attribute__((interrupt));

volatile void(* Handler)(void);

uint8_t charRx (unsigned char data);

volatile uint16_t position[8];
volatile uint16_t cache[8];
uint8_t buffer[4];

  uint8_t i2cLast;

#define HAVEDATA (USART1->STATR & USART_STATR_RXNE)

// right
#define Servo0Back     12400
#define Servo0Middle   18800
#define Servo0Forward  28000

// left
#define Servo1Back     24300
#define Servo1Middle   17300
#define Servo1Forward  8800

//middle
#define Servo2Right    18200
#define Servo2Middle   11000
#define Servo2Left     1000


typedef struct Pset_s {
  int16_t a, b, c;
} Pset_t;

Pset_t forward[] =   {
  {Servo0Back,    Servo1Back,    Servo2Right},
  {Servo0Back,    Servo1Forward, Servo2Right},
  {Servo0Back,    Servo1Forward, Servo2Left},
  {Servo0Forward, Servo1Forward, Servo2Left},
  {Servo0Forward, Servo1Forward, Servo2Middle},  
  {Servo0Back,    Servo1Back,    Servo2Middle}
  };
  
Pset_t reverse[] =     {
  {Servo0Forward,    Servo1Forward,    Servo2Right},
  {Servo0Forward,    Servo1Back,       Servo2Right},
  {Servo0Forward,    Servo1Back,       Servo2Left},
  {Servo0Back,       Servo1Back,       Servo2Left},
  {Servo0Back,       Servo1Back,       Servo2Middle},  
  {Servo0Forward,    Servo1Forward,    Servo2Middle}
  }  ;
  
Pset_t spinRight[] =   {
  {Servo0Back,       Servo1Forward,    Servo2Left},
  {Servo0Forward,    Servo1Forward,    Servo2Left},
  {Servo0Forward,    Servo1Forward,    Servo2Right},
  {Servo0Forward,    Servo1Back,       Servo2Right},
  {Servo0Forward,    Servo1Back,       Servo2Middle},
  {Servo0Back,       Servo1Forward,    Servo2Middle}
  } ; 

Pset_t spinLeft[] =   {
  {Servo0Forward, Servo1Back,    Servo2Left},
  {Servo0Back,    Servo1Back,    Servo2Left},
  {Servo0Back,    Servo1Back,    Servo2Right},
  {Servo0Back,    Servo1Forward, Servo2Right},
  {Servo0Back,    Servo1Forward, Servo2Middle},
  {Servo0Forward, Servo1Back,    Servo2Middle}
  }; 


Pset_t stop[] =   {
  {Servo0Middle,  Servo1Middle,  Servo2Middle},
  {Servo0Middle,  Servo1Middle,  Servo2Middle},
  {Servo0Middle,  Servo1Middle,  Servo2Middle},
  {Servo0Middle,  Servo1Middle,  Servo2Middle},
  {Servo0Middle,  Servo1Middle,  Servo2Middle},
  {Servo0Middle,  Servo1Middle,  Servo2Middle}
  }; 


Pset_t  *foo; // global pointer to wtf were doing.




uint8_t charRx (unsigned char c) {

  static uint8_t state = 0;
  static uint8_t ch;
  static uint16_t V;
  
  if ((c == '\r') || (c == '\n')) {
    state = 0;
    return 0;
  }

  switch(state) {

    case 0:        // Channel 
      ch = 0;
      switch(c) {
        case 'D':
          ch++;
        case 'C':
          ch++;
        case 'B':
          ch++;
        case 'A':
          V = 0;
          state = 1;
        break;           
      }
    return 0;
    break;  

    case 1:   // dig1
      if ((c>='0') && (c<='2')) {
        V = (c-'0')*100;
        state++;
      } else state = 1;
    return 0;
    break;

    case 2:   // dig2
      if ((c>='0') && (c<='9')) {
        V += (c-'0')*10;
        state++;
      } else state = 1;
    return 0;
    break;

    case 3:   // dig3
      if ((c>='0') && (c<='9')) {
        V += (c-'0');
        if (V > 255) V = 255;
        buffer[ch]  = V;
      }
      state = 0;
    return 1;
    break;

    default:
      state = 0;
      return 0;
    break;

  }

}





void stick() {

  if (0) {
  } else if (InLimits(buffer[1], 123, 137)   && InLimits(buffer[0], 123, 137))  { // stop  
    foo = stop;
  } else if (InLimits(buffer[1], 137, 150)   && InLimits(buffer[0], 123, 137))  { // forward
    foo = forward;
  } else if (InLimits(buffer[1], 110, 123)   && InLimits(buffer[0], 123, 137))  { // reverse
    foo = reverse;
  } else if (InLimits(buffer[1], 123, 137)   && InLimits(buffer[0], 110, 123))  { // left
    foo = spinLeft;
  } else if (InLimits(buffer[1], 123, 137)   && InLimits(buffer[0], 137, 150))  { // right
    foo = spinRight;
  }

}




/*
 * Initialises the SysTick to trigger an IRQ with auto-reload, using HCLK/1 as
 * its clock source
 */
void systickInit(void){
   // Reset any pre-existing configuration
   SysTick->CTLR = 0x0000;


   t3 = (48*1000*1.000)-1; //  1.0ms
   t2 = (48*1000*1.500)-1; //  1.5ms
   t1 = (48*1000*2.000)-1; //  2.0ms
   
   cycleTime = 48*1000*20;
   
   Handler = pulseState1;

   // Set the compare register to trigger once per millisecond
   trackTime     = cycleTime; // 20 ms
   SysTick->CMP  = trackTime;

   // Reset the Count Register, and the global millis counter to 0
   SysTick->CNT = 0x00000000;

   // Set the SysTick Configuration
   // NOTE: By not setting SYSTICK_CTLR_STRE, we maintain compatibility with
   // busywait delay funtions used by ch32v003_fun.
   SysTick->CTLR |= SYSTICK_CTLR_STE   |  // Enable Counter
	            SYSTICK_CTLR_STIE  |  // Enable Interrupts
	            SYSTICK_CTLR_STCLK ;  // Set Clock Source to HCLK/1

   // Enable the SysTick IRQ
   NVIC_EnableIRQ(SysTicK_IRQn);
   

}

void setTrim(uint32_t trim) {
   uint32_t regtemp;

   regtemp = RCC->CTLR & ~RCC_HSITRIM;
   regtemp |= trim<<3;
   RCC->CTLR = regtemp;
}


// 2ms is 48*1000*2 = 96000

void  pulseState1(void) {
   funDigitalWrite(PA2, FUN_HIGH);   // Turn on output 1
   trackTime    += t1;               // trackTick+=t1
   SysTick->CMP =  trackTime-1;      // next irq trackTick
   cycleTime    -= t1;               // subtract t1 from cycletime
   Handler      =  pulseState2;      // set state 2
}   
       
void  pulseState2(void) { 
   funDigitalWrite(PA2, FUN_LOW);    // output 1 off
   funDigitalWrite(PC4, FUN_HIGH);   // output 2 on
   trackTime    += t2;               // trackTick+=t2
   SysTick->CMP = trackTime-1;       // next irq trackTick
   cycleTime    -= t2;               // subtract t2 from cycletime
   Handler      = pulseState3;       // set state 3    
}

void pulseState3(void) {
   funDigitalWrite(PC4, FUN_LOW);    // output 2 off
   funDigitalWrite(PD6, FUN_HIGH);   // output 3 on
   trackTime    += t3;               // trackTick+=t2
   SysTick->CMP = trackTime-1;       // next irq trackTick
   cycleTime    -= t3;               // subtract t2 from cycletime
   Handler      = pulseState4;       // set state 3    
}
  
void  pulseState4(void) {
  // funDigitalWrite(PC4, FUN_LOW);   // output 2 on
   funDigitalWrite(PD6, FUN_LOW);    // output 3 off,    
   trackTime    += cycleTime;        // trackTick+=cycletime
   SysTick->CMP = trackTime;         // next irq trackTick
   cycleTime    = 48*1000*20-1;      // set cycletime to 20 ms 
   Handler      = pulseState1;       // set state 1
}



/*
 * SysTick ISR 
 * NOTE: the `__attribute__((interrupt))` attribute is very important
 */

void SysTick_Handler(void) {  // interrupt trampoline function, well sorta, wrapps all the pushes and pops for us.
   Handler(); 
   SysTick->SR    = 0; 
}




void uartInit( uint16_t realBaud ) {


   // Enable GPIOD and UART.
   RCC->APB2PCENR |= RCC_APB2Periph_GPIOD | RCC_APB2Periph_USART1;

   // Push-Pull, 10MHz Output, GPIO D5, with AutoFunction

   //funPinMode(PD5, GPIO_Speed_10MHz | GPIO_CNF_OUT_PP_AF); 
   //funPinMode(PD6, GPIO_Speed_10MHz | GPIO_CNF_OUT_PP_AF); 

   //  8n1.  Note if you don't specify a mode, UART remains off even when UE_Set.
   USART1->CTLR1 = USART_WordLength_8b | USART_Parity_No | USART_Mode_Tx | USART_Mode_Rx;
   USART1->CTLR2 = USART_StopBits_1;
   USART1->CTLR3 = USART_HardwareFlowControl_None;

   USART1->BRR = (((FUNCONF_SYSTEM_CORE_CLOCK) + (realBaud)/2) / (realBaud));
   USART1->CTLR1 |= CTLR1_UE_Set;

   // swap the RX/TX pins so that we use the SWIO pin ax RX
   RCC->APB2PCENR |= RCC_AFIOEN;  
   AFIO->PCFR1 |= AFIO_PCFR1_USART1_REMAP_1;

  // Make sure USART->CTLR1 has the RE, TE and UE flags set
 
 
}

void putChar(char c) {
   while( !(USART1->STATR & USART_FLAG_TXE)); //USART_FLAG_TC));
   USART1->DATAR = c;
}



char getChar( void ) {
   while( ( USART1->STATR & USART_STATR_RXNE) == 0 );
   return USART1->DATAR;
}

void writeDS(uint8_t data) {
  i2cLast = data;
  i2c_start(Dev8574 + I2C_WRITE);      
  i2c_write(data); 
  i2c_stop();
}


int main(void){
  uint8_t i, j;
  Pset_t from;
  Pset_t to;
  uint16_t d;
  unsigned long timeout;


  i2cLast = 0xFF;

   SystemInit();
   Delay_Ms(100);
   
   funGpioInitAll();
   
  funPinMode( SDA,  GPIO_CFGLR_OUT_50Mhz_PP );
  funPinMode( SCL,  GPIO_CFGLR_OUT_50Mhz_PP );
  i2c_init();
  i2c_stop();

   // Initialise the IRQ 
   systickInit();
   
   setTrim(15);  // Todays value is 15, 15.

   // Enable GPIOs for demonstration
   funGpioInitAll();
   funPinMode(PA2, GPIO_Speed_10MHz | GPIO_CNF_OUT_PP);
   funPinMode(PC4, GPIO_Speed_10MHz | GPIO_CNF_OUT_PP);
   funPinMode(PD6, GPIO_Speed_10MHz | GPIO_CNF_OUT_PP);
   
   uartInit( 9600 );
  position[0] = Servo0Middle;
  position[1] = Servo1Middle;
  position[2] = Servo2Middle;   
   
   
  foo = stop;
  to = foo[5];
  
  timeout = 0;
  
 // writeDS(i2cLast^0x02);	
  
  while(1) {
        
    for( i = 0; i < 6; i++ ) {
      from = to;
      to = foo[i];
    
      for( j = 0 ; j < 255; j++ ) { 
        t1 = (48*1000*0.5) + RangeRemap(j,0.0,255.0,from.a,to.a)*3; // interpolate
        t3 = (48*1000*0.5) + RangeRemap(j,0.0,255.0,from.b,to.b)*3;
        t2 = (48*1000*0.5) + RangeRemap(j,0.0,255.0,from.c,to.c)*3;      
	
	// delay for step while maintaining stuff
	for (d = 5000; d > 0; d--) {
         if ( HAVEDATA ) {      
	    if (charRx(getChar()) != 0) { // did we get a new value?    
	      i2cLast ^= 0x04;  	
              writeDS(i2cLast);	      
              timeout = 0;
	      stick();	
	    }
	  }
	  timeout++;
	  if (timeout > 600000) { // signal loss timeout, set to what is needed.
	   foo = stop;
	   timeout = 601000;
	  }
	  
	}           
      }      
    }          
                               
  }
   
   
      
}













