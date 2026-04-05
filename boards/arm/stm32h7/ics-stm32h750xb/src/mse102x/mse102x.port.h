#ifndef MSE102X_PORT_H
#define MSE102X_PORT_H

#include <board.h>
//#include <stm32_gpio.h>

#define MSE102X_SET_RESET_PIN(x)   Mse102x_Set_Reset_Pin(x)
#
#ifdef __cplusplus
extern "C"
{
#endif

typedef void (*Mse102X_Gpio_Interrupt_Callback)(void *arg);
void Mse102X_Gpio_Interrupt_Init(Mse102X_Gpio_Interrupt_Callback cb,void *arg);

void Mse102X_Spi_Init(void);

void Mse102X_Spi_DeInit(void);

void Mse102X_Spi_Transfer(FAR uint8_t *txbuf,FAR uint8_t *rxbuf,size_t len);

void Mse102x_Reset_Pin_Init(void);

void Mse102x_Set_Reset_Pin(bool state);

#ifdef __cplusplus
}   
#endif

#endif /* MSE102X_PORT_H */