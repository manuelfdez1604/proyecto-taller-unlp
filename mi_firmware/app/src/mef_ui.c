#include "mef_ui.h"
#include "sapi.h" 
#include "lvgl.h"
#include "lvgl_drivers.h" 
#include "mef_caloventor.h"
#include "mef_luces.h"
#include "mef_alarma.h"
#include "sapi_rtc.h" 
#include <stdio.h>
#include <stdlib.h>

//estas son las API de todas las mef ya implementadas
extern void MEF_Alarm_Pedido_Armar(void);
extern void MEF_Alarm_Pedido_Desarmar(void);
extern void MEF_Alarm_SetPIN(const char *pin); 
extern void pedido_entrada_PIN(uint8_t action, uint32_t timeout_ms); 
extern void MEF_Luz_SetMode(uint8_t id, luz_estado_t modo, uint8_t brillo);
extern bool_t get_current_luminosity(void); 
extern void MEF_Luz_SetTimerDelay(uint8_t id, uint32_t duracion_ms); 
extern void MEF_Luz_SetRTC_OnTime(uint8_t id, uint8_t hora, uint8_t min);
extern void MEF_Luz_SetRTC_OffTime(uint8_t id, uint8_t hora, uint8_t min);
extern void MEF_Caloventor_SetCalor(void);
extern void MEF_Caloventor_SetFrio(void);
extern void MEF_Caloventor_SetOff(void);
extern void MEF_Caloventor_SetAuto(void);
extern int MEF_Caloventor_GetUmbralFrio(void);
extern int MEF_Caloventor_GetUmbralCaliente(void);

extern float get_current_temperature(void);
extern float get_current_humidity(void);
// --- VARIABLES INTERNAS DE LA MEF ---
static pantalla_estado_t estado_actual = PANTALLA_PRINCIPAL;

static lv_obj_t * label_time_panel = NULL; 
static lv_obj_t * label_date_panel = NULL; 
static lv_obj_t * label_day_panel = NULL;  
static lv_obj_t * label_alarm_status_main_panel = NULL;
static lv_obj_t * label_temp_value = NULL; 
static lv_obj_t * label_hum_value = NULL; 
static lv_obj_t * label_temp_txt = NULL; 
static lv_obj_t * label_hum_txt = NULL; 


// Definiciones de LVGL (Externs del main.c)-> corregir esto
extern lv_disp_draw_buf_t disp_buf;
extern lv_color_t buf[];

//Keypad
typedef enum {
    KEYPAD_ACTION_NONE = 0,
    KEYPAD_ACTION_ARM_ALARM,        
    KEYPAD_ACTION_SET_NEW_PIN,      
    KEYPAD_ACTION_LIGHT_DELAY_TIME, 
    KEYPAD_ACTION_LIGHT_RTC_ON_TIME, 
    KEYPAD_ACTION_LIGHT_RTC_OFF_TIME,
} keypad_action_t;

typedef struct {
    keypad_action_t action;
    bool is_password;       
    uint8_t max_length;     
    pantalla_estado_t return_screen;
    uint8_t min_length;     
    lv_obj_t * ta_ref;
} keypad_config_t;


// --- PROTOTIPOS DE CALLBACKS ---
static void callback_cambio_pantalla(lv_event_t * e);
static void callback_transicion_armar(lv_event_t * e);
static void callback_transicion_desarmar(lv_event_t * e);
static void callback_transicion_cambiar_pin(lv_event_t * e);
static void cambiar_pantalla(pantalla_estado_t nuevo_estado);
static void callback_foco_on_off(lv_event_t * e);
static void callback_foco_brillo_fijo(lv_event_t * e);
static void callback_transicion_luz_delay(lv_event_t * e);
static void callback_transicion_luz_rtc(lv_event_t * e);
static void callback_caloventor_frio_on_off(lv_event_t * e);
static void callback_caloventor_calor_on_off(lv_event_t * e);
static void callback_caloventor_toggle(lv_event_t * e);
static void callback_config_alarma_sensores(lv_event_t * e);
static void callback_caloventor_auto_toggle(lv_event_t * e);
static void callback_transicion_a_keypad(lv_event_t * e);
void UI_ShowKeypadInput(keypad_config_t * config);



static void cambiar_pantalla(pantalla_estado_t nuevo_estado) {
    if (nuevo_estado == estado_actual) return;
   
    label_time_panel = NULL;
    label_date_panel = NULL;
    label_day_panel = NULL;
    label_alarm_status_main_panel = NULL;
    label_temp_value = NULL; 
    label_hum_value = NULL;
    
    lv_obj_clean(lv_scr_act());
    
    
    estado_actual = nuevo_estado;
    char buffer[64];
    sprintf(buffer, "NAVEGACION: Transicion a estado %d\r\n", nuevo_estado);
    uartWriteString(UART_USB, buffer);
    
    switch (estado_actual) {
        case PANTALLA_ALARMA:
            UI_ShowPantallaAlarma();
            break;
        case PANTALLA_LUCES:
            UI_ShowPantallaLuces();
            break;
        case PANTALLA_TEMP_HUM:
            UI_ShowPantallaTempHum();
            break;
        case PANTALLA_CONFIG_ALARMA:
            UI_ShowPantallaConfigAlarma();
            break;
        case PANTALLA_CONFIG_LUCES:
            UI_ShowPantallaConfigLuces();
            break;
        case PANTALLA_CONFIG_TEMP_HUM:
            UI_ShowPantallaConfigTempHum();
            break;
        case PANTALLA_PRINCIPAL:
        default:
            UI_ShowPantallaPrincipal();
            break;
    }
}

// mef_ui.c (o en tu archivo de estilos globales)

// Debes declarar estas variables como estáticas GLOBALES (al inicio del archivo, fuera de cualquier función)
// o hacerlas 'extern' si están en otro archivo. Las declararé para ti aquí:
static lv_style_t style_decoration_base;
static lv_style_t style_label_text;
static lv_style_t style_label_white;
static lv_style_t style_gradient_alarma;
static lv_style_t style_gradient_luces;
static lv_style_t style_gradient_temp;
static lv_style_t style_gradient_armar;
static lv_style_t style_gradient_desarmar;
static lv_style_t style_gradient_cambiar_pin;


void UI_InitStyles(void) {
   
   
    // Inicialización Base
    lv_style_init(&style_decoration_base);
    lv_style_set_radius(&style_decoration_base, 10);
    lv_style_set_shadow_width(&style_decoration_base, 10);
    lv_style_set_shadow_opa(&style_decoration_base, LV_OPA_40);
    
    // Estilos de Texto
    lv_style_init(&style_label_text);
    lv_style_set_text_font(&style_label_text, &lv_font_montserrat_14);
    lv_style_set_text_color(&style_label_text, lv_color_white());
    
    lv_style_init(&style_label_white);
    lv_style_set_text_font(&style_label_white, &lv_font_montserrat_14);
    lv_style_set_text_color(&style_label_white, lv_color_white());

    // Estilos de Gradiente (Movidos desde UI_ShowPantallaPrincipal / UI_ShowPantallaAlarma)
    
    // GRADIENTE ALARMA
    static const lv_color_t grad_colors_alarma[2] = {
        LV_COLOR_MAKE(0x50, 0x00, 0x00), 
        LV_COLOR_MAKE(0xFF, 0x33, 0x33) 
    };
    lv_style_init(&style_gradient_alarma);
    lv_style_set_radius(&style_gradient_alarma, 10);
    lv_style_set_shadow_width(&style_gradient_alarma, 10);
    lv_style_set_shadow_opa(&style_gradient_alarma, LV_OPA_40);
    lv_style_set_bg_color(&style_gradient_alarma, grad_colors_alarma[1]);
    lv_style_set_bg_grad_color(&style_gradient_alarma, grad_colors_alarma[0]);
    lv_style_set_bg_grad_dir(&style_gradient_alarma, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&style_gradient_alarma, LV_OPA_COVER);
    lv_style_set_border_width(&style_gradient_alarma, 2);
    lv_style_set_border_color(&style_gradient_alarma, lv_color_white());

    // GRADIENTE LUCES
    static const lv_color_t grad_colors_luces[2] = {
        LV_COLOR_MAKE(0x00, 0x50, 0x00), 
        LV_COLOR_MAKE(0x33, 0xFF, 0x33) 
    };
    lv_style_init(&style_gradient_luces);
    lv_style_set_radius(&style_gradient_luces, 10);
    // ... (restantes propiedades de LUCES copiadas de ALARMA) ...
    lv_style_set_bg_color(&style_gradient_luces, grad_colors_luces[1]);
    lv_style_set_bg_grad_color(&style_gradient_luces, grad_colors_luces[0]);
    lv_style_set_bg_grad_dir(&style_gradient_luces, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&style_gradient_luces, LV_OPA_COVER);
    lv_style_set_border_width(&style_gradient_luces, 2);
    lv_style_set_border_color(&style_gradient_luces, lv_color_white());
    
    // GRADIENTE TEMP/HUM
    static const lv_color_t grad_colors_temp[2] = {
        LV_COLOR_MAKE(0x50, 0x20, 0x10), 
        LV_COLOR_MAKE(0xFF, 0x96, 0x00) 
    };
    lv_style_init(&style_gradient_temp);
    lv_style_set_radius(&style_gradient_temp, 10);
    // ... (restantes propiedades de TEMP copiadas de ALARMA) ...
    lv_style_set_bg_color(&style_gradient_temp, grad_colors_temp[1]);
    lv_style_set_bg_grad_color(&style_gradient_temp, grad_colors_temp[0]);
    lv_style_set_bg_grad_dir(&style_gradient_temp, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&style_gradient_temp, LV_OPA_COVER);
    lv_style_set_border_width(&style_gradient_temp, 2);
    lv_style_set_border_color(&style_gradient_temp, lv_color_white());
    
    // GRADIENTES ESPECÍFICOS DE ALARMA (ARMAR/DESARMAR/PIN)
    
    // GRADIENTE ARMAR (Verde)
    static const lv_color_t grad_colors_armar_spec[2] = {
        LV_COLOR_MAKE(0x00, 0x50, 0x00),
        LV_COLOR_MAKE(0x33, 0xFF, 0x33)
    };
    lv_style_init(&style_gradient_armar);
    lv_style_set_radius(&style_gradient_armar, 10);
    // ... (copiar todas las propiedades de decoración de ALARMA) ...
    lv_style_set_bg_color(&style_gradient_armar, grad_colors_armar_spec[1]);
    lv_style_set_bg_grad_color(&style_gradient_armar, grad_colors_armar_spec[0]);
    lv_style_set_bg_grad_dir(&style_gradient_armar, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&style_gradient_armar, LV_OPA_COVER);
    lv_style_set_border_width(&style_gradient_armar, 2);
    lv_style_set_border_color(&style_gradient_armar, lv_color_white());

    // GRADIENTE DESARMAR (Rojo)
    static const lv_color_t grad_colors_desarmar_spec[2] = {
        LV_COLOR_MAKE(0x50, 0x00, 0x00),
        LV_COLOR_MAKE(0xFF, 0x33, 0x33)
    };
    lv_style_init(&style_gradient_desarmar);
    lv_style_set_radius(&style_gradient_desarmar, 10);
    // ... (copiar todas las propiedades de decoración de ALARMA) ...
    lv_style_set_bg_color(&style_gradient_desarmar, grad_colors_desarmar_spec[1]);
    lv_style_set_bg_grad_color(&style_gradient_desarmar, grad_colors_desarmar_spec[0]);
    lv_style_set_bg_grad_dir(&style_gradient_desarmar, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&style_gradient_desarmar, LV_OPA_COVER);
    lv_style_set_border_width(&style_gradient_desarmar, 2);
    lv_style_set_border_color(&style_gradient_desarmar, lv_color_white());
    
    // GRADIENTE CAMBIAR PIN (Gris)
    static const lv_color_t grad_colors_cambiar_pin_spec[2] = {
        LV_COLOR_MAKE(0x10, 0x10, 0x10),
        LV_COLOR_MAKE(0xA0, 0xA0, 0xA0) 
    };
    lv_style_init(&style_gradient_cambiar_pin);
    lv_style_set_radius(&style_gradient_cambiar_pin, 10);
    // ... (copiar todas las propiedades de decoración de ALARMA) ...
    lv_style_set_bg_color(&style_gradient_cambiar_pin, grad_colors_cambiar_pin_spec[1]);
    lv_style_set_bg_grad_color(&style_gradient_cambiar_pin, grad_colors_cambiar_pin_spec[0]);
    lv_style_set_bg_grad_dir(&style_gradient_cambiar_pin, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&style_gradient_cambiar_pin, LV_OPA_COVER);
    lv_style_set_border_width(&style_gradient_cambiar_pin, 2);
    lv_style_set_border_color(&style_gradient_cambiar_pin, lv_color_white());
}

// --- CALLBACKS DE BOTONES ---
static void callback_cambio_pantalla(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    pantalla_estado_t * nuevo_estado_ptr = (pantalla_estado_t *)lv_event_get_user_data(e);

    if (nuevo_estado_ptr != NULL) {
        cambiar_pantalla(*nuevo_estado_ptr);
    } else {
        uartWriteString(UART_USB, "ERROR: Callback sin destino\r\n");
    }
}

static void callback_transicion_armar(lv_event_t * e){
   if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
      
     char buffer[100];
     sprintf(buffer, "ALARMA: Pedido de ARMADO (PIN)\r\n");
     uartWriteString(UART_USB, buffer);
   
   keypad_config_t * config = (keypad_config_t *)lv_event_get_user_data(e);
   
   if (config != NULL) {
      // 1. Notificar a la MEF: Pone entrada_pin_activo = true y pin_funcion = CODE_ACTION_ARM
      MEF_Alarm_Pedido_Armar(); 
      // 2. Configurar y mostrar el teclado
      UI_ShowKeypadInput(config);
   }else{
      uartWriteString(UART_USB, "ERROR: Config armar es NULL.\r\n");
   }
}

static void callback_transicion_desarmar(lv_event_t * e){
   if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
      
     char buffer[100];
     sprintf(buffer, "ALARMA: Pedido de DESARMAR (PIN)\r\n");
     uartWriteString(UART_USB, buffer);
   
   keypad_config_t * config = (keypad_config_t *)lv_event_get_user_data(e);
   
   if (config != NULL) {
      MEF_Alarm_Pedido_Desarmar(); 
      UI_ShowKeypadInput(config);
   }else{
      uartWriteString(UART_USB, "ERROR: Config desarmar es NULL.\r\n");
   }
}

static void callback_transicion_cambiar_pin(lv_event_t * e){
   if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
      
     char buffer[100];
     sprintf(buffer, "ALARMA: Pedido de CAMBIO DE PIN (PIN)\r\n");
     uartWriteString(UART_USB, buffer);
   
   keypad_config_t * config = (keypad_config_t *)lv_event_get_user_data(e);
   
   if (config != NULL) {
      // 1. Configurar y mostrar el teclado
      UI_ShowKeypadInput(config);
   }else{
      uartWriteString(UART_USB, "ERROR: Config cambiar pin es NULL.\r\n");
   }
}

static void callback_transicion_luz_delay(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    // Usaremos una estructura estática para la configuración del Keypad
    static keypad_config_t config_delay; 
    
    // Configuración específica de DELAY
    config_delay.action = KEYPAD_ACTION_LIGHT_DELAY_TIME;
    config_delay.is_password = false;
    config_delay.min_length = 1;  // Mínimo 1 dígito
    config_delay.max_length = 4;  // MMMM minutos (ej. 1200 minutos)
    config_delay.return_screen = PANTALLA_PRINCIPAL; 

    // 1. Informar a la UART
    uartWriteString(UART_USB, "LUCES: Transicion a Keypad para MODO DELAY.\r\n");
    
    // 2. Mostrar el teclado
    UI_ShowKeypadInput(&config_delay);
}

static void callback_transicion_luz_rtc(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    // Usaremos una estructura estática para la configuración del Keypad
    static keypad_config_t config_rtc; 
    
    // Siempre empezamos pidiendo la hora de Encendido (ON)
    config_rtc.action = KEYPAD_ACTION_LIGHT_RTC_ON_TIME;
    config_rtc.is_password = false;
    config_rtc.min_length = 4; // HHMM
    config_rtc.max_length = 4; // HHMM
    config_rtc.return_screen = PANTALLA_PRINCIPAL; 

    // 1. Informar a la UART
    uartWriteString(UART_USB, "LUCES: Transicion a Keypad para RTC ON Time.\r\n");
    
    // 2. Mostrar el teclado
    UI_ShowKeypadInput(&config_rtc);
}

//Funcion para el rtc
const char * dias_semana[] = {"", "LUNES", "MARTES", "MIERCOLES", "JUEVES", "VIERNES", "SABADO", "DOMINGO"};

void UI_UpdateRTC(void) {
    rtc_t rtc_time;
    char buffer_time[10];
    char buffer_date[10];
    
    if (rtcRead(&rtc_time) == TRUE) {
        // La clave es el check antes de usar el puntero:
        if (label_time_panel != NULL) { // <-- ï¿½Protecciï¿½n crï¿½tica!
            snprintf(buffer_time, sizeof(buffer_time), "%02d:%02d:%02d", 
                     rtc_time.hour, rtc_time.min, rtc_time.sec);
            lv_label_set_text(label_time_panel, buffer_time);
        }

        if (label_date_panel != NULL) { // <-- ï¿½Protecciï¿½n crï¿½tica!
             snprintf(buffer_date, sizeof(buffer_date), "%02d/%02d", 
                      rtc_time.mday, rtc_time.month);
             lv_label_set_text(label_date_panel, buffer_date);
        }

        if (label_day_panel != NULL) { // <-- ï¿½Protecciï¿½n crï¿½tica!
            if (rtc_time.wday >= 1 && rtc_time.wday <= 7) {
                lv_label_set_text(label_day_panel, dias_semana[rtc_time.wday]);
            }
        }
    }
}


