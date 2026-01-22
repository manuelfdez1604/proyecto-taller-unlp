#ifndef MEF_LUCES_H
#define MEF_LUCES_H

#include "sapi.h"
#include "sapi_rtc.h" // Necesario para la función MEF_Luz_Update que lee el RTC
#include <stdint.h>
#include <stdbool.h>

typedef enum {LUZ_OFF = 0,
   LUZ_ON,
   LUZ_DIMMING,
   LUZ_TIMER_DELAY, // basado en duración (tickRead)
   LUZ_RTC_SCHEDULE,// basado en hora del día (RTC)
   SENSOR_LUZ // basado en LDR digital
} luz_estado_t;

/* ==== API pública ==== */
void MEF_Luz_Init(void);
void MEF_Luz_SetMode(uint8_t id, luz_estado_t modo, uint8_t brillo);
void MEF_Luz_SetTimerDelay(uint8_t id, uint32_t duracion_ms); 
void MEF_Luz_SetRTC_OnTime(uint8_t id, uint8_t hora, uint8_t min);
void MEF_Luz_SetRTC_OffTime(uint8_t id, uint8_t hora, uint8_t min);
void MEF_Luz_Update(void);

#endif // MEF_LUCES_H