#include "sapi.h"
#include "mef_luces.h"
#include "sapi_rtc.h" 
#define MAX_FOCOS 2
#include <stdint.h>
#include <stdbool.h>

// CAMBIO: uso directamente los pines de la EDU-CIAA
static const uint8_t FocoGPIO[MAX_FOCOS] = { LED1, LED2 };  
static const uint8_t FocoPWM[MAX_FOCOS]  = { 2, 3 }; // aï¿½n no mapeados a PWM real

#define LUX_SENSOR CH1

typedef struct {
    luz_estado_t estado;
    uint8_t brillo;
    bool habilitado_dimming;
    uint32_t t_start;
    uint32_t t_delay;
    
    //Variables de Programación por RTC
    uint8_t rtc_on_h;
    uint8_t rtc_on_m;
    uint8_t rtc_off_h;
    uint8_t rtc_off_m;
} foco_t;

static foco_t focos[MAX_FOCOS];

static foco_t focos[MAX_FOCOS];

/* ==== Helper ==== */
static bool TimerService_Elapsed(uint32_t start, uint32_t delay) {
   return ((int32_t)(tickRead() - start) >= (int32_t)delay);
}

/* ==== API ==== */
void MEF_Luz_Init(void) {
    pwmConfig(0, PWM_ENABLE);     // Inicializa el bloque PWM
    
    // Inicializamos los canales 2 y 3
    pwmConfig(PWM2, PWM_ENABLE_OUTPUT); 
    pwmConfig(PWM3, PWM_ENABLE_OUTPUT); 

    // Ya no es necesario adcConfig(ADC_ENABLE) si el LDR es digital
    
    for(int i=0; i<MAX_FOCOS; i++) {
        focos[i].estado = LUZ_OFF;
        focos[i].brillo = 0;
        focos[i].habilitado_dimming = true;
        focos[i].t_start = 0;
        focos[i].t_delay = 0;
        focos[i].rtc_on_h = 0;
        focos[i].rtc_on_m = 0;
        focos[i].rtc_off_h = 0;
        focos[i].rtc_off_m = 0;

        gpioWrite(FocoGPIO[i], OFF);
        pwmWrite(FocoPWM[i], 0); // duty = 0
    }
}

void MEF_Luz_SetMode(uint8_t id, luz_estado_t modo, uint8_t brillo) {
    if (id >= MAX_FOCOS) return;

    focos[id].estado = modo;
    
    if (modo == LUZ_DIMMING) {
        focos[id].brillo = brillo;
    }
    else if (modo == LUZ_ON) {
        focos[id].brillo = 100;
    }
    else if (modo == LUZ_OFF) {
        focos[id].brillo = 0;
    }
}

void MEF_Luz_SetTimer(uint8_t id, uint32_t duracion_ms) {
    if (id >= MAX_FOCOS) return;

    focos[id].estado = LUZ_TIMER_DELAY;
    focos[id].t_start = tickRead();  // CAMBIO: tickRead() en vez de TimerService_GetTick()
    focos[id].t_delay = duracion_ms;
}

void MEF_Luz_SetRTC_OnTime(uint8_t id, uint8_t hora, uint8_t min) {
    if (id >= MAX_FOCOS) return;
  //  focos[id].estado = LUZ_RTC_SCHEDULE;
    focos[id].rtc_on_h = hora;
    focos[id].rtc_on_m = min;
}

void MEF_Luz_SetRTC_OffTime(uint8_t id, uint8_t hora, uint8_t min) {
    if (id >= MAX_FOCOS) return;
  //  focos[id].estado = LUZ_RTC_SCHEDULE;
    focos[id].rtc_off_h = hora;
    focos[id].rtc_off_m = min;
}