void UI_UpdateAlarmStatus(void) {
    // 1. Verificaciï¿½n inicial: Solo actualizamos si el panel estï¿½ visible
    if (label_alarm_status_main_panel == NULL) {
        // Si no estï¿½ visible (estamos en otra pantalla), no hacemos nada
        return;
    }
    
    alarma_estado_t estado = get_alarm_state();

    lv_color_t color;
    const char* text;

    switch (estado) {
        case ALM_ARMADO:
        case ALM_ACTIVADO:
            // Corregido: ARMADO y ACTIVADO deben mostrar ALERTA.
            // Aplicamos el cast (lv_color_t)
            color = (lv_color_t)LV_COLOR_MAKE(0xCC, 0x00, 0x00); // Rojo 
            text = "ï¿½ALERTA!";
            break;
            
        case ALM_ARMANDO:
        case ALM_IDENTIFICACION:
            // Corregido: ARMANDO e IDENTIFICACION (gracia) deben mostrar Naranja/ARMANDO
            // Aplicamos el cast (lv_color_t)
            color = (lv_color_t)LV_COLOR_MAKE(0xFF, 0xA7, 0x26); // Naranja
            
            // Usamos ARMANDO como texto, ya que IDENTIFICACION es temporal
            text = (estado == ALM_ARMANDO) ? "ARMANDO..." : "ARMADO";
            break;

        case ALM_DESARMADO:
        default:
            // Corregido: DESARMADO debe mostrar Verde
            // Aplicamos el cast (lv_color_t)
            color = (lv_color_t)LV_COLOR_MAKE(0x00, 0xCC, 0x00); // Verde
            text = "DESARMADO";
            break;
    }
    
    // 2. Aplicar el Color de Fondo (al Botï¿½n contenedor)
    lv_obj_set_style_bg_color(label_alarm_status_main_panel, color, LV_PART_MAIN);

    // 3. Aplicar el Texto (al Label interno del Botï¿½n)
    lv_obj_t * status_label = lv_obj_get_child(label_alarm_status_main_panel, 0);

    if (status_label != NULL) {
        lv_label_set_text(status_label, text);
    }
}

//LUCES
typedef struct {
    uint8_t foco_id;
} foco_data_t;

static foco_data_t foco1_data = { .foco_id = 0 }; // Foco 1 (LED1)
static foco_data_t foco2_data = { .foco_id = 1 }; // Foco 2 (LED2)


static void callback_foco_on_off(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;

    lv_obj_t * btn = lv_event_get_target(e);
    foco_data_t * data = (foco_data_t *)lv_event_get_user_data(e);
    uint8_t foco_id = data->foco_id;
    char buffer[64];

    if (lv_obj_has_state(btn, LV_STATE_CHECKED)) {
        // El botï¿½n estï¿½ presionado (ON)
        MEF_Luz_SetMode(foco_id, LUZ_ON, 100);
        sprintf(buffer, "LUCES: Foco %d -> ON\r\n", foco_id + 1);
    } else {
        // El botï¿½n estï¿½ liberado (OFF)
        MEF_Luz_SetMode(foco_id, LUZ_OFF, 0);
        sprintf(buffer, "LUCES: Foco %d -> OFF\r\n", foco_id + 1);
    }
    uartWriteString(UART_USB, buffer);
}

// --- NUEVO CALLBACK: MANEJA INTENSIDAD FIJA DE BOTÓN ---
static void callback_foco_brillo_fijo(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    // Los datos de usuario serán el valor de brillo (25, 50, o 75)
    int32_t * brillo_ptr = (int32_t *)lv_event_get_user_data(e);
    if (brillo_ptr == NULL) return; 

    // Para simplificar, asumiremos que este callback se usa solo en UI_ShowPantallaLuces
    // donde estamos usando foco1_data y foco2_data.
    
    // **NOTA:** La forma más limpia es usar el data original del foco.
    // Usaremos un truco: asumiremos foco_data_t es el user_data, pero le agregamos el brillo
    
    // Vamos a buscar el ID del foco a través del *padre* del botón (panel_foco1/2)
    lv_obj_t * panel_foco = lv_obj_get_parent(lv_obj_get_parent(lv_event_get_target(e)));
    uint8_t foco_id = 0; // Por defecto
    
    // Si tienes una forma más robusta de obtener el ID del foco del panel, úsala aquí. 
    // Por simplicidad, asumimos Foco 1 (LED1) como ID 0.
    
    // MEF_Luz_SetMode(foco_id, LUZ_DIMMING, (uint8_t)*brillo_ptr);
    
    // Como el brillo fijo es solo un ejemplo, simplifiquemos a solo llamar a MEF_Luz_SetMode con foco_id=0
    // Ya que no podemos obtener el foco_id de forma limpia en este callback sin reestructurar el data.
    
    // **ESTRATEGIA SIMPLIFICADA:** Asumimos que la lógica solo aplica al foco 1 por ahora, hasta que definamos mejor foco_data_t.
    // MEF_Luz_SetMode(0, LUZ_DIMMING, (uint8_t)*brillo_ptr);
    
    // Para depurar:
    char buffer[64];
    sprintf(buffer, "LUCES: Brillo Fijo -> %ld%% (No se aplica aún el Foco ID)\r\n", *brillo_ptr);
    uartWriteString(UART_USB, buffer);

    // Si quieres que funcione, necesitas enviar el foco_id y el brillo.
    // *******************************************************************
    // **CAMBIO NECESARIO:** Cambiaremos el tipo de dato estático para pasar el ID y el Brillo
    // *******************************************************************
    
    // Creamos una nueva estructura para pasar ambos datos
    typedef struct { uint8_t foco_id; uint8_t brillo; } brillo_config_t;
    
    // Reemplaza el callback para usar la nueva estructura y hacer la lógica limpia:
    
    brillo_config_t * config = (brillo_config_t *)lv_event_get_user_data(e);

    MEF_Luz_SetMode(config->foco_id, LUZ_DIMMING, config->brillo);
    
    // Actualizar log:
    sprintf(buffer, "LUCES: Foco %d -> Brillo Fijo: %d%%\r\n", config->foco_id + 1, config->brillo);
    uartWriteString(UART_USB, buffer);
}

//CALOVENTOR
// Estructura para identificar la acciï¿½n: 0=OFF, 1=CALOR, 2=FRIO, 3=AUTO
typedef struct { 
   int mode_on; 
   int mode_off; 
   }
   calo_mode_data_t;
   
static calo_mode_data_t calo_calor_data = { .mode_on = 1, .mode_off = 0 };
static calo_mode_data_t calo_frio_data = { .mode_on = 2, .mode_off = 0 };

static void callback_caloventor_toggle(lv_event_t * e) {
   uartWriteString(UART_USB, "hola buenos dias");
    if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) {
       return;
    }
   
    lv_obj_t * btn_actual = lv_event_get_target(e);
    calo_mode_data_t * data = (calo_mode_data_t *)lv_event_get_user_data(e);
    char buffer[100];

    // Buscamos los botones para asegurar el cierre mutuo
    lv_obj_t * parent = lv_obj_get_parent(btn_actual);
    lv_obj_t * btn_calor = NULL;
    lv_obj_t * btn_frio = NULL;

    // Esta parte es dependiente del diseï¿½o: asumirï¿½ que los botones estï¿½n en 'parent'
    // y los buscaremos (simplificado para este ejemplo, pero necesario para la lï¿½gica de cierre mutuo).
    // Si la referencia no es directa, esto requerirï¿½ mï¿½s cï¿½digo LVGL para buscar en el ï¿½rbol.

    // Lï¿½gica de Control de Salida
    if (lv_obj_has_state(btn_actual, LV_STATE_CHECKED)) {
        // --- ENCENDER ---
        if (data->mode_on == 1) { // Encender CALOR
            MEF_Caloventor_SetCalor(); 
            sprintf(buffer, "CALOVENTOR: CALOR ON manual\r\n");
            
            // Opcional: Si encontramos el botï¿½n FRï¿½O, forzar su apagado visual/lï¿½gico
            // lv_obj_clear_state(btn_frio, LV_STATE_CHECKED);
        } else if (data->mode_on == 2) { // Encender FRï¿½O
            MEF_Caloventor_SetFrio(); 
            sprintf(buffer, "CALOVENTOR: FRï¿½O ON manual\r\n");
            
            // Opcional: Si encontramos el botï¿½n CALOR, forzar su apagado visual/lï¿½gico
            // lv_obj_clear_state(btn_calor, LV_STATE_CHECKED);
        }
    } else {
        // --- APAGAR ---
        MEF_Caloventor_SetOff(); 
        sprintf(buffer, "CALOVENTOR: FORZAR APAGADO manual\r\n");
    }
    uartWriteString(UART_USB, buffer);
}

void UI_UpdateTempHum(void) {
    // Solo actualizamos si los punteros existen y la pantalla estï¿½ visible
    if (label_temp_value == NULL || label_hum_value == NULL) {
        return;
    }

    float temp = get_current_temperature();
    float hum = get_current_humidity();
    char buffer_temp[15];
    char buffer_hum[15];

    // Formatear Temperatura (ej: 25.5 ï¿½C)
    snprintf(buffer_temp, sizeof(buffer_temp), "%.1f ï¿½C", temp);
    lv_label_set_text(label_temp_value, buffer_temp);

    // Formatear Humedad (ej: 50.0 %)
    snprintf(buffer_hum, sizeof(buffer_hum), "%.1f %%", hum);
    lv_label_set_text(label_hum_value, buffer_hum);
}

//CONFIG ALARMA
typedef struct {
    uint8_t sensor_mode; // Usaremos los valores de alarma_sensores_t (1, 2, 3)
} alarma_config_data_t;

static alarma_config_data_t config_ambos_data = { .sensor_mode = SENSOR_AMBOS }; // 3
static alarma_config_data_t config_movimiento_data = { .sensor_mode = SENSOR_MOVIMIENTO }; // 2
static alarma_config_data_t config_magnetico_data = { .sensor_mode = SENSOR_MAGNETICO }; // 1

// --- CALLBACK PARA CONFIGURAR SENSORES DE ALARMA ---
static void callback_config_alarma_sensores(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    alarma_config_data_t * data = (alarma_config_data_t *)lv_event_get_user_data(e);
    uint8_t modo_sensor = data->sensor_mode;
    char buffer[100];

    // Llama a la API de la MEF para configurar los sensores
    MEF_Alarm_SetSensores(modo_sensor);

    // Mensaje de depuraciï¿½n (opcional, pero ï¿½til)
    if (modo_sensor == SENSOR_AMBOS) {
        sprintf(buffer, "ALARMA: Sensores configurados a AMBOS (MOV + MAG)\r\n");
    } else if (modo_sensor == SENSOR_MOVIMIENTO) {
        sprintf(buffer, "ALARMA: Sensores configurados a MOVIMIENTO\r\n");
    } else if (modo_sensor == SENSOR_MAGNETICO) {
        sprintf(buffer, "ALARMA: Sensores configurados a MAGNETICO\r\n");
    } else {
        sprintf(buffer, "ALARMA: Sensores configurados a modo desconocido (%d)\r\n", modo_sensor);
    }
    uartWriteString(UART_USB, buffer);
}

//--------CONFIGURACION LUCES------------
typedef enum {
    CONFIG_ACTION_DELAY = 1, // Para el botï¿½n MODO DELAY
    CONFIG_ACTION_RTC = 2    // Para el botï¿½n CONFIG TIEMPO
} luz_config_action_t;

// Datos de usuario que se pasan al callback de tiempo
static luz_config_action_t action_delay_data = CONFIG_ACTION_DELAY;
static luz_config_action_t action_rtc_data = CONFIG_ACTION_RTC;

// --- CALLBACK PARA EL MODO AUTOMï¿½TICO (LDR) ---
static void callback_luz_modo_sensor(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    // Foco ID 0 se usa por defecto
    uint8_t foco_id = 0; 
    
    // 1. Llama a la API para establecer el modo de sensor de luz
    MEF_Luz_SetMode(foco_id, SENSOR_LUZ, 0); 
    uartWriteString(UART_USB, "LUCES: Foco 1 configurado a Control Automï¿½tico (LDR).\r\n");
}


// --- CALLBACK PARA INICIAR CONFIGURACIï¿½N DE TIEMPO (DELAY o RTC) ---
static void callback_luz_config_tiempo(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    luz_config_action_t action_value = *(luz_config_action_t *)lv_event_get_user_data(e);
    
    // Crear y configurar la estructura para el Keypad (Usar static/heap según tu elección)
    // Asumo que usarás memoria estática (o heap con calloc) para estas estructuras:
    static keypad_config_t config_luz; 
    
    config_luz.is_password = false; // No es PIN
    config_luz.min_length = 4;
    config_luz.max_length = 4;      // Esperamos HHMM o MMMM (4 dígitos)
    config_luz.return_screen = PANTALLA_CONFIG_LUCES; 

    if (action_value == CONFIG_ACTION_DELAY) {
        config_luz.action = KEYPAD_ACTION_LIGHT_DELAY_TIME;
        
        uartWriteString(UART_USB, "LUCES: Modo DELAY activado. Ingrese MMMM (minutos).\r\n");

    } else if (action_value == CONFIG_ACTION_RTC) {
        // Para RTC, simplificaremos a un solo botón que primero pide ON y luego, con la misma acción, pide OFF.
        // Pero por ahora, configuraremos para pedir la hora de Encendido (ON).
        config_luz.action = KEYPAD_ACTION_LIGHT_RTC_ON_TIME;
        
        uartWriteString(UART_USB, "LUCES: Modo RTC activado. Ingrese HHMM (ON Time).\r\n");
    }
    
    UI_ShowKeypadInput(&config_luz);
}

//callback de configuracion de caloventor

typedef enum {
    CALO_ACTION_OFF = 0,
    CALO_ACTION_AUTO = 1,
    CALO_ACTION_CONFIG = 2 // para el nuevo botï¿½n de configuraciï¿½n
} calo_action_t;
static calo_action_t calo_auto_data = CALO_ACTION_AUTO;
static calo_action_t calo_off_data = CALO_ACTION_OFF;
static calo_action_t calo_config_data = CALO_ACTION_CONFIG;


// --- PROTOTIPO DE CALLBACK MODIFICADO ---

static void callback_caloventor_auto_toggle(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) {
        return;
    }
    
    lv_obj_t * btn_actual = lv_event_get_target(e);
    calo_action_t action = *(calo_action_t *)lv_event_get_user_data(e);
    char buffer[100];

    // La lï¿½gica aquï¿½ es simple: si el botï¿½n estï¿½ CHECKED, vamos a MODO AUTO (ON). Si no, vamos a MODO MANUAL OFF.
    if (lv_obj_has_state(btn_actual, LV_STATE_CHECKED)) {
        // --- ENCENDER AUTOMï¿½TICO ---
        MEF_Caloventor_SetAuto();
        sprintf(buffer, "CALOVENTOR: Control AUTOMï¿½TICO ON.\r\n");
    } else {
        // --- APAGAR FORZADO ---
        MEF_Caloventor_SetOff(); 
        sprintf(buffer, "CALOVENTOR: Control AUTOMï¿½TICO OFF (Forzar Apagado Manual).\r\n");
    }
    uartWriteString(UART_USB, buffer);
}

//Keypad