void MEF_Luz_SetTimerDelay(uint8_t id, uint32_t duracion_ms) {
    if (id >= MAX_FOCOS) return;

    focos[id].estado = LUZ_TIMER_DELAY;
    focos[id].t_start = tickRead();
    focos[id].t_delay = duracion_ms;
    focos[id].brillo = 100; // Asumimos 100% mientras está en Timer
}

void MEF_Luz_Update(void) {
    uint32_t ahora = tickRead();
    rtc_t rtc_time; 

    for(int i=0; i<MAX_FOCOS; i++) {
        foco_t *f = &focos[i];

        switch(f->estado){
            case LUZ_OFF:
                gpioWrite(FocoGPIO[i], OFF);
                pwmWrite(FocoPWM[i], 0);
                break;

            case LUZ_ON:
                gpioWrite(FocoGPIO[i], ON);
                pwmWrite(FocoPWM[i], 255); // duty 100%
                break;

            case LUZ_DIMMING:
                if(f->habilitado_dimming){
                    uint8_t duty_val;
                    // LOGICA DE DIMMER 
                    if (f->brillo >= 75)       duty_val = 191; // ~75% de 255
                    else if (f->brillo >= 50)  duty_val = 128; // ~50% de 255
                    else if (f->brillo >= 25)  duty_val = 64;  // ~25% de 255
                    else                       duty_val = 0;   // 0%
                    
                    pwmWrite(FocoPWM[i], duty_val);
                    gpioWrite(FocoGPIO[i], duty_val > 0 ? ON : OFF); // Encender GPIO si el brillo es > 0
                }
                break;

            case LUZ_TIMER_DELAY: 
                if (TimerService_Elapsed(f->t_start, f->t_delay)) {
                    f->estado = LUZ_OFF;
                    gpioWrite(FocoGPIO[i], OFF);
                    pwmWrite(FocoPWM[i], 0);
                } else {
                    gpioWrite(FocoGPIO[i], ON);
                    pwmWrite(FocoPWM[i], (f->brillo * 255) / 100); // Mantener brillo al 100% (o el set)
                }
                break;

            case SENSOR_LUZ: {
                // *** LÓGICA CORREGIDA PARA LDR DIGITAL ***
                bool_t hay_luz = get_current_luminosity();
                uint8_t duty;

                if (hay_luz == TRUE) {
                    // Si hay luz ambiente (TRUE), la luz artificial se APAGA
                    duty = 0; 
                } else {
                    // Si está oscuro (FALSE), la luz artificial se ENCIENDE al 100%
                    duty = 255;
                }

                pwmWrite(FocoPWM[i], duty);
                gpioWrite(FocoGPIO[i], duty > 0 ? ON : OFF);
            } break;
            
            case LUZ_RTC_SCHEDULE: {// TEMPORIZACIÓN POR RTC
                if (rtcRead(&rtc_time) == TRUE) {
                    bool debe_encender = FALSE;
                    uint16_t ahora_minutos = rtc_time.hour * 60 + rtc_time.min;
                    uint16_t on_minutos = f->rtc_on_h * 60 + f->rtc_on_m;
                    uint16_t off_minutos = f->rtc_off_h * 60 + f->rtc_off_m;
                    
                    // Lógica de encendido/apagado por ventana de tiempo:
                    if (on_minutos < off_minutos) {
                        if (ahora_minutos >= on_minutos && ahora_minutos < off_minutos) {
                            debe_encender = TRUE;
                        }
                    } else if (on_minutos > off_minutos) {
                        if (ahora_minutos >= on_minutos || ahora_minutos < off_minutos) {
                            debe_encender = TRUE;
                        }
                    } 
   
                    
                    if (debe_encender) {
                        // Encender al 100%
                        gpioWrite(FocoGPIO[i], ON);
                        pwmWrite(FocoPWM[i], 255);
                    } else {
                        // Apagar
                        gpioWrite(FocoGPIO[i], OFF);
                        pwmWrite(FocoPWM[i], 0);
                    }
                }
            } break;
        }
    }
}