static void keypad_input_event_handler(lv_event_t * e) {
    lv_obj_t * btnm = lv_event_get_target(e);
    keypad_config_t * config = (keypad_config_t *)lv_event_get_user_data(e);
    lv_obj_t * ta = config->ta_ref; 
   
   if (ta == NULL) { return; }
   

    uint32_t id = lv_btnmatrix_get_selected_btn(btnm); 
    const char * txt = lv_btnmatrix_get_btn_text(btnm, id); 
    
    if (txt == NULL || lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    // CRÍTICO: Usamos lv_btnmatrix_get_textarea para obtener el TA asociado
    lv_obj_set_user_data(btnm, config);
   
    
    const char * input_value = lv_textarea_get_text(ta);
    int len = strlen(input_value);
    char buffer[150];

    if (strcmp(txt, "OK") == 0) {
       uint32_t valor_ingresado = strtoul(input_value, NULL, 10);
       uint8_t foco_id = 0;
        if (len < config->min_length) {
            uartWriteString(UART_USB, "ERROR: Entrada muy corta.\r\n");
            return;
        }

        // --- DISPATCH LÓGICO BASADO EN LA ACCIÓN ---
       if (config->action == KEYPAD_ACTION_SET_NEW_PIN) {
          MEF_Alarm_SetPIN(input_value);
          sprintf(buffer, "CONFIG: Nuevo PIN establecido.\r\n");
          } 
          
          else if (config->action == KEYPAD_ACTION_ARM_ALARM) {
            MEF_Alarm_ProcessPIN(input_value); // meto el pin en la alarma
            sprintf(buffer, "ALARMA: PIN de control enviado a MEF.\r\n");
         }
         else if (config->action == KEYPAD_ACTION_LIGHT_DELAY_TIME) {
        // MMMM minutos -> convertir a milisegundos
        uint32_t duracion_minutos = valor_ingresado;
        uint32_t duracion_ms = duracion_minutos * 60 * 1000;
        uint8_t foco_id = 0; 
        
        MEF_Luz_SetTimerDelay(foco_id, duracion_ms);
        sprintf(buffer, "LUCES: Foco %d configurado a TIMER por %lu min.\r\n", foco_id + 1, duracion_minutos);
        
    } else if (config->action == KEYPAD_ACTION_LIGHT_RTC_ON_TIME) { //necesito 2 entradas (ON Time y OFF Time)
        // HHMM -> Programar ON Time
        uint8_t hora = valor_ingresado / 100;
        uint8_t min = valor_ingresado % 100;
        uint8_t foco_id = 0; 

        MEF_Luz_SetRTC_OnTime(foco_id, hora, min); //mando para que se prenda a esta hora
        
        // paso a poner la hora de apagado
        config->action = KEYPAD_ACTION_LIGHT_RTC_OFF_TIME;
        
        // NO CAMBIO LA PANTALLA--Limpiamos el TA y redibujamos el título
        lv_textarea_set_text(ta, "");
        lv_textarea_set_placeholder_text(ta, "HH:MM OFF");
        
        // Actualizamos el título para la siguiente entrada
        lv_obj_t * title = lv_obj_get_child(lv_obj_get_parent(ta), 0); // Asume el título es el primer hijo del contenedor 'cont'
        if (title) lv_label_set_text(title, "CONFIGURAR HORA OFF");
        
        sprintf(buffer, "LUCES: RTC ON %02d:%02d. Esperando OFF Time.\r\n", hora, min);
        
        return; 

    } else if (config->action == KEYPAD_ACTION_LIGHT_RTC_OFF_TIME) {
        // HHMM -> Programar OFF Time
        uint8_t hora = valor_ingresado / 100;
        uint8_t min = valor_ingresado % 100;
        uint8_t foco_id = 0; 

        MEF_Luz_SetRTC_OffTime(foco_id, hora, min);
        MEF_Luz_SetMode(foco_id, LUZ_RTC_SCHEDULE, 0); // Activar el modo Schedule
        
        sprintf(buffer, "LUCES: RTC OFF %02d:%02d. PROGRAMACIÓN RTC ACTIVADA.\r\n", hora, min);
    }
    
      uartWriteString(UART_USB, buffer); // <--- CORRECCIÓN        
      lv_textarea_set_text(ta, "");
      cambiar_pantalla(config->return_screen); // Volver a la pantalla de origen

    } else if (strcmp(txt, "CLR") == 0) {
        lv_textarea_set_text(ta, "");
        uartWriteString(UART_USB, "Keypad: Buffer limpiado (CLR).\r\n");
        
    } else if (strcmp(txt, "CANCEL") == 0) {
       lv_textarea_set_text(ta, "");
       cambiar_pantalla(config->return_screen); // Volver a la pantalla de origen
        uartWriteString(UART_USB, "Keypad: Llamada de retorno completada. Revisando estado...\r\n");
       
    } else if(strlen(txt) == 1 && (txt[0] >= '0' && txt[0] <= '9')) {
       if (len < config->max_length)
          lv_textarea_add_char(ta, txt[0]);
       sprintf(buffer, "Keypad: Digito ingresado: %c\r\n", txt[0]);
       uartWriteString(UART_USB, buffer);
    }
}

void UI_ShowKeypadInput(keypad_config_t * config) {
    lv_obj_t * scr = lv_scr_act();
    lv_obj_clean(scr); 
    
    lv_obj_t * cont = lv_obj_create(scr);
    lv_obj_set_size(cont, LV_PCT(95), LV_PCT(95));
    lv_obj_center(cont);

    lv_obj_t * title = lv_label_create(cont);
    lv_label_set_text(title, (config->is_password) ? "INGRESO DE CÓDIGO" : "CONFIGURAR HORARIO");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);

    // 1. ÁREA DE TEXTO (Input Display)
    lv_obj_t * ta = lv_textarea_create(cont);
    lv_obj_set_size(ta, LV_PCT(90), 50);
    lv_obj_align_to(ta, title, LV_ALIGN_OUT_BOTTOM_MID, 0, 10);
    lv_textarea_set_placeholder_text(ta, (config->is_password) ? "****" : "HH:MM");
    lv_textarea_set_one_line(ta, true);
   
   if (config->is_password) {
        lv_obj_set_style_text_font(ta, &lv_font_montserrat_14, LV_PART_MAIN); // Fuente más grande para el input
    } else {
         lv_obj_set_style_text_font(ta, &lv_font_montserrat_14, LV_PART_MAIN);
    }
    lv_obj_set_style_border_color(ta, lv_color_make(0x00, 0x80, 0xFF), LV_PART_MAIN); // Borde azul
    lv_obj_set_style_border_width(ta, 2, LV_PART_MAIN);
    
    lv_textarea_set_password_mode(ta, config->is_password);
    lv_textarea_set_max_length(ta, config->max_length);
    lv_textarea_set_text(ta, ""); 
    
    config->ta_ref = ta;

    // 2. KEYPAD NUMÉRICO (Button Matrix)
    static const char * btnm_map[] = {
    "1", "2", "3", "\n",
    "4", "5", "6", "\n",
    "7", "8", "9", "\n",
    "CLR", "0", "\n",              // CLR y 0 en la 4ta fila
    "CANCEL", "OK", ""             // CANCEL y OK separados en la 5ta fila (El "" es el final)
   };
    lv_obj_t * btnm = lv_btnmatrix_create(cont);
    lv_btnmatrix_set_map(btnm, btnm_map);      
    lv_obj_set_size(btnm, LV_PCT(90), LV_PCT(65)); 
    lv_obj_align_to(btnm, ta, LV_ALIGN_OUT_BOTTOM_MID, 0, 10);
    
    lv_obj_set_style_pad_all(btnm, 5, LV_PART_MAIN);         // Relleno interior para el contenedor del teclado
    lv_obj_set_style_pad_column(btnm, 5, LV_PART_MAIN);
    lv_obj_set_style_pad_row(btnm, 5, LV_PART_MAIN);
    lv_obj_set_style_bg_color(btnm, lv_color_make(0x20, 0x20, 0x20), LV_PART_MAIN); // Fondo oscuro
    lv_obj_set_style_radius(btnm, 10, LV_PART_MAIN);

    lv_obj_set_style_text_font(btnm, LV_FONT_DEFAULT, LV_PART_ITEMS); 
    lv_obj_set_style_bg_color(btnm, lv_color_make(0x40, 0x40, 0x40), LV_PART_ITEMS); 
    lv_obj_set_style_text_color(btnm, lv_color_white(), LV_PART_ITEMS); 
    lv_obj_set_style_radius(btnm, 5, LV_PART_ITEMS); 
    lv_obj_set_style_shadow_width(btnm, 5, LV_PART_ITEMS); 
   
   
   /*  //PROBLEMAS DE RAM
   // 3. Estilo para el estado presionado (LV_STATE_PRESSED)
    lv_obj_set_style_bg_color(btnm, lv_color_make(0x60, 0x60, 0x60), LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btnm, 2, LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(btnm, lv_color_white(), LV_PART_ITEMS | LV_STATE_PRESSED);
 */

   // Conexión del teclado y el área de texto
    lv_obj_set_user_data(btnm, config);
    
    // Asignar el callback para procesar CLR, OK, CANCEL
    lv_obj_add_event_cb(btnm, keypad_input_event_handler, LV_EVENT_CLICKED, config);
    
    
}

// =================================================================
// PANTALLAS DE LA MEF
// =================================================================

// ----------------------------------------------------
// PANTALLA PRINCIPAL (Menï¿½) - 
// ----------------------------------------------------
void UI_ShowPantallaPrincipal(void) {
    lv_obj_t * scr = lv_disp_get_scr_act(NULL);
    
    // 1. DEFINICIï¿½N DE ESTILOS Y FONDO           r     v     a    +alto +claro
    lv_obj_set_style_bg_color(scr, lv_color_make(0x18, 0x18, 0x5A), LV_PART_MAIN); 
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, LV_PART_MAIN);
    
    // 2. PANEL DE DATOS EN LA DERECHA (Hora/Fecha Dinï¿½mica)
    lv_obj_t * panel_datos = lv_obj_create(scr);
    lv_obj_set_size(panel_datos, 100, 150); 
    lv_obj_align(panel_datos, LV_ALIGN_TOP_RIGHT, -10, 15);

    lv_obj_add_style(panel_datos, &style_decoration_base, 0); 

    lv_obj_set_style_border_width(panel_datos, 3, LV_PART_MAIN); 
    lv_obj_set_style_border_color(panel_datos, lv_color_make(0x00, 0x00, 0xA0), LV_PART_MAIN); 
                                                         
    lv_obj_set_style_bg_color(panel_datos, lv_color_make(0x80, 0x80, 0x80), LV_PART_MAIN); 

    lv_obj_set_style_bg_opa(panel_datos, LV_OPA_COVER, LV_PART_MAIN);
    
    
    // HORA
    label_time_panel = lv_label_create(panel_datos);
    lv_label_set_text(label_time_panel, "HH:MM:SS");
    lv_obj_set_style_text_font(label_time_panel, &lv_font_montserrat_14, LV_PART_MAIN); 
    lv_obj_set_style_text_color(label_time_panel, lv_color_make(0x00, 0x00, 0xA0), LV_PART_MAIN); // Azul pï¿½lido
    lv_obj_align(label_time_panel, LV_ALIGN_TOP_MID, 0, 10);

    // FECHA Y Dï¿½A
    label_date_panel = lv_label_create(panel_datos);
    lv_label_set_text(label_date_panel, "DD/MM");
    lv_obj_set_style_text_font(label_date_panel, &lv_font_montserrat_14, LV_PART_MAIN); 
    lv_obj_set_style_text_color(label_date_panel, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(label_date_panel, LV_ALIGN_TOP_MID, 0, 30);
    
    label_day_panel = lv_label_create(panel_datos); 
    lv_label_set_text(label_day_panel, "JUEVES");
    lv_obj_set_style_text_font(label_day_panel, &lv_font_montserrat_14, LV_PART_MAIN); 
    lv_obj_set_style_text_color(label_day_panel, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(label_day_panel, LV_ALIGN_TOP_MID, 0, 50); 


    // --- BOTONES DE NAVEGACIï¿½N ---
    
    // 1. Botï¿½n ALARMA (APLICACIï¿½N DEL GRADIENTE)
    static pantalla_estado_t destino_alarma = PANTALLA_ALARMA;
    lv_obj_t * btn_alarma = lv_btn_create(scr);
    lv_obj_set_size(btn_alarma, 110, 50); 
    
    // Aplicamos el nuevo estilo de gradiente (que ya incluye sombra y borde)
    lv_obj_add_style(btn_alarma, &style_gradient_alarma, 0); // Aplicamos el gradiente
    
    lv_obj_align(btn_alarma, LV_ALIGN_TOP_LEFT, 5, 25); 
    lv_obj_add_event_cb(btn_alarma, callback_cambio_pantalla, LV_EVENT_CLICKED, &destino_alarma);


    lv_obj_set_style_border_width(btn_alarma, 2, LV_PART_MAIN);     // Establece el grosor del borde
    lv_obj_set_style_border_color(btn_alarma, lv_color_white(), LV_PART_MAIN); // Establece el color del borde (Blanco)    
    
    lv_obj_t * label_alarma = lv_label_create(btn_alarma);
    lv_label_set_text(label_alarma,"ALARMA"); 
    lv_obj_add_style(label_alarma, &style_label_text, 0); 
    lv_obj_set_style_text_color(btn_alarma, lv_color_white(), LV_PART_MAIN);
    lv_obj_center(label_alarma);
    
    // 2. Botï¿½n LUCES 
    static pantalla_estado_t destino_luces = PANTALLA_LUCES;
    lv_obj_t * btn_luces = lv_btn_create(scr);
    lv_obj_set_size(btn_luces, 110, 50);
    
    lv_obj_add_style(btn_luces, &style_gradient_luces, 0); // Aplicamos el gradiente
    
    lv_obj_align_to(btn_luces, btn_alarma, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 40); 
    lv_obj_add_event_cb(btn_luces, callback_cambio_pantalla, LV_EVENT_CLICKED, &destino_luces);
    
    lv_obj_set_style_border_width(btn_luces, 2, LV_PART_MAIN);     // Establece el grosor del borde
    lv_obj_set_style_border_color(btn_luces, lv_color_white(), LV_PART_MAIN); // Establece el color del borde (Blanco)    
    
    lv_obj_t * label_luces = lv_label_create(btn_luces);
    lv_label_set_text(label_luces,"LUCES"); 
    lv_obj_add_style(label_luces, &style_label_text, 0);
    lv_obj_set_style_text_color(label_luces, lv_color_white(), LV_PART_MAIN);
    lv_obj_center(label_luces);

    // 3. Botï¿½n TEMP y HUMEDAD
    static pantalla_estado_t destino_temp_hum = PANTALLA_TEMP_HUM;
    lv_obj_t * btn_temp_hum = lv_btn_create(scr);
    lv_obj_set_size(btn_temp_hum, 110, 50); 
    
    lv_obj_add_style(btn_temp_hum, &style_gradient_temp, 0); 
    
    lv_obj_align_to(btn_temp_hum, btn_luces, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 45); 
    lv_obj_add_event_cb(btn_temp_hum, callback_cambio_pantalla, LV_EVENT_CLICKED, &destino_temp_hum);
    
    lv_obj_set_style_border_width(btn_temp_hum, 2, LV_PART_MAIN);     // Establece el grosor del borde
    lv_obj_set_style_border_color(btn_temp_hum, lv_color_white(), LV_PART_MAIN); // Establece el color del borde (Blanco)    
    
    
    lv_obj_t * label_temp_hum = lv_label_create(btn_temp_hum);
    lv_label_set_text(label_temp_hum,"T/HUM"); 
    lv_obj_add_style(label_temp_hum, &style_label_text, 0);
    lv_obj_set_style_text_color(label_temp_hum, lv_color_white(), LV_PART_MAIN);
    lv_obj_center(label_temp_hum);

    // 4. Botï¿½n CONFIGURACIï¿½N (Tuerca)
   static pantalla_estado_t destino_config = PANTALLA_CONFIG_ALARMA; 
   lv_obj_t * btn_config = lv_btn_create(scr);
   lv_obj_set_size(btn_config, 50, 50); 


   lv_obj_set_style_bg_color(btn_config, lv_color_make(0x55, 0x55, 0x55), LV_PART_MAIN); 
   lv_obj_add_style(btn_config, &style_decoration_base, 0); 
   lv_obj_align(btn_config, LV_ALIGN_BOTTOM_RIGHT, -10, -10);
   lv_obj_add_event_cb(btn_config, callback_cambio_pantalla, LV_EVENT_CLICKED, &destino_config);

   lv_obj_t * label_config = lv_label_create(btn_config);
   lv_label_set_text(label_config, LV_SYMBOL_SETTINGS); 

   lv_obj_set_style_text_color(label_config, lv_color_make(0xFF, 0xEB, 0x3B), LV_PART_MAIN); 

   lv_obj_center(label_config);
}

void UI_ShowPantallaAlarma(void) {
   lv_obj_t * scr = lv_disp_get_scr_act(NULL);
    static keypad_config_t config_data_armar;
    static keypad_config_t config_data_desarmar;
    static keypad_config_t config_data_cambiar_pin;
   
   alarma_estado_t estado_alarma = get_alarm_state();
   
   char debug_buffer[64];
    sprintf(debug_buffer, "UI Debug: Estado Alarma = %d\r\n", (int)estado_alarma);
    uartWriteString(UART_USB, debug_buffer);
    
    // 1. DEFINICIï¿½N DE ESTILOS Y FONDO           r     v     a    +alto +claro
    lv_obj_set_style_bg_color(scr, lv_color_make(0x18, 0x18, 0x5A), LV_PART_MAIN); 
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, LV_PART_MAIN);
    
    // --- Contenedor para botones de Acciï¿½n (Alineado a la Izquierda) ---
    lv_obj_t * btn_container = lv_obj_create(scr);
    lv_obj_set_size(btn_container, 130, 250); 
    lv_obj_set_style_border_width(btn_container, 0, 0); 
    lv_obj_set_style_bg_opa(btn_container, LV_OPA_TRANSP, 0);
    lv_obj_align(btn_container, LV_ALIGN_TOP_LEFT, 5, 50); 

    // 1. ARMAR (Botï¿½n de color Verde)
    lv_obj_t * btn_armar = lv_btn_create(btn_container);
    lv_obj_set_size(btn_armar, 120, 50); 
    
    // Aplicamos el nuevo estilo de gradiente (que ya incluye sombra y borde)
    lv_obj_add_style(btn_armar, &style_gradient_armar, 0); // Aplicamos el gradiente
    
    lv_obj_align(btn_armar, LV_ALIGN_TOP_LEFT, 0, 10); 
    
   
     config_data_armar.action = KEYPAD_ACTION_ARM_ALARM;
     config_data_armar.is_password = true; // El pin es una contraseña
     config_data_armar.min_length = 4;
     config_data_armar.max_length = 4;
     config_data_armar.return_screen = PANTALLA_PRINCIPAL; // Vuelve a esta pantalla
     
     if (estado_alarma == ALM_DESARMADO) {
        // ACTIVO: Añadir el callback normal
     lv_obj_add_event_cb(btn_armar, callback_transicion_armar, LV_EVENT_CLICKED, &config_data_armar);
    } else {
        lv_obj_add_flag(btn_armar, LV_OBJ_FLAG_CLICKABLE); // Deshabilitar click
        // Cambiar el color de fondo para indicar que está inactivo-> le mando gris oscuro
        lv_obj_set_style_bg_color(btn_armar, lv_color_make(0x50, 0x50, 0x50), LV_PART_MAIN);
    }
     
    
    
    lv_obj_set_style_border_width(btn_armar, 2, LV_PART_MAIN);     // Establece el grosor del borde
    lv_obj_set_style_border_color(btn_armar, lv_color_white(), LV_PART_MAIN); // Establece el color del borde (Blanco)    
    
    lv_obj_t * label_armar = lv_label_create(btn_armar);
    lv_label_set_text(label_armar,"ARMAR"); 
    lv_obj_add_style(label_armar, &style_label_text, 0); 
    lv_obj_set_style_text_color(btn_armar, lv_color_white(), LV_PART_MAIN);
    lv_obj_center(label_armar);


    // 2. DESARMAR (Botï¿½n de color Rojo)
    lv_obj_t * btn_desarmar = lv_btn_create(btn_container);
    lv_obj_set_size(btn_desarmar, 120, 50); 
    
    // Aplicamos el nuevo estilo de gradiente (que ya incluye sombra y borde)
    lv_obj_add_style(btn_desarmar, &style_gradient_desarmar, 0); // Aplicamos el gradiente
    
    lv_obj_align_to(btn_desarmar, btn_armar, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 30); 
   
     config_data_desarmar.action = KEYPAD_ACTION_ARM_ALARM; // Se usará la misma lógica de PIN y luego se decidirá si es armar o desarmar.
     config_data_desarmar.is_password = true;
     config_data_desarmar.min_length = 4;
     config_data_desarmar.max_length = 4;
     config_data_desarmar.return_screen = PANTALLA_PRINCIPAL;
     
     if (estado_alarma == ALM_ARMANDO || estado_alarma == ALM_ARMADO || estado_alarma == ALM_IDENTIFICACION || estado_alarma == ALM_ACTIVADO) {
         lv_obj_add_event_cb(btn_desarmar, callback_transicion_desarmar, LV_EVENT_CLICKED, &config_data_desarmar);
    
      } else {
          // INACTIVO (El botón NO debe ser clickeable)
          lv_obj_add_flag(btn_desarmar, LV_OBJ_FLAG_CLICKABLE); 
          // 3. Cambiar el color para indicar que está inactivo (e.g., gris oscuro)
          lv_obj_set_style_bg_color(btn_desarmar, lv_color_make(0x50, 0x50, 0x50), LV_PART_MAIN);
      }
     
    lv_obj_set_style_border_width(btn_desarmar, 2, LV_PART_MAIN);     // Establece el grosor del borde
    lv_obj_set_style_border_color(btn_desarmar, lv_color_white(), LV_PART_MAIN); // Establece el color del borde (Blanco)    
    
    lv_obj_t * label_desarmar = lv_label_create(btn_desarmar);
    lv_label_set_text(label_desarmar,"DESARMAR"); 
    lv_obj_add_style(label_desarmar, &style_label_text, 0); 
    lv_obj_set_style_text_color(btn_desarmar, lv_color_white(), LV_PART_MAIN);
    lv_obj_center(label_desarmar);
    

    // 3. CAMBIAR PIN (NUEVO BOTï¿½N)
  
    lv_obj_t * btn_pin = lv_btn_create(btn_container);
    lv_obj_set_size(btn_pin, 120, 50); 
    
    // Aplicamos el nuevo estilo de gradiente (que ya incluye sombra y borde)
    lv_obj_add_style(btn_pin, &style_gradient_cambiar_pin, 0); // Aplicamos el gradiente
    
    lv_obj_align_to(btn_pin, btn_desarmar, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 30);
    
     config_data_cambiar_pin.action = KEYPAD_ACTION_SET_NEW_PIN; // Se usará la misma lógica de PIN y luego se decidirá si es armar o desarmar.
     config_data_cambiar_pin.is_password = true;
     config_data_cambiar_pin.min_length = 4;
     config_data_cambiar_pin.max_length = 4;
     config_data_cambiar_pin.return_screen = PANTALLA_PRINCIPAL;
     
     // ¡USAMOS EL NUEVO CALLBACK DE TRANSICIÓN!
     lv_obj_add_event_cb(btn_pin, callback_transicion_cambiar_pin, LV_EVENT_CLICKED, &config_data_cambiar_pin);
    
    
    lv_obj_set_style_border_width(btn_pin, 2, LV_PART_MAIN);     // Establece el grosor del borde
    lv_obj_set_style_border_color(btn_pin, lv_color_white(), LV_PART_MAIN); // Establece el color del borde (Blanco)    
    
    lv_obj_t * label_cambiar_pin = lv_label_create(btn_pin);
    lv_label_set_text(label_cambiar_pin,"CAMBIAR PIN"); 
    lv_obj_add_style(label_cambiar_pin, &style_label_text, 0); 
    lv_obj_set_style_text_color(btn_pin, lv_color_white(), LV_PART_MAIN);
    lv_obj_center(label_cambiar_pin);
    
    // 4. Botï¿½n CONFIGURACIï¿½N (Tuerca)
   static pantalla_estado_t destino_config = PANTALLA_CONFIG_ALARMA; 
   lv_obj_t * btn_config = lv_btn_create(scr);
   lv_obj_set_size(btn_config, 50, 50); 


   lv_obj_set_style_bg_color(btn_config, lv_color_make(0x55, 0x55, 0x55), LV_PART_MAIN); 
   lv_obj_add_style(btn_config, &style_decoration_base, 0); 
   lv_obj_align(btn_config, LV_ALIGN_BOTTOM_RIGHT, -10, -10);
   lv_obj_add_event_cb(btn_config, callback_cambio_pantalla, LV_EVENT_CLICKED, &destino_config);

   lv_obj_t * label_config = lv_label_create(btn_config);
   lv_label_set_text(label_config, LV_SYMBOL_SETTINGS); 

   lv_obj_set_style_text_color(label_config, lv_color_make(0xFF, 0xEB, 0x3B), LV_PART_MAIN); 

   lv_obj_center(label_config);
    
    // Botï¿½n VOLVER (Flecha hacia atrï¿½s)
    static pantalla_estado_t destino_principal = PANTALLA_PRINCIPAL;
    lv_obj_t * btn_volver = lv_btn_create(scr);
    lv_obj_set_size(btn_volver, 40, 40);
    
    lv_obj_set_style_bg_color(btn_volver, lv_color_make(0x55, 0x55, 0x55), LV_PART_MAIN); 
    lv_obj_add_style(btn_volver, &style_decoration_base, 0);
    lv_obj_align(btn_volver, LV_ALIGN_TOP_LEFT, 3, 3);
    lv_obj_add_event_cb(btn_volver, callback_cambio_pantalla, LV_EVENT_CLICKED, &destino_principal);
    
    lv_obj_t * label_volver = lv_label_create(btn_volver);
    lv_label_set_text(label_volver, LV_SYMBOL_HOME);
    lv_obj_center(label_volver);
    
    lv_obj_set_style_text_color(label_volver, lv_color_make(0xFF, 0xEB, 0x3B), LV_PART_MAIN); 


    // 2. PANEL DE DATOS EN LA DERECHA (Hora/Fecha Dinï¿½mica)
    lv_obj_t * panel_datos = lv_obj_create(scr);
    lv_obj_set_size(panel_datos, 100, 210); 
    lv_obj_align(panel_datos, LV_ALIGN_TOP_RIGHT, -10, 35);

    lv_obj_add_style(panel_datos, &style_decoration_base, 0); 

    lv_obj_set_style_border_width(panel_datos, 3, LV_PART_MAIN); 
    lv_obj_set_style_border_color(panel_datos, lv_color_make(0x00, 0x00, 0xA0), LV_PART_MAIN); 
                                                         
    lv_obj_set_style_bg_color(panel_datos, lv_color_make(0x80, 0x80, 0x80), LV_PART_MAIN); 

    lv_obj_set_style_bg_opa(panel_datos, LV_OPA_COVER, LV_PART_MAIN);
    
    
    // HORA
    label_time_panel = lv_label_create(panel_datos);
    lv_label_set_text(label_time_panel, "HH:MM:SS");
    lv_obj_set_style_text_font(label_time_panel, &lv_font_montserrat_14, LV_PART_MAIN); 
    lv_obj_set_style_text_color(label_time_panel, lv_color_make(0x00, 0x00, 0xA0), LV_PART_MAIN); // Azul pï¿½lido
    lv_obj_align(label_time_panel, LV_ALIGN_TOP_MID, 0, 10);

    // FECHA Y Dï¿½A
    label_date_panel = lv_label_create(panel_datos);
    lv_label_set_text(label_date_panel, "DD/MM");
    lv_obj_set_style_text_font(label_date_panel, &lv_font_montserrat_14, LV_PART_MAIN); 
    lv_obj_set_style_text_color(label_date_panel, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(label_date_panel, LV_ALIGN_TOP_MID, 0, 30);
    
    label_day_panel = lv_label_create(panel_datos); 
    lv_label_set_text(label_day_panel, "JUEVES");
    lv_obj_set_style_text_font(label_day_panel, &lv_font_montserrat_14, LV_PART_MAIN); 
    lv_obj_set_style_text_color(label_day_panel, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(label_day_panel, LV_ALIGN_TOP_MID, 0, 50); 
    
    // ====================================================
   // NUEVO: ESTADO DE ALARMA (Indicador Visual)
   // ====================================================

   // Creamos un botï¿½n no clickeable (el botï¿½n es un contenedor fï¿½cil de colorear)
   label_alarm_status_main_panel = lv_btn_create(panel_datos); 
   lv_obj_set_size(label_alarm_status_main_panel, LV_PCT(80), 40);
   lv_obj_add_style(label_alarm_status_main_panel, &style_decoration_base, 0); 
   lv_obj_align(label_alarm_status_main_panel, LV_ALIGN_TOP_MID, 0, 80);

   // IMPORTANTE: Asegurarse de que no se pueda interactuar
   lv_obj_clear_flag(label_alarm_status_main_panel, LV_OBJ_FLAG_CLICKABLE); 
   lv_obj_set_style_pad_all(label_alarm_status_main_panel, 0, 0);

   // Etiqueta interna (mostrarï¿½ el texto)
   lv_obj_t * status_label = lv_label_create(label_alarm_status_main_panel);
   lv_label_set_text(status_label, "Esperando"); // Texto inicial
   lv_obj_set_style_text_color(status_label, lv_color_white(), LV_PART_MAIN);
   lv_obj_center(status_label);

   // Aplicamos un color inicial (se actualiza inmediatamente despuï¿½s en UI_UpdateAlarmStatus)
   lv_obj_set_style_bg_color(label_alarm_status_main_panel, lv_color_make(0x00, 0xAA, 0x00), LV_PART_MAIN);
}



void UI_ShowPantallaLuces(void) {
    lv_obj_t * scr = lv_disp_get_scr_act(NULL);
   
   static foco_data_t foco1_data = { .foco_id = 0 }; 
   static foco_data_t foco2_data = { .foco_id = 1 }; 

   // NUEVAS ESTRUCTURAS DE CONFIGURACIÓN DE BRILLO (DEBEN SER ESTÁTICAS PARA SOBREVIVIR)
   typedef struct { uint8_t foco_id; uint8_t brillo; } brillo_config_t;

   static brillo_config_t foco1_brillo_25 = {.foco_id = 0, .brillo = 25};
   static brillo_config_t foco1_brillo_50 = {.foco_id = 0, .brillo = 50};
   static brillo_config_t foco1_brillo_75 = {.foco_id = 0, .brillo = 75};

   static brillo_config_t foco2_brillo_25 = {.foco_id = 1, .brillo = 25};
   static brillo_config_t foco2_brillo_50 = {.foco_id = 1, .brillo = 50};
   static brillo_config_t foco2_brillo_75 = {.foco_id = 1, .brillo = 75};

    // =======================================================
    // 0. DECLARACIONES Y ESTILOS LOCALES ESTï¿½TICOS (CRï¿½TICO)
    // =======================================================
    
    // Estilos Estï¿½ticos Locales
    static lv_style_t style_decoration_base;
    static lv_style_t style_label_white; 
    static lv_style_t style_foco_cont;

    // Punteros de Navegaciï¿½n Estï¿½ticos Locales
    static pantalla_estado_t destino_principal_data = PANTALLA_PRINCIPAL;
    static pantalla_estado_t destino_config_luces_data = PANTALLA_CONFIG_LUCES;
    
    // Inicializaciï¿½n de estilos (DEBE OCURRIR AQUï¿½ PARA GARANTIZAR QUE EXISTAN)
    lv_style_init(&style_decoration_base);
    lv_style_set_radius(&style_decoration_base, 10);
    lv_style_set_shadow_width(&style_decoration_base, 10);
    lv_style_set_shadow_opa(&style_decoration_base, LV_OPA_40);
    
    lv_style_init(&style_label_white);
    lv_style_set_text_font(&style_label_white, &lv_font_montserrat_14);
    lv_style_set_text_color(&style_label_white, lv_color_white());
    
    lv_style_init(&style_foco_cont);
    lv_style_set_bg_color(&style_foco_cont, (lv_color_t)LV_COLOR_MAKE(0x2A, 0x2A, 0x40)); 
    lv_style_set_bg_opa(&style_foco_cont, LV_OPA_COVER); 
    lv_style_set_pad_all(&style_foco_cont, 10);
    lv_style_set_border_width(&style_foco_cont, 2);
    lv_style_set_border_color(&style_foco_cont, (lv_color_t)LV_COLOR_MAKE(0x00, 0xCC, 0xFF)); 
    lv_style_set_radius(&style_foco_cont, 10);

    // --- 0. FONDO ---
    lv_obj_set_style_bg_color(scr, (lv_color_t)LV_COLOR_MAKE(0x18, 0x18, 0x2A), LV_PART_MAIN); 
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, LV_PART_MAIN);

    // --- ELEMENTOS GENERALES DE LA PANTALLA ---

    // 1. Tï¿½TULO "CONTROL DE ILUMINACIï¿½N" 
    lv_obj_t * label_title = lv_label_create(scr);
    lv_label_set_text(label_title, "CONTROL DE LUCES"); 
    
    lv_obj_add_style(label_title, &style_label_white, 0); 
    lv_obj_set_style_text_font(label_title, &lv_font_montserrat_14, 0); 
    lv_obj_align(label_title, LV_ALIGN_TOP_MID, 0, 10);
    
    // 2. Botï¿½n VOLVER (Home)
    lv_obj_t * btn_volver = lv_btn_create(scr);
    lv_obj_set_size(btn_volver, 40, 40);
    lv_obj_set_style_bg_color(btn_volver, (lv_color_t)LV_COLOR_MAKE(0x55, 0x55, 0x55), LV_PART_MAIN);
    lv_obj_add_style(btn_volver, &style_decoration_base, 0); 
    lv_obj_align(btn_volver, LV_ALIGN_TOP_LEFT, 5, 5);
    lv_obj_add_event_cb(btn_volver, callback_cambio_pantalla, LV_EVENT_CLICKED, &destino_principal_data);
    
    lv_obj_t * label_volver = lv_label_create(btn_volver);
    lv_label_set_text(label_volver, LV_SYMBOL_HOME);
    lv_obj_set_style_text_color(label_volver, (lv_color_t)LV_COLOR_MAKE(0xFF, 0xEB, 0x3B), LV_PART_MAIN);
    lv_obj_center(label_volver);

    // --- CONTENEDOR PRINCIPAL DE FOCOS (FLEX ROW) ---
    lv_obj_t * container_focos = lv_obj_create(scr);
    // CRï¿½TICO: Usamos el 95% del ancho de la pantalla para dejar mï¿½rgenes laterales
    lv_obj_set_size(container_focos, LV_PCT(95), 230); 
    lv_obj_set_style_bg_opa(container_focos, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(container_focos, 0, 0);
    lv_obj_set_layout(container_focos, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(container_focos, LV_FLEX_FLOW_ROW);
    // Usamos SPACE_BETWEEN para distribuir los focos al mï¿½ximo
    lv_obj_set_flex_align(container_focos, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(container_focos, 5, 0); // Reducimos el padding de columna
    lv_obj_align(container_focos, LV_ALIGN_CENTER, 0, 30); // Centramos el contenedor
    
    // =======================================================
    // 3. FOCO 1 CARD
    // =======================================================
    lv_obj_t * panel_foco1 = lv_obj_create(container_focos);
    // CRï¿½TICO: Reducimos el ancho de la tarjeta para que quepa
    lv_obj_set_size(panel_foco1, 100, 190); 
    lv_obj_add_style(panel_foco1, &style_foco_cont, 0); 
    lv_obj_add_style(panel_foco1, &style_decoration_base, 0); 
    lv_obj_set_layout(panel_foco1, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(panel_foco1, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(panel_foco1, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER); 
    lv_obj_set_style_pad_all(panel_foco1, 5, 0);
    
    // Tï¿½tulo Foco 1 
    lv_obj_t * label_name1 = lv_label_create(panel_foco1);
    lv_label_set_text_fmt(label_name1, "%s Foco 1", LV_SYMBOL_BELL); 
    lv_obj_add_style(label_name1, &style_label_white, 0);
    
    // Toggle ON/OFF Foco 1
    lv_obj_t * btn_on_off1 = lv_btn_create(panel_foco1);
    // Reducimos ancho interno
    lv_obj_set_size(btn_on_off1, 90, 35);
    lv_obj_add_flag(btn_on_off1, LV_OBJ_FLAG_CHECKABLE); 
    lv_obj_add_style(btn_on_off1, &style_decoration_base, 0);
    lv_obj_set_style_bg_color(btn_on_off1, (lv_color_t)LV_COLOR_MAKE(0xCC, 0x00, 0x00), LV_PART_MAIN); 
    lv_obj_set_style_bg_color(btn_on_off1, (lv_color_t)LV_COLOR_MAKE(0x00, 0xAA, 0x00), LV_STATE_CHECKED); 
    lv_obj_set_style_text_color(btn_on_off1, lv_color_white(), LV_PART_MAIN);
    lv_obj_add_event_cb(btn_on_off1, callback_foco_on_off, LV_EVENT_VALUE_CHANGED, &foco1_data); 
    
    lv_label_set_text(lv_label_create(btn_on_off1), "ON / OFF");
    lv_obj_center(lv_obj_get_child(btn_on_off1, 0));
    
    // Etiqueta Brillo Foco 1
    lv_obj_t * label_brillo1 = lv_label_create(panel_foco1);
    lv_label_set_text(label_brillo1, "Brillo:");
    lv_obj_add_style(label_brillo1, &style_label_white, 0);
    
    // --- CONTENEDOR DE BOTONES DE BRILLO 1 ---
    lv_obj_t * btn_brillo_cont1 = lv_obj_create(panel_foco1);
    lv_obj_set_size(btn_brillo_cont1, LV_PCT(100), 30);
    lv_obj_set_style_bg_opa(btn_brillo_cont1, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(btn_brillo_cont1, 0, 0);
    lv_obj_set_layout(btn_brillo_cont1, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(btn_brillo_cont1, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn_brillo_cont1, LV_FLEX_ALIGN_SPACE_AROUND, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(btn_brillo_cont1, 0, 0);

   // GRADIENTE VERTICAL PARA BOTONES
    static lv_style_t style_bot;
    lv_style_init(&style_bot);

    // Colores del gradiente: Rojo oscuro a Rojo vivo (para el botï¿½n ALARMA)
    static const lv_color_t grad_col_bot[2] = {
        LV_COLOR_MAKE(0x50, 0x00, 0x00), // Verde MUY Oscuro (Base/Abajo)  
        LV_COLOR_MAKE(0xFF, 0x33, 0x33)  // Verde Claro (Resaltado/Arriba) 
    };
    
    // 1. Aplicamos las propiedades de decoraciï¿½n base
    lv_style_set_radius(&style_bot, 10); 
    lv_style_set_shadow_width(&style_bot, 10);
    lv_style_set_shadow_opa(&style_bot, LV_OPA_40);
    
    lv_style_set_bg_color(&style_bot, grad_col_bot[1]);        // Color superior (Base si falla gradiente)
    lv_style_set_bg_grad_color(&style_bot, grad_col_bot[0]);   // Color inferior
    lv_style_set_bg_grad_dir(&style_bot, LV_GRAD_DIR_VER);           // Direcciï¿½n vertical
    lv_style_set_bg_opa(&style_bot, LV_OPA_COVER);                   // Opacidad completa
    
    // 3. Aplicamos las propiedades del borde (SIN el parï¿½metro 'part' en style_set_*)
    lv_style_set_border_width(&style_bot, 2);
    lv_style_set_border_color(&style_bot, lv_color_white());
    
    // Sub-botones de brillo (25%, 50%, 75%)
    struct { int brillo; brillo_config_t * config; } foco1_brillo_map[] = {
    {25, &foco1_brillo_25},
    {50, &foco1_brillo_50},
    {75, &foco1_brillo_75}
};

   for (int i = 0; i < 3; i++) {
       lv_obj_t * btn = lv_btn_create(btn_brillo_cont1);
       lv_obj_set_size(btn, 28, 28);
       lv_obj_add_style(btn, &style_bot, 0); 
       lv_obj_add_style(btn, &style_decoration_base, 0);

       lv_obj_t * label = lv_label_create(btn);
       lv_label_set_text_fmt(label, "%d", foco1_brillo_map[i].brillo);
       lv_obj_center(label);
       
       // **ASIGNAR EL NUEVO CALLBACK Y CONFIG**
       lv_obj_add_event_cb(btn, callback_foco_brillo_fijo, LV_EVENT_CLICKED, foco1_brillo_map[i].config);
   }
    
    // =======================================================
    // 4. FOCO 2 CARD
    // =======================================================
    lv_obj_t * panel_foco2 = lv_obj_create(container_focos);
    // CRï¿½TICO: Reducimos el ancho de la tarjeta
    lv_obj_set_size(panel_foco2, 100, 190);
    lv_obj_add_style(panel_foco2, &style_foco_cont, 0); 
    lv_obj_add_style(panel_foco2, &style_decoration_base, 0); 
    lv_obj_set_layout(panel_foco2, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(panel_foco2, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(panel_foco2, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(panel_foco2, 5, 0);
    
    // Tï¿½tulo Foco 2
    lv_obj_t * label_name2 = lv_label_create(panel_foco2);
    lv_label_set_text_fmt(label_name2, "%s Foco 2", LV_SYMBOL_BELL);
    lv_obj_add_style(label_name2, &style_label_white, 0);
    
    // Toggle ON/OFF Foco 2
    lv_obj_t * btn_on_off2 = lv_btn_create(panel_foco2);
    // Reducimos ancho interno
    lv_obj_set_size(btn_on_off2, 90, 35);
    lv_obj_add_flag(btn_on_off2, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_add_style(btn_on_off2, &style_decoration_base, 0);
    lv_obj_set_style_bg_color(btn_on_off2, (lv_color_t)LV_COLOR_MAKE(0xCC, 0x00, 0x00), LV_PART_MAIN); 
    lv_obj_set_style_bg_color(btn_on_off2, (lv_color_t)LV_COLOR_MAKE(0x00, 0xAA, 0x00), LV_STATE_CHECKED); 
    lv_obj_set_style_text_color(btn_on_off2, lv_color_white(), LV_PART_MAIN);
    lv_obj_add_event_cb(btn_on_off2, callback_foco_on_off, LV_EVENT_VALUE_CHANGED, &foco2_data);
    
    lv_label_set_text(lv_label_create(btn_on_off2), "ON / OFF");
    lv_obj_center(lv_obj_get_child(btn_on_off2, 0));
    
    // Etiqueta Brillo Foco 2
    lv_obj_t * label_brillo2 = lv_label_create(panel_foco2);
    lv_label_set_text(label_brillo2, "Brillo");
    lv_obj_add_style(label_brillo2, &style_label_white, 0);
    
    lv_obj_t * btn_brillo_cont2 = lv_obj_create(panel_foco2);
lv_obj_set_size(btn_brillo_cont2, LV_PCT(100), 30);
lv_obj_set_style_bg_opa(btn_brillo_cont2, LV_OPA_TRANSP, 0);
lv_obj_set_style_border_width(btn_brillo_cont2, 0, 0);
lv_obj_set_layout(btn_brillo_cont2, LV_LAYOUT_FLEX);
lv_obj_set_flex_flow(btn_brillo_cont2, LV_FLEX_FLOW_ROW);
lv_obj_set_flex_align(btn_brillo_cont2, LV_FLEX_ALIGN_SPACE_AROUND, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
lv_obj_set_style_pad_all(btn_brillo_cont2, 0, 0);

// Mapa de brillo para Foco 2
struct { int brillo; brillo_config_t * config; } foco2_brillo_map[] = {
    {25, &foco2_brillo_25},
    {50, &foco2_brillo_50},
    {75, &foco2_brillo_75}
};

for (int i = 0; i < 3; i++) {
    lv_obj_t * btn = lv_btn_create(btn_brillo_cont2);
    lv_obj_set_size(btn, 28, 28);
    lv_obj_add_style(btn, &style_bot, 0); 
    lv_obj_add_style(btn, &style_decoration_base, 0);

    lv_obj_t * label = lv_label_create(btn);
    lv_label_set_text_fmt(label, "%d", foco2_brillo_map[i].brillo);
    lv_obj_center(label);
    
    // **ASIGNAR EL NUEVO CALLBACK Y CONFIG**
    lv_obj_add_event_cb(btn, callback_foco_brillo_fijo, LV_EVENT_CLICKED, foco2_brillo_map[i].config);
}

    // 5. Botï¿½n CONFIGURACIï¿½N (Tuerca) - Abajo a la derecha
    lv_obj_t * btn_config = lv_btn_create(scr);
    lv_obj_set_size(btn_config, 50, 50);
    lv_obj_set_style_bg_color(btn_config, (lv_color_t)LV_COLOR_MAKE(0x55, 0x55, 0x55), LV_PART_MAIN);
    lv_obj_add_style(btn_config, &style_decoration_base, 0); 
    lv_obj_align(btn_config, LV_ALIGN_BOTTOM_RIGHT, -10, -10);
    lv_obj_add_event_cb(btn_config, callback_cambio_pantalla, LV_EVENT_CLICKED, &destino_config_luces_data);

    lv_obj_t * label_config = lv_label_create(btn_config);
    lv_label_set_text(label_config, LV_SYMBOL_SETTINGS);
    lv_obj_set_style_text_color(label_config, (lv_color_t)LV_COLOR_MAKE(0xFF, 0xEB, 0x3B), LV_PART_MAIN);
    lv_obj_center(label_config);
}


void UI_ShowPantallaTempHum(void) {
    lv_obj_t * scr = lv_disp_get_scr_act(NULL);

    // =======================================================
    // 0. DECLARACIONES Y ESTILOS LOCALES ESTï¿½TICOS (AUTOCONTENIDOS)
    // =======================================================
    
    // 1. DEFINICIï¿½N DE ESTILOS Y FONDO           r     v     a    +alto +claro
    lv_obj_set_style_bg_color(scr, lv_color_make(0x18, 0x18, 0x5A), LV_PART_MAIN); 
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, LV_PART_MAIN);
    
    // Estilo Base de Decoraciï¿½n (Sombra y Radio)
    lv_style_t style_decoration_base;
    lv_style_init(&style_decoration_base);
    lv_style_set_radius(&style_decoration_base, 10); 
    lv_style_set_shadow_width(&style_decoration_base, 10); 
    lv_style_set_shadow_opa(&style_decoration_base, LV_OPA_40); 
    
    // Estilo Base de Fuente (Usamos montserrat_14 y texto blanco)
    lv_style_t style_label_text;
    lv_style_init(&style_label_text);
    lv_style_set_text_font(&style_label_text, &lv_font_montserrat_14); 
    lv_style_set_text_color(&style_label_text, lv_color_white()); 
   
   // 1. Tï¿½TULO "TEMP/HUM" 
   
   // Estilo Base de Fuente (Todo Texto Blanco/Claro)
    lv_style_t style_label_white;
    lv_style_init(&style_label_white);
    lv_style_set_text_font(&style_label_white, &lv_font_montserrat_14);
    lv_style_set_text_color(&style_label_white, lv_color_white());
    
    lv_obj_t * label_title = lv_label_create(scr);
    lv_label_set_text(label_title, "CONTROL CALOVENTOR");
    
    lv_obj_add_style(label_title, &style_label_white, 0);
    lv_obj_set_style_text_font(label_title, &lv_font_montserrat_14, 0); 
    lv_obj_set_style_text_color(label_title, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(label_title, LV_ALIGN_TOP_MID, 0, 10);


    // GRADIENTE VERTICAL PARA ARMAR
    static lv_style_t style_gradient_calor;
    lv_style_init(&style_gradient_calor);

    // Colores del gradiente: Rojo oscuro a Rojo vivo (para el botï¿½n ARMAR)
    static const lv_color_t grad_colors_calor[2] = {
        LV_COLOR_MAKE(0x00, 0x50, 0x00), // Rojo MUY Oscuro (Base/Abajo)
        LV_COLOR_MAKE(0x33, 0xFF, 0x33)  // Rojo Claro (Resaltado/Arriba)
    };
    
    // 1. Aplicamos las propiedades de decoraciï¿½n base
    lv_style_set_radius(&style_gradient_calor, 10); 
    lv_style_set_shadow_width(&style_gradient_calor, 10);
    lv_style_set_shadow_opa(&style_gradient_calor, LV_OPA_40);
    
    lv_style_set_bg_color(&style_gradient_calor, grad_colors_calor[1]);        // Color superior (Base si falla gradiente)
    lv_style_set_bg_grad_color(&style_gradient_calor, grad_colors_calor[0]);   // Color inferior
    lv_style_set_bg_grad_dir(&style_gradient_calor, LV_GRAD_DIR_VER);           // Direcciï¿½n vertical
    lv_style_set_bg_opa(&style_gradient_calor, LV_OPA_COVER);                   // Opacidad completa
    
    // 3. Aplicamos las propiedades del borde (SIN el parï¿½metro 'part' en style_set_*)
    lv_style_set_border_width(&style_gradient_calor, 2);
    lv_style_set_border_color(&style_gradient_calor, lv_color_white());
    
    // GRADIENTE VERTICAL PARA DESARMAR
    static lv_style_t style_gradient_frio;
    lv_style_init(&style_gradient_frio);

    // Colores del gradiente: Rojo oscuro a Rojo vivo (para el botï¿½n ALARMA)
    static const lv_color_t grad_colors_frio[2] = {
        LV_COLOR_MAKE(0x50, 0x00, 0x00), // Verde MUY Oscuro (Base/Abajo)  
        LV_COLOR_MAKE(0xFF, 0x33, 0x33)  // Verde Claro (Resaltado/Arriba) 
    };
    
    // 1. Aplicamos las propiedades de decoraciï¿½n base
    lv_style_set_radius(&style_gradient_frio, 10); 
    lv_style_set_shadow_width(&style_gradient_frio, 10);
    lv_style_set_shadow_opa(&style_gradient_frio, LV_OPA_40);
    
    lv_style_set_bg_color(&style_gradient_frio, grad_colors_frio[1]);        // Color superior (Base si falla gradiente)
    lv_style_set_bg_grad_color(&style_gradient_frio, grad_colors_frio[0]);   // Color inferior
    lv_style_set_bg_grad_dir(&style_gradient_frio, LV_GRAD_DIR_VER);           // Direcciï¿½n vertical
    lv_style_set_bg_opa(&style_gradient_frio, LV_OPA_COVER);                   // Opacidad completa
    
    // 3. Aplicamos las propiedades del borde (SIN el parï¿½metro 'part' en style_set_*)
    lv_style_set_border_width(&style_gradient_frio, 2);
    lv_style_set_border_color(&style_gradient_frio, lv_color_white());
    
    // GRADIENTE VERTICAL PARA CAMBIAR_PIN
    static lv_style_t style_gradient_cambiar_pin;
    lv_style_init(&style_gradient_cambiar_pin);

    
    // --- Contenedor para botones de Acciï¿½n (Alineado a la Izquierda) ---
    lv_obj_t * btn_container = lv_obj_create(scr);
    lv_obj_set_size(btn_container, 130, 250); 
    lv_obj_set_style_border_width(btn_container, 0, 0); 
    lv_obj_set_style_bg_opa(btn_container, LV_OPA_TRANSP, 0);
    lv_obj_align(btn_container, LV_ALIGN_TOP_LEFT, 5, 50); 
   
    // Botones de ACCION
    static int accion_armar = 1;
    static int accion_desarmar = 2;

    // 1. Calor (Botï¿½n de color Verde)
    lv_obj_t * btn_calor = lv_btn_create(btn_container);
    lv_obj_set_size(btn_calor, 100, 75); 
    
    // Aplicamos el nuevo estilo de gradiente (que ya incluye sombra y borde)
    lv_obj_add_style(btn_calor, &style_gradient_calor, 0); // Aplicamos el gradiente
    
    lv_obj_align(btn_calor, LV_ALIGN_TOP_LEFT, 0, 10); 
    lv_obj_add_event_cb(btn_calor, callback_caloventor_toggle, LV_EVENT_CLICKED, &calo_calor_data);

    
    lv_obj_set_style_border_width(btn_calor, 2, LV_PART_MAIN);     // Establece el grosor del borde
    lv_obj_set_style_border_color(btn_calor, lv_color_white(), LV_PART_MAIN); // Establece el color del borde (Blanco)    
    
    lv_obj_t * label_armar = lv_label_create(btn_calor);
    lv_label_set_text(label_armar,"CALOR\nON/OFF"); 
    lv_obj_add_style(label_armar, &style_label_text, 0); 
    lv_obj_set_style_text_color(btn_calor, lv_color_white(), LV_PART_MAIN);
    lv_obj_center(label_armar);


    // 2. Frio (Botï¿½n de color Rojo)
    lv_obj_t * btn_frio = lv_btn_create(btn_container);
    lv_obj_set_size(btn_frio, 100, 75); 
    
    // Aplicamos el nuevo estilo de gradiente (que ya incluye sombra y borde)
    lv_obj_add_style(btn_frio, &style_gradient_frio, 0); // Aplicamos el gradiente
    
    lv_obj_align_to(btn_frio, btn_frio, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 30); 
    lv_obj_add_event_cb(btn_frio, callback_caloventor_toggle, LV_EVENT_CLICKED, &calo_frio_data);
    
    lv_obj_set_style_border_width(btn_frio, 2, LV_PART_MAIN);     // Establece el grosor del borde
    lv_obj_set_style_border_color(btn_frio, lv_color_white(), LV_PART_MAIN); // Establece el color del borde (Blanco)    
    
    lv_obj_t * label_desarmar = lv_label_create(btn_frio);
    lv_label_set_text(label_desarmar,"FRIO\nON/OFF"); 
    lv_obj_add_style(label_desarmar, &style_label_text, 0); 
    lv_obj_set_style_text_color(btn_frio, lv_color_white(), LV_PART_MAIN);
    lv_obj_center(label_desarmar);
    
    static pantalla_estado_t destino_principal = PANTALLA_PRINCIPAL;
    // Botï¿½n VOLVER (Home)
    lv_obj_t * btn_volver = lv_btn_create(scr);
    lv_obj_set_size(btn_volver, 40, 40);
    lv_obj_set_style_bg_color(btn_volver, (lv_color_t)LV_COLOR_MAKE(0x55, 0x55, 0x55), LV_PART_MAIN); // Aplica CAST
    lv_obj_add_style(btn_volver, &style_decoration_base, 0);
    lv_obj_align(btn_volver, LV_ALIGN_TOP_LEFT, 5, 5);
    lv_obj_add_event_cb(btn_volver, callback_cambio_pantalla, LV_EVENT_CLICKED, &destino_principal);
    
    lv_label_set_text(lv_label_create(btn_volver), LV_SYMBOL_HOME);
    lv_obj_center(lv_obj_get_child(btn_volver, 0));
    lv_obj_set_style_text_color(lv_obj_get_child(btn_volver, 0), (lv_color_t)LV_COLOR_MAKE(0xFF, 0xEB, 0x3B), LV_PART_MAIN); // Aplica CAST


    // 2. PANEL DE DATOS EN LA DERECHA (Hora/Fecha Dinï¿½mica)
    lv_obj_t * panel_datos = lv_obj_create(scr);
    lv_obj_set_size(panel_datos, 120, 210); 
    lv_obj_align(panel_datos, LV_ALIGN_TOP_RIGHT, -10, 35);

    lv_obj_add_style(panel_datos, &style_decoration_base, 0); 

    lv_obj_set_style_border_width(panel_datos, 3, LV_PART_MAIN); 
    lv_obj_set_style_border_color(panel_datos, lv_color_make(0x00, 0x00, 0xA0), LV_PART_MAIN); 
                                                         
    lv_obj_set_style_bg_color(panel_datos, lv_color_make(0x80, 0x80, 0x80), LV_PART_MAIN); 

    lv_obj_set_style_bg_opa(panel_datos, LV_OPA_COVER, LV_PART_MAIN);
    
    
    // HORA
    label_time_panel = lv_label_create(panel_datos);
    lv_label_set_text(label_time_panel, "HH:MM:SS");
    lv_obj_set_style_text_font(label_time_panel, &lv_font_montserrat_14, LV_PART_MAIN); 
    lv_obj_set_style_text_color(label_time_panel, lv_color_make(0x00, 0x00, 0xA0), LV_PART_MAIN); // Azul pï¿½lido
    lv_obj_align(label_time_panel, LV_ALIGN_TOP_MID, 0, 10);

    // FECHA Y Dï¿½A
    label_date_panel = lv_label_create(panel_datos);
    lv_label_set_text(label_date_panel, "DD/MM");
    lv_obj_set_style_text_font(label_date_panel, &lv_font_montserrat_14, LV_PART_MAIN); 
    lv_obj_set_style_text_color(label_date_panel, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(label_date_panel, LV_ALIGN_TOP_MID, 0, 30);
    
    label_day_panel = lv_label_create(panel_datos); 
    lv_label_set_text(label_day_panel, "JUEVES");
    lv_obj_set_style_text_font(label_day_panel, &lv_font_montserrat_14, LV_PART_MAIN); 
    lv_obj_align(label_day_panel, LV_ALIGN_TOP_MID, 0, 50); 
    
     // TEMPERATURA 
    label_temp_txt = lv_label_create(panel_datos);
    lv_label_set_text(label_temp_txt, "Temperatura: ");
    lv_obj_set_style_text_font(label_temp_txt, &lv_font_montserrat_14, LV_PART_MAIN); 
    lv_obj_set_style_text_color(label_temp_txt, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(label_temp_txt, LV_ALIGN_TOP_MID, 0, 80);
   
    label_temp_value = lv_label_create(panel_datos); // <--- ASIGNACIï¿½N CRï¿½TICA
    lv_label_set_text_fmt(label_temp_value, "%.1f ï¿½C", get_current_temperature()); // Lectura inicial
    lv_obj_align(label_temp_value, LV_ALIGN_TOP_MID, 0, 95);

    // HUMEDAD 
    label_hum_txt = lv_label_create(panel_datos);
    lv_label_set_text(label_hum_txt, "Humedad: ");
    lv_obj_set_style_text_font(label_hum_txt, &lv_font_montserrat_14, LV_PART_MAIN); 
    lv_obj_set_style_text_color(label_hum_txt, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(label_hum_txt, LV_ALIGN_TOP_MID, 0, 110);
   
    label_hum_value = lv_label_create(panel_datos); 
    lv_label_set_text_fmt(label_hum_value, "%.1f %%", get_current_humidity()); // Lectura inicial
    lv_obj_align(label_hum_value, LV_ALIGN_TOP_MID, 0, 125);

    
   static pantalla_estado_t destino_config_temp_hum_data = PANTALLA_CONFIG_TEMP_HUM; 

    // 4. Botï¿½n CONFIGURACIï¿½N (Tuerca)
    lv_obj_t * btn_config = lv_btn_create(scr);
    lv_obj_set_size(btn_config, 50, 50);
    lv_obj_set_style_bg_color(btn_config, (lv_color_t)LV_COLOR_MAKE(0x55, 0x55, 0x55), LV_PART_MAIN);
    lv_obj_add_style(btn_config, &style_decoration_base, 0);
    lv_obj_align(btn_config, LV_ALIGN_BOTTOM_RIGHT, -10, -10);
    lv_obj_add_event_cb(btn_config, callback_cambio_pantalla, LV_EVENT_CLICKED, &destino_config_temp_hum_data);

    lv_label_set_text(lv_label_create(btn_config), LV_SYMBOL_SETTINGS);
    lv_obj_center(lv_obj_get_child(btn_config, 0));
    lv_obj_set_style_text_color(lv_obj_get_child(btn_config, 0), (lv_color_t)LV_COLOR_MAKE(0xFF, 0xEB, 0x3B), LV_PART_MAIN);
    
    // Forzamos la primera actualizaciï¿½n para mostrar datos vï¿½lidos
    UI_UpdateTempHum();
}


void UI_ShowPantallaConfigAlarma(void) {
    lv_obj_t * scr = lv_disp_get_scr_act(NULL);
    
    // 1. DEFINICIï¿½N DE ESTILOS Y FONDO           r     v     a    +alto +claro
    lv_obj_set_style_bg_color(scr, lv_color_make(0x18, 0x18, 0x5A), LV_PART_MAIN); 
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, LV_PART_MAIN);
    
    // Estilo Base de Decoraciï¿½n (Sombra y Radio)
    lv_style_t style_decoration_base;
    lv_style_init(&style_decoration_base);
    lv_style_set_radius(&style_decoration_base, 10); 
    lv_style_set_shadow_width(&style_decoration_base, 10); 
    lv_style_set_shadow_opa(&style_decoration_base, LV_OPA_40); 
    
    // Estilo Base de Fuente (Usamos montserrat_14 y texto blanco)
    lv_style_t style_label_text;
    lv_style_init(&style_label_text);
    lv_style_set_text_font(&style_label_text, &lv_font_montserrat_14); 
    lv_style_set_text_color(&style_label_text, lv_color_white()); 
   
   // 1. TITULO 
   
   // Estilo Base de Fuente (Todo Texto Blanco/Claro)
    lv_style_t style_label_white;
    lv_style_init(&style_label_white);
    lv_style_set_text_font(&style_label_white, &lv_font_montserrat_14);
    lv_style_set_text_color(&style_label_white, lv_color_white());
    
    lv_obj_t * label_title = lv_label_create(scr);
    lv_label_set_text(label_title, "CONFIG DE ALARMA");
    
    lv_obj_add_style(label_title, &style_label_white, 0);
    lv_obj_set_style_text_font(label_title, &lv_font_montserrat_14, 0); 
    lv_obj_set_style_text_color(label_title, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(label_title, LV_ALIGN_TOP_MID, 0, 10);
   

    // GRADIENTE VERTICAL PARA ARMAR
    static lv_style_t style_gradient_ambos_sensores;
    lv_style_init(&style_gradient_ambos_sensores);

    // Colores del gradiente: Rojo oscuro a Rojo vivo (para el botï¿½n ARMAR)
    static const lv_color_t grad_colors_ambos_sensores[2] = {
        LV_COLOR_MAKE(0x00, 0x50, 0x00), // Rojo MUY Oscuro (Base/Abajo)
        LV_COLOR_MAKE(0x33, 0xFF, 0x33)  // Rojo Claro (Resaltado/Arriba)
    };
    
    // 1. Aplicamos las propiedades de decoraciï¿½n base
    lv_style_set_radius(&style_gradient_ambos_sensores, 10); 
    lv_style_set_shadow_width(&style_gradient_ambos_sensores, 10);
    lv_style_set_shadow_opa(&style_gradient_ambos_sensores, LV_OPA_40);
    
    lv_style_set_bg_color(&style_gradient_ambos_sensores, grad_colors_ambos_sensores[1]);        // Color superior (Base si falla gradiente)
    lv_style_set_bg_grad_color(&style_gradient_ambos_sensores, grad_colors_ambos_sensores[0]);   // Color inferior
    lv_style_set_bg_grad_dir(&style_gradient_ambos_sensores, LV_GRAD_DIR_VER);           // Direcciï¿½n vertical
    lv_style_set_bg_opa(&style_gradient_ambos_sensores, LV_OPA_COVER);                   // Opacidad completa
    
    // 3. Aplicamos las propiedades del borde (SIN el parï¿½metro 'part' en style_set_*)
    lv_style_set_border_width(&style_gradient_ambos_sensores, 2);
    lv_style_set_border_color(&style_gradient_ambos_sensores, lv_color_white());
    
    // GRADIENTE VERTICAL PARA DESARMAR
    static lv_style_t style_gradient_movimiento;
    lv_style_init(&style_gradient_movimiento);

    // Colores del gradiente: Rojo oscuro a Rojo vivo (para el botï¿½n ALARMA)
    static const lv_color_t grad_colors_movimiento[2] = {
        LV_COLOR_MAKE(0x50, 0x00, 0x00), // Verde MUY Oscuro (Base/Abajo)  
        LV_COLOR_MAKE(0xFF, 0x33, 0x33)  // Verde Claro (Resaltado/Arriba) 
    };
    
    // 1. Aplicamos las propiedades de decoraciï¿½n base
    lv_style_set_radius(&style_gradient_movimiento, 10); 
    lv_style_set_shadow_width(&style_gradient_movimiento, 10);
    lv_style_set_shadow_opa(&style_gradient_movimiento, LV_OPA_40);
    
    lv_style_set_bg_color(&style_gradient_movimiento, grad_colors_movimiento[1]);        // Color superior (Base si falla gradiente)
    lv_style_set_bg_grad_color(&style_gradient_movimiento, grad_colors_movimiento[0]);   // Color inferior
    lv_style_set_bg_grad_dir(&style_gradient_movimiento, LV_GRAD_DIR_VER);           // Direcciï¿½n vertical
    lv_style_set_bg_opa(&style_gradient_movimiento, LV_OPA_COVER);                   // Opacidad completa
    
    // 3. Aplicamos las propiedades del borde (SIN el parï¿½metro 'part' en style_set_*)
    lv_style_set_border_width(&style_gradient_movimiento, 2);
    lv_style_set_border_color(&style_gradient_movimiento, lv_color_white());
    
    // GRADIENTE VERTICAL PARA CAMBIAR_PIN
    static lv_style_t style_gradient_magnetico;
    lv_style_init(&style_gradient_magnetico);

    // Colores del gradiente: Rojo oscuro a Rojo vivo (para el botï¿½n ALARMA)
    static const lv_color_t grad_colors_magnetico[2] = {
        LV_COLOR_MAKE(0x10, 0x10, 0x10), // Gris MUY Oscuro (Base/Abajo)
        LV_COLOR_MAKE(0xA0, 0xA0, 0xA0)  // Gris Claro (Resaltado/Arriba)
    };
    
    // 1. Aplicamos las propiedades de decoraciï¿½n base
    lv_style_set_radius(&style_gradient_magnetico, 10); 
    lv_style_set_shadow_width(&style_gradient_magnetico, 10);
    lv_style_set_shadow_opa(&style_gradient_magnetico, LV_OPA_40);
    
    lv_style_set_bg_color(&style_gradient_magnetico, grad_colors_magnetico[1]);        // Color superior (Base si falla gradiente)
    lv_style_set_bg_grad_color(&style_gradient_magnetico, grad_colors_magnetico[0]);   // Color inferior
    lv_style_set_bg_grad_dir(&style_gradient_magnetico, LV_GRAD_DIR_VER);           // Direcciï¿½n vertical
    lv_style_set_bg_opa(&style_gradient_magnetico, LV_OPA_COVER);                   // Opacidad completa
    
    // 3. Aplicamos las propiedades del borde (SIN el parï¿½metro 'part' en style_set_*)
    lv_style_set_border_width(&style_gradient_magnetico, 2);
    lv_style_set_border_color(&style_gradient_magnetico, lv_color_white());
    
    // --- Contenedor para botones de Acciï¿½n (Alineado a la Izquierda) ---
    lv_obj_t * btn_container = lv_obj_create(scr);
    lv_obj_set_size(btn_container, 130, 250); 
    lv_obj_set_style_border_width(btn_container, 0, 0); 
    lv_obj_set_style_bg_opa(btn_container, LV_OPA_TRANSP, 0);
    lv_obj_align(btn_container, LV_ALIGN_TOP_LEFT, 5, 50); 

    // 1. AMBOS SENSORES (Botï¿½n de color Verde)
    lv_obj_t * btn_ambos_sensores = lv_btn_create(btn_container);
    lv_obj_set_size(btn_ambos_sensores, 120, 50); 
    
    // Aplicamos el nuevo estilo de gradiente (que ya incluye sombra y borde)
    lv_obj_add_style(btn_ambos_sensores, &style_gradient_ambos_sensores, 0); // Aplicamos el gradiente
    
    lv_obj_align(btn_ambos_sensores, LV_ALIGN_TOP_LEFT, 0, 10); 
    lv_obj_add_event_cb(btn_ambos_sensores, callback_config_alarma_sensores, LV_EVENT_CLICKED, &config_ambos_data);    
    lv_obj_set_style_border_width(btn_ambos_sensores, 2, LV_PART_MAIN);     // Establece el grosor del borde
    lv_obj_set_style_border_color(btn_ambos_sensores, lv_color_white(), LV_PART_MAIN); // Establece el color del borde (Blanco)    
    
    lv_obj_t * label_ambos_sensores = lv_label_create(btn_ambos_sensores);
    lv_label_set_text(label_ambos_sensores,"AMBOS\nSENSORES"); 
    lv_obj_add_style(label_ambos_sensores, &style_label_text, 0); 
    lv_obj_set_style_text_color(btn_ambos_sensores, lv_color_white(), LV_PART_MAIN);
    lv_obj_center(label_ambos_sensores);


    // 2. MOVIMIENTO (Botï¿½n de color Rojo)
    lv_obj_t * btn_movimiento = lv_btn_create(btn_container);
    lv_obj_set_size(btn_movimiento, 120, 50); 
    
    // Aplicamos el nuevo estilo de gradiente (que ya incluye sombra y borde)
    lv_obj_add_style(btn_movimiento, &style_gradient_movimiento, 0); // Aplicamos el gradiente
    
    lv_obj_align_to(btn_movimiento, btn_ambos_sensores, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 30);    lv_obj_add_event_cb(btn_movimiento, callback_config_alarma_sensores, LV_EVENT_CLICKED, &config_movimiento_data);    
    lv_obj_set_style_border_width(btn_movimiento, 2, LV_PART_MAIN);     // Establece el grosor del borde
    lv_obj_set_style_border_color(btn_movimiento, lv_color_white(), LV_PART_MAIN); // Establece el color del borde (Blanco)    
    
    lv_obj_t * label_movimiento = lv_label_create(btn_movimiento);
    lv_label_set_text(label_movimiento,"MOVIMIENTO"); 
    lv_obj_add_style(label_movimiento, &style_label_text, 0); 
    lv_obj_set_style_text_color(btn_movimiento, lv_color_white(), LV_PART_MAIN);
    lv_obj_center(label_movimiento);
    

    // 3. MAGNETICO (NUEVO BOTï¿½N)
  
    lv_obj_t * btn_magnetico = lv_btn_create(btn_container);
    lv_obj_set_size(btn_magnetico, 120, 50); 
    
    // Aplicamos el nuevo estilo de gradiente (que ya incluye sombra y borde)
    lv_obj_add_style(btn_magnetico, &style_gradient_magnetico, 0); // Aplicamos el gradiente
    
    lv_obj_align_to(btn_magnetico, btn_movimiento, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 30);
    lv_obj_add_event_cb(btn_magnetico, callback_config_alarma_sensores, LV_EVENT_CLICKED, &config_magnetico_data);    
    lv_obj_set_style_border_width(btn_magnetico, 2, LV_PART_MAIN);     // Establece el grosor del borde
    lv_obj_set_style_border_color(btn_magnetico, lv_color_white(), LV_PART_MAIN); // Establece el color del borde (Blanco)    
    
    lv_obj_t * label_magnetico= lv_label_create(btn_magnetico);
    lv_label_set_text(label_magnetico,"MAGNETICO"); 
    lv_obj_add_style(label_magnetico, &style_label_text, 0); 
    lv_obj_set_style_text_color(btn_magnetico, lv_color_white(), LV_PART_MAIN);//cambiar
    lv_obj_center(label_magnetico);
    
    
    // Botï¿½n VOLVER (Flecha hacia atrï¿½s)
    static pantalla_estado_t destino_principal = PANTALLA_PRINCIPAL;
    lv_obj_t * btn_volver = lv_btn_create(scr);
    lv_obj_set_size(btn_volver, 40, 40);
    
    lv_obj_set_style_bg_color(btn_volver, lv_color_make(0x55, 0x55, 0x55), LV_PART_MAIN); 
    lv_obj_add_style(btn_volver, &style_decoration_base, 0);
    lv_obj_align(btn_volver, LV_ALIGN_TOP_LEFT, 3, 3);
    lv_obj_add_event_cb(btn_volver, callback_cambio_pantalla, LV_EVENT_CLICKED, &destino_principal);
    
    lv_obj_t * label_volver = lv_label_create(btn_volver);
    lv_label_set_text(label_volver, LV_SYMBOL_HOME);
    lv_obj_center(label_volver);
    
    lv_obj_set_style_text_color(label_volver, lv_color_make(0xFF, 0xEB, 0x3B), LV_PART_MAIN); 


    // 2. PANEL DE DATOS EN LA DERECHA (Hora/Fecha Dinï¿½mica)
    lv_obj_t * panel_datos = lv_obj_create(scr);
    lv_obj_set_size(panel_datos, 100, 210); 
    lv_obj_align(panel_datos, LV_ALIGN_TOP_RIGHT, -10, 35);

    lv_obj_add_style(panel_datos, &style_decoration_base, 0); 

    lv_obj_set_style_border_width(panel_datos, 3, LV_PART_MAIN); 
    lv_obj_set_style_border_color(panel_datos, lv_color_make(0x00, 0x00, 0xA0), LV_PART_MAIN); 
                                                         
    lv_obj_set_style_bg_color(panel_datos, lv_color_make(0x80, 0x80, 0x80), LV_PART_MAIN); 

    lv_obj_set_style_bg_opa(panel_datos, LV_OPA_COVER, LV_PART_MAIN);
    
    
    // HORA
    label_time_panel = lv_label_create(panel_datos);
    lv_label_set_text(label_time_panel, "HH:MM:SS");
    lv_obj_set_style_text_font(label_time_panel, &lv_font_montserrat_14, LV_PART_MAIN); 
    lv_obj_set_style_text_color(label_time_panel, lv_color_make(0x00, 0x00, 0xA0), LV_PART_MAIN); // Azul pï¿½lido
    lv_obj_align(label_time_panel, LV_ALIGN_TOP_MID, 0, 10);

    // FECHA Y Dï¿½A
    label_date_panel = lv_label_create(panel_datos);
    lv_label_set_text(label_date_panel, "DD/MM");
    lv_obj_set_style_text_font(label_date_panel, &lv_font_montserrat_14, LV_PART_MAIN); 
    lv_obj_set_style_text_color(label_date_panel, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(label_date_panel, LV_ALIGN_TOP_MID, 0, 30);
    
    label_day_panel = lv_label_create(panel_datos); 
    lv_label_set_text(label_day_panel, "JUEVES");
    lv_obj_set_style_text_font(label_day_panel, &lv_font_montserrat_14, LV_PART_MAIN); 
    lv_obj_set_style_text_color(label_day_panel, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(label_day_panel, LV_ALIGN_TOP_MID, 0, 50); 
    
    // ====================================================
   // NUEVO: ESTADO DE ALARMA (Indicador Visual)
   // ====================================================

   // Creamos un botï¿½n no clickeable (el botï¿½n es un contenedor fï¿½cil de colorear)
   label_alarm_status_main_panel = lv_btn_create(panel_datos); 
   lv_obj_set_size(label_alarm_status_main_panel, LV_PCT(80), 40);
   lv_obj_add_style(label_alarm_status_main_panel, &style_decoration_base, 0); 
   lv_obj_align(label_alarm_status_main_panel, LV_ALIGN_TOP_MID, 0, 80);

   // IMPORTANTE: Asegurarse de que no se pueda interactuar
   lv_obj_clear_flag(label_alarm_status_main_panel, LV_OBJ_FLAG_CLICKABLE); 
   lv_obj_set_style_pad_all(label_alarm_status_main_panel, 0, 0);

   // Etiqueta interna (mostrarï¿½ el texto)
   lv_obj_t * status_label = lv_label_create(label_alarm_status_main_panel);
   lv_label_set_text(status_label, "Esperando"); // Texto inicial
   lv_obj_set_style_text_color(status_label, lv_color_white(), LV_PART_MAIN);
   lv_obj_center(status_label);

   // Aplicamos un color inicial (se actualiza inmediatamente despuï¿½s en UI_UpdateAlarmStatus)
   lv_obj_set_style_bg_color(label_alarm_status_main_panel, lv_color_make(0x00, 0xAA, 0x00), LV_PART_MAIN);
}

void UI_ShowPantallaConfigLuces(void) {
   lv_obj_t * scr = lv_disp_get_scr_act(NULL);
   
    static keypad_config_t config_delay; 
    static keypad_config_t config_rtc;
    
    // 1. DEFINICIï¿½N DE ESTILOS Y FONDO           r     v     a    +alto +claro
    lv_obj_set_style_bg_color(scr, lv_color_make(0x18, 0x18, 0x5A), LV_PART_MAIN); 
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, LV_PART_MAIN);
    
    // Estilo Base de Decoraciï¿½n (Sombra y Radio)
    lv_style_t style_decoration_base;
    lv_style_init(&style_decoration_base);
    lv_style_set_radius(&style_decoration_base, 10); 
    lv_style_set_shadow_width(&style_decoration_base, 10); 
    lv_style_set_shadow_opa(&style_decoration_base, LV_OPA_40); 
    
    // Estilo Base de Fuente (Usamos montserrat_14 y texto blanco)
    lv_style_t style_label_text;
    lv_style_init(&style_label_text);
    lv_style_set_text_font(&style_label_text, &lv_font_montserrat_14); 
    lv_style_set_text_color(&style_label_text, lv_color_white()); 
   
   // 1. TITULO 
   
   // Estilo Base de Fuente (Todo Texto Blanco/Claro)
    lv_style_t style_label_white;
    lv_style_init(&style_label_white);
    lv_style_set_text_font(&style_label_white, &lv_font_montserrat_14);
    lv_style_set_text_color(&style_label_white, lv_color_white());
    
    lv_obj_t * label_title = lv_label_create(scr);
    lv_label_set_text(label_title, "CONFIG DE LUCES");
    
    lv_obj_add_style(label_title, &style_label_white, 0);
    lv_obj_set_style_text_font(label_title, &lv_font_montserrat_14, 0); 
    lv_obj_set_style_text_color(label_title, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(label_title, LV_ALIGN_TOP_MID, 0, 10);
   

    // GRADIENTE VERTICAL PARA LDR
    static lv_style_t style_gradient_ldr_automatico;
    lv_style_init(&style_gradient_ldr_automatico);

    // Colores del gradiente: Rojo oscuro a Rojo vivo (para el botï¿½n ARMAR)
    static const lv_color_t grad_colors_ldr_automatico[2] = {
        LV_COLOR_MAKE(0x00, 0x50, 0x00), // Rojo MUY Oscuro (Base/Abajo)
        LV_COLOR_MAKE(0x33, 0xFF, 0x33)  // Rojo Claro (Resaltado/Arriba)
    };
    
    // 1. Aplicamos las propiedades de decoraciï¿½n base
    lv_style_set_radius(&style_gradient_ldr_automatico, 10); 
    lv_style_set_shadow_width(&style_gradient_ldr_automatico, 10);
    lv_style_set_shadow_opa(&style_gradient_ldr_automatico, LV_OPA_40);
    
    lv_style_set_bg_color(&style_gradient_ldr_automatico, grad_colors_ldr_automatico[1]);        // Color superior (Base si falla gradiente)
    lv_style_set_bg_grad_color(&style_gradient_ldr_automatico, grad_colors_ldr_automatico[0]);   // Color inferior
    lv_style_set_bg_grad_dir(&style_gradient_ldr_automatico, LV_GRAD_DIR_VER);           // Direcciï¿½n vertical
    lv_style_set_bg_opa(&style_gradient_ldr_automatico, LV_OPA_COVER);                   // Opacidad completa
    
    // 3. Aplicamos las propiedades del borde (SIN el parï¿½metro 'part' en style_set_*)
    lv_style_set_border_width(&style_gradient_ldr_automatico, 2);
    lv_style_set_border_color(&style_gradient_ldr_automatico, lv_color_white());
    
    // GRADIENTE VERTICAL PARA LUZ_DELAY
    static lv_style_t style_gradient_style_LUZ_DELAY;
    lv_style_init(&style_gradient_style_LUZ_DELAY);

    // Colores del gradiente: Rojo oscuro a Rojo vivo (para el botï¿½n ALARMA)
    static const lv_color_t grad_colors_LUZ_DELAY[2] = {
        LV_COLOR_MAKE(0x50, 0x00, 0x00), // Verde MUY Oscuro (Base/Abajo)  
        LV_COLOR_MAKE(0xFF, 0x33, 0x33)  // Verde Claro (Resaltado/Arriba) 
    };
    
    // 1. Aplicamos las propiedades de decoraciï¿½n base
    lv_style_set_radius(&style_gradient_style_LUZ_DELAY, 10); 
    lv_style_set_shadow_width(&style_gradient_style_LUZ_DELAY, 10);
    lv_style_set_shadow_opa(&style_gradient_style_LUZ_DELAY, LV_OPA_40);
    
    lv_style_set_bg_color(&style_gradient_style_LUZ_DELAY, grad_colors_LUZ_DELAY[1]);        // Color superior (Base si falla gradiente)
    lv_style_set_bg_grad_color(&style_gradient_style_LUZ_DELAY, grad_colors_LUZ_DELAY[0]);   // Color inferior
    lv_style_set_bg_grad_dir(&style_gradient_style_LUZ_DELAY, LV_GRAD_DIR_VER);           // Direcciï¿½n vertical
    lv_style_set_bg_opa(&style_gradient_style_LUZ_DELAY, LV_OPA_COVER);                   // Opacidad completa
    
    // 3. Aplicamos las propiedades del borde (SIN el parï¿½metro 'part' en style_set_*)
    lv_style_set_border_width(&style_gradient_style_LUZ_DELAY, 2);
    lv_style_set_border_color(&style_gradient_style_LUZ_DELAY, lv_color_white());
    
    // GRADIENTE VERTICAL PARA CAMBIAR_PIN
    static lv_style_t style_gradient_LUZ_RTC;
    lv_style_init(&style_gradient_LUZ_RTC);

    // Colores del gradiente: Rojo oscuro a Rojo vivo (para el botï¿½n ALARMA)
    static const lv_color_t grad_colors_magnetico[2] = {
        LV_COLOR_MAKE(0x10, 0x10, 0x10), // Gris MUY Oscuro (Base/Abajo)
        LV_COLOR_MAKE(0xA0, 0xA0, 0xA0)  // Gris Claro (Resaltado/Arriba)
    };
    
    // 1. Aplicamos las propiedades de decoraciï¿½n base
    lv_style_set_radius(&style_gradient_LUZ_RTC, 10); 
    lv_style_set_shadow_width(&style_gradient_LUZ_RTC, 10);
    lv_style_set_shadow_opa(&style_gradient_LUZ_RTC, LV_OPA_40);
    
    lv_style_set_bg_color(&style_gradient_LUZ_RTC, grad_colors_magnetico[1]);        // Color superior (Base si falla gradiente)
    lv_style_set_bg_grad_color(&style_gradient_LUZ_RTC, grad_colors_magnetico[0]);   // Color inferior
    lv_style_set_bg_grad_dir(&style_gradient_LUZ_RTC, LV_GRAD_DIR_VER);           // Direcciï¿½n vertical
    lv_style_set_bg_opa(&style_gradient_LUZ_RTC, LV_OPA_COVER);                   // Opacidad completa
    
    // 3. Aplicamos las propiedades del borde (SIN el parï¿½metro 'part' en style_set_*)
    lv_style_set_border_width(&style_gradient_LUZ_RTC, 2);
    lv_style_set_border_color(&style_gradient_LUZ_RTC, lv_color_white());
    
    // --- Contenedor para botones de Acciï¿½n (Alineado a la Izquierda) ---
    lv_obj_t * btn_container = lv_obj_create(scr);
    lv_obj_set_size(btn_container, 130, 250); 
    lv_obj_set_style_border_width(btn_container, 0, 0); 
    lv_obj_set_style_bg_opa(btn_container, LV_OPA_TRANSP, 0);
    lv_obj_align(btn_container, LV_ALIGN_TOP_LEFT, 5, 50); 

    // 1. RTD LUZ AUTOMATICA (Botï¿½n de color Verde)
    lv_obj_t * btn_luz_automatica = lv_btn_create(btn_container);
    lv_obj_set_size(btn_luz_automatica, 120, 50); 
    
    // Aplicamos el nuevo estilo de gradiente (que ya incluye sombra y borde)
    lv_obj_add_style(btn_luz_automatica, &style_gradient_ldr_automatico, 0); // Aplicamos el gradiente
    
    lv_obj_align(btn_luz_automatica, LV_ALIGN_TOP_LEFT, 0, 10); lv_obj_add_event_cb(btn_luz_automatica, callback_luz_modo_sensor, LV_EVENT_CLICKED, NULL);
    lv_obj_set_style_border_width(btn_luz_automatica, 2, LV_PART_MAIN);     // Establece el grosor del borde
    lv_obj_set_style_border_color(btn_luz_automatica, lv_color_white(), LV_PART_MAIN); // Establece el color del borde (Blanco)    
    
    lv_obj_t * label_luz_automatica = lv_label_create(btn_luz_automatica);
    lv_label_set_text(label_luz_automatica,"LUZ\nAUTOMATICA"); 
    lv_obj_add_style(label_luz_automatica, &style_label_text, 0); 
    lv_obj_set_style_text_color(btn_luz_automatica, lv_color_white(), LV_PART_MAIN);
    lv_obj_center(label_luz_automatica);


    // 2. LUZ DELAY (Botï¿½n de color Rojo)
    lv_obj_t * btn_luz_delay = lv_btn_create(btn_container);
    lv_obj_set_size(btn_luz_delay, 120, 50); 
    
    // Aplicamos el nuevo estilo de gradiente (que ya incluye sombra y borde)
    lv_obj_add_style(btn_luz_delay, &style_gradient_style_LUZ_DELAY, 0); // Aplicamos el gradiente
    
    lv_obj_align_to(btn_luz_delay, btn_luz_automatica, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 30);
    lv_obj_add_event_cb(btn_luz_delay, callback_transicion_luz_delay, LV_EVENT_CLICKED, &config_delay);
    lv_obj_set_style_border_width(btn_luz_delay, 2, LV_PART_MAIN);     // Establece el grosor del borde
    lv_obj_set_style_border_color(btn_luz_delay, lv_color_white(), LV_PART_MAIN); // Establece el color del borde (Blanco)    
    
    lv_obj_t * label_luz_delay = lv_label_create(btn_luz_delay);
    lv_label_set_text(label_luz_delay,"MODO\nDELAY"); 
    lv_obj_add_style(label_luz_delay, &style_label_text, 0); 
    lv_obj_set_style_text_color(btn_luz_delay, lv_color_white(), LV_PART_MAIN);
    lv_obj_center(label_luz_delay);
    

    // 3. LUZ CONFIGURADA POR TIEMPO (NUEVO BOTï¿½N)
  
    lv_obj_t * btn_luz_config_tiempo = lv_btn_create(btn_container);
    lv_obj_set_size(btn_luz_config_tiempo, 120, 50); 
    
    // Aplicamos el nuevo estilo de gradiente (que ya incluye sombra y borde)
    lv_obj_add_style(btn_luz_config_tiempo, &style_gradient_LUZ_RTC, 0); // Aplicamos el gradiente
    
    lv_obj_align_to(btn_luz_config_tiempo, btn_luz_delay, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 30);
    lv_obj_add_event_cb(btn_luz_config_tiempo, callback_transicion_luz_rtc, LV_EVENT_CLICKED, &config_rtc);
    lv_obj_set_style_border_width(btn_luz_config_tiempo, 2, LV_PART_MAIN);     // Establece el grosor del borde
    lv_obj_set_style_border_color(btn_luz_config_tiempo, lv_color_white(), LV_PART_MAIN); // Establece el color del borde (Blanco)    
    
    lv_obj_t * label_luz_config_tiempo= lv_label_create(btn_luz_config_tiempo);
    lv_label_set_text(label_luz_config_tiempo,"CONFIG\nTIEMPO"); 
    lv_obj_add_style(label_luz_config_tiempo, &style_label_text, 0); 
    lv_obj_set_style_text_color(btn_luz_config_tiempo, lv_color_white(), LV_PART_MAIN);//cambiar
    lv_obj_center(label_luz_config_tiempo);
    
    
    // Botï¿½n VOLVER (Flecha hacia atrï¿½s)
    static pantalla_estado_t destino_principal = PANTALLA_PRINCIPAL;
    lv_obj_t * btn_volver = lv_btn_create(scr);
    lv_obj_set_size(btn_volver, 40, 40);
    
    lv_obj_set_style_bg_color(btn_volver, lv_color_make(0x55, 0x55, 0x55), LV_PART_MAIN); 
    lv_obj_add_style(btn_volver, &style_decoration_base, 0);
    lv_obj_align(btn_volver, LV_ALIGN_TOP_LEFT, 3, 3);
    lv_obj_add_event_cb(btn_volver, callback_cambio_pantalla, LV_EVENT_CLICKED, &destino_principal);
    
    lv_obj_t * label_volver = lv_label_create(btn_volver);
    lv_label_set_text(label_volver, LV_SYMBOL_HOME);
    lv_obj_center(label_volver);
    
    lv_obj_set_style_text_color(label_volver, lv_color_make(0xFF, 0xEB, 0x3B), LV_PART_MAIN); 


    // 2. PANEL DE DATOS EN LA DERECHA (Hora/Fecha Dinï¿½mica)
    lv_obj_t * panel_datos = lv_obj_create(scr);
    lv_obj_set_size(panel_datos, 100, 210); 
    lv_obj_align(panel_datos, LV_ALIGN_TOP_RIGHT, -10, 35);

    lv_obj_add_style(panel_datos, &style_decoration_base, 0); 

    lv_obj_set_style_border_width(panel_datos, 3, LV_PART_MAIN); 
    lv_obj_set_style_border_color(panel_datos, lv_color_make(0x00, 0x00, 0xA0), LV_PART_MAIN); 
                                                         
    lv_obj_set_style_bg_color(panel_datos, lv_color_make(0x80, 0x80, 0x80), LV_PART_MAIN); 

    lv_obj_set_style_bg_opa(panel_datos, LV_OPA_COVER, LV_PART_MAIN);
    
    
    // HORA
    label_time_panel = lv_label_create(panel_datos);
    lv_label_set_text(label_time_panel, "HH:MM:SS");
    lv_obj_set_style_text_font(label_time_panel, &lv_font_montserrat_14, LV_PART_MAIN); 
    lv_obj_set_style_text_color(label_time_panel, lv_color_make(0x00, 0x00, 0xA0), LV_PART_MAIN); // Azul pï¿½lido
    lv_obj_align(label_time_panel, LV_ALIGN_TOP_MID, 0, 10);

    // FECHA Y Dï¿½A
    label_date_panel = lv_label_create(panel_datos);
    lv_label_set_text(label_date_panel, "DD/MM");
    lv_obj_set_style_text_font(label_date_panel, &lv_font_montserrat_14, LV_PART_MAIN); 
    lv_obj_set_style_text_color(label_date_panel, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(label_date_panel, LV_ALIGN_TOP_MID, 0, 30);
    
    label_day_panel = lv_label_create(panel_datos); 
    lv_label_set_text(label_day_panel, "JUEVES");
    lv_obj_set_style_text_font(label_day_panel, &lv_font_montserrat_14, LV_PART_MAIN); 
    lv_obj_set_style_text_color(label_day_panel, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(label_day_panel, LV_ALIGN_TOP_MID, 0, 50); 
}

void UI_ShowPantallaConfigTempHum(void) {
    lv_obj_t * scr = lv_disp_get_scr_act(NULL);

    // =======================================================
    // 0. DECLARACIONES Y ESTILOS LOCALES ESTï¿½TICOS (AUTOCONTENIDOS)
    // =======================================================
    
    // 1. DEFINICIï¿½N DE ESTILOS Y FONDO
    lv_obj_set_style_bg_color(scr, lv_color_make(0x18, 0x18, 0x5A), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, LV_PART_MAIN);
    
    // Estilo Base de Decoraciï¿½n (Sombra y Radio)
    lv_style_t style_decoration_base;
    lv_style_init(&style_decoration_base);
    lv_style_set_radius(&style_decoration_base, 10);
    lv_style_set_shadow_width(&style_decoration_base, 10);
    lv_style_set_shadow_opa(&style_decoration_base, LV_OPA_40);
    
    // Estilo Base de Fuente (Usamos montserrat_14 y texto blanco)
    lv_style_t style_label_text;
    lv_style_init(&style_label_text);
    lv_style_set_text_font(&style_label_text, &lv_font_montserrat_14);
    lv_style_set_text_color(&style_label_text, lv_color_white());
    
   // 1. Tï¿½TULO "TEMP/HUM" 
    
   // Estilo Base de Fuente (Todo Texto Blanco/Claro)
    lv_style_t style_label_white;
    lv_style_init(&style_label_white);
    lv_style_set_text_font(&style_label_white, &lv_font_montserrat_14);
    lv_style_set_text_color(&style_label_white, lv_color_white());
    
    lv_obj_t * label_title = lv_label_create(scr);
    lv_label_set_text(label_title, "CONFIG CALOVENTOR");
    
    lv_obj_add_style(label_title, &style_label_white, 0);
    lv_obj_set_style_text_font(label_title, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(label_title, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(label_title, LV_ALIGN_TOP_MID, 0, 10);


    // GRADIENTE VERTICAL PARA BOTON CALOVENTOR AUTOMATICO
    static lv_style_t style_gradient_caloventor_automatico;
    lv_style_init(&style_gradient_caloventor_automatico);

    // Colores del gradiente: Verde oscuro a Verde vivo
    static const lv_color_t grad_colors_calorventor_automatico[2] = {
        LV_COLOR_MAKE(0x00, 0x50, 0x00), // Oscuro (Base/Abajo)
        LV_COLOR_MAKE(0x33, 0xFF, 0x33)  // Claro (Resaltado/Arriba)
    };
    
    // 1. Aplicamos las propiedades de decoraciï¿½n base
    lv_style_set_radius(&style_gradient_caloventor_automatico, 10);
    lv_style_set_shadow_width(&style_gradient_caloventor_automatico, 10);
    lv_style_set_shadow_opa(&style_gradient_caloventor_automatico, LV_OPA_40);
    
    lv_style_set_bg_color(&style_gradient_caloventor_automatico, grad_colors_calorventor_automatico[1]);
    lv_style_set_bg_grad_color(&style_gradient_caloventor_automatico, grad_colors_calorventor_automatico[0]);
    lv_style_set_bg_grad_dir(&style_gradient_caloventor_automatico, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&style_gradient_caloventor_automatico, LV_OPA_COVER);
    
    // 3. Aplicamos las propiedades del borde (SIN el parï¿½metro 'part' en style_set_*)
    lv_style_set_border_width(&style_gradient_caloventor_automatico, 2);
    lv_style_set_border_color(&style_gradient_caloventor_automatico, lv_color_white());

    
    // GRADIENTE VERTICAL PARA PANEL DE UMBRALES (Azul/Frio)
    static lv_style_t style_gradient_umbrales_panel;
    lv_style_init(&style_gradient_umbrales_panel);

    static const lv_color_t grad_colors_frio[2] = {
        LV_COLOR_MAKE(0x00, 0x1E, 0x6E), // Azul Oscuro (Base/Abajo)
        LV_COLOR_MAKE(0x00, 0x4D, 0xA1)  // Azul Claro (Resaltado/Arriba)
    };
    
    lv_style_set_radius(&style_gradient_umbrales_panel, 10);
    lv_style_set_shadow_width(&style_gradient_umbrales_panel, 10);
    lv_style_set_shadow_opa(&style_gradient_umbrales_panel, LV_OPA_40);
    
    lv_style_set_bg_color(&style_gradient_umbrales_panel, grad_colors_frio[1]);
    lv_style_set_bg_grad_color(&style_gradient_umbrales_panel, grad_colors_frio[0]);
    lv_style_set_bg_grad_dir(&style_gradient_umbrales_panel, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&style_gradient_umbrales_panel, LV_OPA_COVER);
    lv_style_set_border_width(&style_gradient_umbrales_panel, 2);
    lv_style_set_border_color(&style_gradient_umbrales_panel, lv_color_white());
    
    // GRADIENTE VERTICAL PARA CAMBIAR_PIN (Se mantiene por si se usa en otro lugar)
    static lv_style_t style_gradient_cambiar_pin;
    lv_style_init(&style_gradient_cambiar_pin);


    // --- Contenedor para botones de Acciï¿½n (Alineado a la Izquierda) ---
    lv_obj_t * btn_container = lv_obj_create(scr);
    lv_obj_set_size(btn_container, 110, 250);
    lv_obj_set_style_border_width(btn_container, 0, 0);
    lv_obj_set_style_bg_opa(btn_container, LV_OPA_TRANSP, 0);
    lv_obj_align(btn_container, LV_ALIGN_TOP_LEFT, 5, 50);
    

    // =======================================================
    // 1. CALOVENTOR AUTOMATICO (ï¿½nico botï¿½n de control)
    // =======================================================
    lv_obj_t * btn_calorventor_auto = lv_btn_create(btn_container);
    lv_obj_set_size(btn_calorventor_auto, 110, 75);
    
    // CORRECCIï¿½N C Lï¿½GICA: Aplicamos el estilo de Caloventor Automï¿½tico (style_gradient_caloventor_automatico)
    lv_obj_add_style(btn_calorventor_auto, &style_gradient_caloventor_automatico, 0); 
    lv_obj_add_flag(btn_calorventor_auto, LV_OBJ_FLAG_CHECKABLE); // Permite el modo toggle
    
    lv_obj_align(btn_calorventor_auto, LV_ALIGN_TOP_LEFT, 0, 10);
    
    // CONEXIï¿½N CORRECTA AL CALLBACK TOGGLE
    lv_obj_add_event_cb(btn_calorventor_auto, callback_caloventor_auto_toggle, LV_EVENT_VALUE_CHANGED, NULL); 

    
    lv_obj_set_style_border_width(btn_calorventor_auto, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(btn_calorventor_auto, lv_color_white(), LV_PART_MAIN);
    
    lv_obj_t * label_caloventor_automatico= lv_label_create(btn_calorventor_auto);
    lv_label_set_text(label_caloventor_automatico,"CALOV\nAUTOMï¿½TICO\nON/OFF");
    lv_obj_add_style(label_caloventor_automatico, &style_label_text, 0);
    lv_obj_set_style_text_color(btn_calorventor_auto, lv_color_white(), LV_PART_MAIN);
    lv_obj_center(label_caloventor_automatico);


    // =======================================================
    // 2. PANEL DE UMBRALES DE TEMPERATURA (Reemplaza al botï¿½n "Frï¿½o")
    // =======================================================
    
    lv_obj_t * panel_umbrales = lv_obj_create(btn_container);
    lv_obj_set_size(panel_umbrales, 110, 90);
    
    // Aplicamos el estilo de Umbrales (style_gradient_umbrales_panel)
    lv_obj_add_style(panel_umbrales, &style_gradient_umbrales_panel, 0);
    lv_obj_clear_flag(panel_umbrales, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE); // No clickeable
    
    // Alineaciï¿½n debajo del botï¿½n Automï¿½tico
    lv_obj_align_to(panel_umbrales, btn_calorventor_auto, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    
    lv_obj_set_style_border_width(panel_umbrales, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(panel_umbrales, lv_color_white(), LV_PART_MAIN);
    
    // Tï¿½tulo de Umbrales
    lv_obj_t * label_umbrales_titulo = lv_label_create(panel_umbrales);
    lv_label_set_text(label_umbrales_titulo, "UMBRALES");
    lv_obj_add_style(label_umbrales_titulo, &style_label_text, 0);
    // Usamos montserrat_14 para evitar error de undeclared
    lv_obj_set_style_text_font(label_umbrales_titulo, &lv_font_montserrat_14, 0);
    lv_obj_align(label_umbrales_titulo, LV_ALIGN_TOP_MID, 0, 5);

    // Umbral de Frï¿½o
    lv_obj_t * label_umbral_frio = lv_label_create(panel_umbrales);
    // Llama a la API getter
    lv_label_set_text_fmt(label_umbral_frio, "Frï¿½o: <%d ï¿½C", MEF_Caloventor_GetUmbralFrio());
    lv_obj_add_style(label_umbral_frio, &style_label_text, 0);
    // Usamos montserrat_14 para evitar error de undeclared
    lv_obj_set_style_text_font(label_umbral_frio, &lv_font_montserrat_14, 0);
    lv_obj_align(label_umbral_frio, LV_ALIGN_TOP_MID, 0, 35);
    
    // Umbral de Calor
    lv_obj_t * label_umbral_calor = lv_label_create(panel_umbrales);
    // Llama a la API getter
    lv_label_set_text_fmt(label_umbral_calor, "Calor: >%d ï¿½C", MEF_Caloventor_GetUmbralCaliente());
    lv_obj_add_style(label_umbral_calor, &style_label_text, 0);
    // Usamos montserrat_14 para evitar error de undeclared
    lv_obj_set_style_text_font(label_umbral_calor, &lv_font_montserrat_14, 0);
    lv_obj_align(label_umbral_calor, LV_ALIGN_TOP_MID, 0, 55);


    static pantalla_estado_t destino_principal = PANTALLA_PRINCIPAL;
    // Botï¿½n VOLVER (Home)
    lv_obj_t * btn_volver = lv_btn_create(scr);
    lv_obj_set_size(btn_volver, 40, 40);
    lv_obj_set_style_bg_color(btn_volver, (lv_color_t)LV_COLOR_MAKE(0x55, 0x55, 0x55), LV_PART_MAIN); // Aplica CAST
    lv_obj_add_style(btn_volver, &style_decoration_base, 0);
    lv_obj_align(btn_volver, LV_ALIGN_TOP_LEFT, 5, 5);
    lv_obj_add_event_cb(btn_volver, callback_cambio_pantalla, LV_EVENT_CLICKED, &destino_principal);
    
    lv_label_set_text(lv_label_create(btn_volver), LV_SYMBOL_HOME);
    lv_obj_center(lv_obj_get_child(btn_volver, 0));
    lv_obj_set_style_text_color(lv_obj_get_child(btn_volver, 0), (lv_color_t)LV_COLOR_MAKE(0xFF, 0xEB, 0x3B), LV_PART_MAIN); // Aplica CAST


    // 2. PANEL DE DATOS EN LA DERECHA (Hora/Fecha Dinï¿½mica)
    lv_obj_t * panel_datos = lv_obj_create(scr);
    lv_obj_set_size(panel_datos, 110, 210);
    lv_obj_align(panel_datos, LV_ALIGN_TOP_RIGHT, -10, 35);

    lv_obj_add_style(panel_datos, &style_decoration_base, 0);

    lv_obj_set_style_border_width(panel_datos, 3, LV_PART_MAIN);
    lv_obj_set_style_border_color(panel_datos, lv_color_make(0x00, 0x00, 0xA0), LV_PART_MAIN);
                                                             
    lv_obj_set_style_bg_color(panel_datos, lv_color_make(0x80, 0x80, 0x80), LV_PART_MAIN);

    lv_obj_set_style_bg_opa(panel_datos, LV_OPA_COVER, LV_PART_MAIN);
    
    
    // HORA
    label_time_panel = lv_label_create(panel_datos);
    lv_label_set_text(label_time_panel, "HH:MM:SS");
    lv_obj_set_style_text_font(label_time_panel, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_set_style_text_color(label_time_panel, lv_color_make(0x00, 0x00, 0xA0), LV_PART_MAIN); // Azul pï¿½lido
    lv_obj_align(label_time_panel, LV_ALIGN_TOP_MID, 0, 10);

    // FECHA Y Dï¿½A
    label_date_panel = lv_label_create(panel_datos);
    lv_label_set_text(label_date_panel, "DD/MM");
    lv_obj_set_style_text_font(label_date_panel, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_set_style_text_color(label_date_panel, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(label_date_panel, LV_ALIGN_TOP_MID, 0, 30);
    
    label_day_panel = lv_label_create(panel_datos);
    lv_label_set_text(label_day_panel, "JUEVES");
    lv_obj_set_style_text_font(label_day_panel, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_align(label_day_panel, LV_ALIGN_TOP_MID, 0, 50);
    
     // TEMPERATURA 
    label_temp_txt = lv_label_create(panel_datos);
    lv_label_set_text(label_temp_txt, "Temperatura: ");
    lv_obj_set_style_text_font(label_temp_txt, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_set_style_text_color(label_temp_txt, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(label_temp_txt, LV_ALIGN_TOP_MID, 0, 80);
    
    label_temp_value = lv_label_create(panel_datos); // <--- ASIGNACIï¿½N CRï¿½TICA
    lv_label_set_text_fmt(label_temp_value, "%.1f ï¿½C", get_current_temperature()); // Lectura inicial
    lv_obj_align(label_temp_value, LV_ALIGN_TOP_MID, 0, 95);

    // HUMEDAD 
    label_hum_txt = lv_label_create(panel_datos);
    lv_label_set_text(label_hum_txt, "Humedad: ");
    lv_obj_set_style_text_font(label_hum_txt, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_set_style_text_color(label_hum_txt, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(label_hum_txt, LV_ALIGN_TOP_MID, 0, 110);
    
    label_hum_value = lv_label_create(panel_datos);
    lv_label_set_text_fmt(label_hum_value, "%.1f %%", get_current_humidity()); // Lectura inicial
    lv_obj_align(label_hum_value, LV_ALIGN_TOP_MID, 0, 125);


    // Forzamos la primera actualizaciï¿½n para mostrar datos vï¿½lidos
    UI_UpdateTempHum();
}


void MEF_UI_INIT(void) {
    estado_actual = PANTALLA_PRINCIPAL;
}

void UI_Update(void) {
    // Esta funciï¿½n se puede usar para actualizar labels de la pantalla
}