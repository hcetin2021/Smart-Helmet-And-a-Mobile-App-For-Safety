/**
 * @file vibration_sensor.c
 * @brief SW-420 Titreşim Sensörü Sürücü İmplementasyonu
 * @date 2025-12-17
 * 
 * SW-420 Özellikleri:
 * - Dijital çıkış (DO pin)
 * - Hassasiyet ayarı potansiyometre ile
 * - Normal durumda LOW, titreşim algılandığında HIGH
 * - 3.3V - 5V çalışma voltajı
 * - Hızlı tepki süresi (~10ms)
 */

#include "vibration_sensor.h"
#include <string.h>
#include <stdio.h>

/* ========== ÖZEL TANIMLAR ========== */
#define SW420_STABLE_TIME_MS        50      // Kararlı durum süresi
#define SW420_TRIGGER_MIN_DURATION  10      // Minimum tetikleme süresi (ms)
#define SW420_MAX_TRIGGER_RATE      100     // Maksimum tetikleme hızı (ms arası)

/* ========== GLOBAL DEĞİŞKENLER ========== */
static VibrationSensor_t *g_sensor_instance = NULL;  // Interrupt için global pointer

/* ========== FONKSİYON İMPLEMENTASYONLARI ========== */

/**
 * @brief SW-420 titreşim sensörünü başlatır
 */
SensorStatus_t Vibration_Init(VibrationSensor_t *sensor, GPIO_TypeDef *port, uint16_t pin)
{
    if (sensor == NULL) {
        return SENSOR_ERROR;
    }
    
    /* Yapıyı sıfırla */
    memset(sensor, 0, sizeof(VibrationSensor_t));
    
    /* Pin bilgilerini kaydet */
    sensor->port = port;
    sensor->pin = pin;
    sensor->is_triggered = false;
    sensor->debounce_active = false;
    sensor->trigger_count = 0;
    sensor->last_trigger_time = 0;
    
    /* Global instance'ı ayarla (interrupt için) */
    g_sensor_instance = sensor;
    
    #if DEBUG_ENABLE
    printf("[SW420] Initialized on port 0x%08lX, pin %d\r\n", 
           (uint32_t)port, pin);
    #endif
    
    return SENSOR_OK;
}

/**
 * @brief SW-420 interrupt'ını aktif eder
 */
void Vibration_Enable_Interrupt(VibrationSensor_t *sensor)
{
    if (sensor == NULL) {
        return;
    }
    
    /* GPIO interrupt zaten GPIO_Init() içinde yapılandırıldı */
    /* Burada ek yapılandırma gerekmez, sadece flag'i temizle */
    sensor->is_triggered = false;
    sensor->debounce_active = false;
    
    #if DEBUG_ENABLE
    printf("[SW420] Interrupt enabled\r\n");
    #endif
}

/**
 * @brief SW-420 interrupt'ını devre dışı bırakır
 */
void Vibration_Disable_Interrupt(VibrationSensor_t *sensor)
{
    if (sensor == NULL) {
        return;
    }
    
    /* EXTI line'ı devre dışı bırak */
    uint32_t exti_line = 0;
    
    /* Pin numarasından EXTI line hesapla */
    for (int i = 0; i < 16; i++) {
        if (sensor->pin & (1 << i)) {
            exti_line = (1 << i);
            break;
        }
    }
    
    if (exti_line > 0) {
        HAL_NVIC_DisableIRQ(EXTI3_IRQn);  // SW-420 PB3 (EXTI3) kullanıyor
    }
    
    #if DEBUG_ENABLE
    printf("[SW420] Interrupt disabled\r\n");
    #endif
}

/**
 * @brief SW-420 sensör durumunu okur
 */
bool Vibration_Is_Triggered(VibrationSensor_t *sensor)
{
    if (sensor == NULL) {
        return false;
    }
    
    return sensor->is_triggered;
}

/**
 * @brief SW-420 tetikleme flagını temizler
 */
void Vibration_Clear_Flag(VibrationSensor_t *sensor)
{
    if (sensor == NULL) {
        return;
    }
    
    sensor->is_triggered = false;
    sensor->debounce_active = false;
    
    #if DEBUG_ENABLE
    printf("[SW420] Flag cleared\r\n");
    #endif
}

/**
 * @brief SW-420 tetikleme sayacını okur
 */
uint32_t Vibration_Get_Trigger_Count(VibrationSensor_t *sensor)
{
    if (sensor == NULL) {
        return 0;
    }
    
    return sensor->trigger_count;
}

/**
 * @brief SW-420 tetikleme sayacını sıfırlar
 */
void Vibration_Reset_Counter(VibrationSensor_t *sensor)
{
    if (sensor == NULL) {
        return;
    }
    
    sensor->trigger_count = 0;
    
    #if DEBUG_ENABLE
    printf("[SW420] Counter reset\r\n");
    #endif
}

/**
 * @brief SW-420 son tetikleme zamanını okur
 */
uint32_t Vibration_Get_Last_Trigger_Time(VibrationSensor_t *sensor)
{
    if (sensor == NULL) {
        return 0;
    }
    
    return sensor->last_trigger_time;
}

/**
 * @brief SW-420 debounce işlemi gerçekleştirir
 * 
 * SW-420 mekanik bir sensör olduğu için debounce gereklidir.
 * Minimum süre kontrolü yaparak sahte tetiklemeleri engeller.
 */
bool Vibration_Debounce(VibrationSensor_t *sensor)
{
    if (sensor == NULL) {
        return false;
    }
    
    uint32_t current_time = HAL_GetTick();
    uint32_t time_since_last_trigger = current_time - sensor->last_trigger_time;
    
    #if DEBUG_ENABLE
    /* Interrupt context'te log flood olmaması için basit rate-limit */
    static uint32_t last_reject_log_time = 0;
    #endif
    
    /* Çok hızlı ardışık tetiklemeler - debounce süresi */
    if (time_since_last_trigger < VIBRATION_DEBOUNCE_TIME) {
        #if DEBUG_ENABLE
        if ((current_time - last_reject_log_time) >= 200) {
            printf("[SW420] Debounce reject: %lu ms since last trigger\r\n", 
                   time_since_last_trigger);
            last_reject_log_time = current_time;
        }
        #endif
        return false;  // Sahte tetikleme
    }
    
    /* Tetikleme hızı kontrolü - çok sık tetiklenme engelle */
    if (sensor->trigger_count > 0 && time_since_last_trigger < SW420_MAX_TRIGGER_RATE) {
        /* Arka arkaya çok hızlı tetiklenme - muhtemelen gürültü */
        if (sensor->trigger_count > 10) {
            #if DEBUG_ENABLE
            printf("[SW420] Too many rapid triggers, possible noise\r\n");
            #endif
            return false;
        }
    }
    
    /* Pin durumunu fiziksel olarak kontrol et */
    GPIO_PinState pin_state = HAL_GPIO_ReadPin(sensor->port, sensor->pin);
    
    if (pin_state == GPIO_PIN_RESET) {
        /* Pin LOW - titreşim yok, sahte interrupt */
        #if DEBUG_ENABLE
        if ((current_time - last_reject_log_time) >= 200) {
            printf("[SW420] Pin LOW during interrupt, false trigger\r\n");
            last_reject_log_time = current_time;
        }
        #endif
        return false;
    }
    
    /* Geçerli tetikleme */
    sensor->debounce_active = true;
    
    #if DEBUG_ENABLE
    printf("[SW420] Valid trigger detected\r\n");
    #endif
    
    return true;
}

/**
 * @brief SW-420 interrupt handler callback
 * 
 * Bu fonksiyon HAL_GPIO_EXTI_Callback içinden çağrılmalı.
 * Rising edge interrupt kullanıldığı için pin HIGH olduğunda tetiklenir.
 */
void Vibration_IRQ_Handler(VibrationSensor_t *sensor)
{
    if (sensor == NULL) {
        return;
    }
    
    uint32_t current_time = HAL_GetTick();
    
    /* Tetikleme bilgilerini güncelle */
    sensor->is_triggered = true;
    sensor->last_trigger_time = current_time;
    sensor->trigger_count++;
    
    #if DEBUG_ENABLE
    printf("[SW420 IRQ] Trigger #%lu at %lu ms\r\n", 
           sensor->trigger_count, current_time);
    #endif
}

/**
 * @brief SW-420 sensör durumunu sürekli kontrol eder (polling mode)
 * 
 * Interrupt kullanmak istemiyorsanız bu fonksiyonu kullanabilirsiniz.
 * Ana döngüde çağırılır.
 */
bool Vibration_Poll(VibrationSensor_t *sensor)
{
    if (sensor == NULL) {
        return false;
    }
    
    /* Pin durumunu oku */
    GPIO_PinState pin_state = HAL_GPIO_ReadPin(sensor->port, sensor->pin);
    
    /* Rising edge tespit et */
    static GPIO_PinState last_state = GPIO_PIN_RESET;
    bool triggered = false;
    
    if (pin_state == GPIO_PIN_SET && last_state == GPIO_PIN_RESET) {
        /* Rising edge - titreşim başladı */
        uint32_t current_time = HAL_GetTick();
        
        /* Debounce kontrolü */
        if (current_time - sensor->last_trigger_time >= VIBRATION_DEBOUNCE_TIME) {
            sensor->is_triggered = true;
            sensor->last_trigger_time = current_time;
            sensor->trigger_count++;
            triggered = true;
            
            #if DEBUG_ENABLE
            printf("[SW420 POLL] Vibration detected\r\n");
            #endif
        }
    }
    
    last_state = pin_state;
    return triggered;
}

/**
 * @brief SW-420 sensör istatistiklerini yazdırır
 */
void Vibration_Print_Stats(VibrationSensor_t *sensor)
{
    if (sensor == NULL) {
        return;
    }
    
    printf("\r\n[SW420 Statistics]\r\n");
    printf("  Total Triggers: %lu\r\n", sensor->trigger_count);
    printf("  Last Trigger: %lu ms ago\r\n", 
           HAL_GetTick() - sensor->last_trigger_time);
    printf("  Current State: %s\r\n", 
           sensor->is_triggered ? "TRIGGERED" : "IDLE");
    printf("  Debounce Active: %s\r\n", 
           sensor->debounce_active ? "YES" : "NO");
    printf("\r\n");
}

/**
 * @brief SW-420 hassasiyet testi yapar
 * 
 * Potansiyometre ayarı için test fonksiyonu.
 * Sensörü hafifçe sallayın ve tepkiyi gözlemleyin.
 */
void Vibration_Sensitivity_Test(VibrationSensor_t *sensor, uint32_t duration_ms)
{
    if (sensor == NULL) {
        return;
    }
    
    printf("\r\n[SW420 Sensitivity Test]\r\n");
    printf("Duration: %lu ms\r\n", duration_ms);
    printf("Tap or shake the sensor...\r\n\r\n");
    
    uint32_t start_time = HAL_GetTick();
    uint32_t last_print_time = start_time;
    uint32_t initial_count = sensor->trigger_count;
    
    /* Test süresi boyunca izle */
    while (HAL_GetTick() - start_time < duration_ms) {
        /* Her 100ms'de bir durum yazdır */
        if (HAL_GetTick() - last_print_time >= 100) {
            last_print_time = HAL_GetTick();
            
            GPIO_PinState pin_state = HAL_GPIO_ReadPin(sensor->port, sensor->pin);
            printf("[%5lu ms] Pin: %s | Triggers: %lu\r\n",
                   HAL_GetTick() - start_time,
                   pin_state == GPIO_PIN_SET ? "HIGH" : "LOW ",
                   sensor->trigger_count - initial_count);
        }
        
        HAL_Delay(10);
    }
    
    printf("\r\n[Test Complete]\r\n");
    printf("Total triggers detected: %lu\r\n", 
           sensor->trigger_count - initial_count);
    printf("Average trigger rate: %.2f triggers/sec\r\n", 
           (float)(sensor->trigger_count - initial_count) / (duration_ms / 1000.0f));
    printf("\r\n");
}

/**
 * @brief SW-420 sensörü kalibre eder
 * 
 * Hassasiyet potansiyometresini ayarlamak için kullanılır.
 * Sensör hareketsiz durumda olmalı.
 */
SensorStatus_t Vibration_Calibrate(VibrationSensor_t *sensor)
{
    if (sensor == NULL) {
        return SENSOR_ERROR;
    }
    
    printf("\r\n[SW420 Calibration]\r\n");
    printf("Place sensor on stable surface...\r\n");
    printf("Checking for false triggers...\r\n");
    
    /* 5 saniye boyunca hareketsiz durumda yanlış tetikleme kontrolü */
    uint32_t false_trigger_count = 0;
    uint32_t start_time = HAL_GetTick();
    uint32_t initial_count = sensor->trigger_count;
    
    while (HAL_GetTick() - start_time < 5000) {
        HAL_Delay(100);
    }
    
    false_trigger_count = sensor->trigger_count - initial_count;
    
    if (false_trigger_count > 0) {
        printf("[WARNING] Detected %lu false triggers!\r\n", false_trigger_count);
        printf("-> Increase sensitivity threshold (turn potentiometer clockwise)\r\n");
        return SENSOR_ERROR;
    }
    
    printf("[OK] No false triggers detected\r\n");
    printf("Now test with light taps...\r\n");
    
    /* 5 saniye boyunca hafif vuruşlara karşı tepki kontrolü */
    uint32_t tap_start_time = HAL_GetTick();
    initial_count = sensor->trigger_count;
    
    printf("Tap the sensor 3 times...\r\n");
    
    while (HAL_GetTick() - tap_start_time < 10000) {
        HAL_Delay(100);
        
        if (sensor->trigger_count - initial_count >= 3) {
            printf("[OK] Sensor responding to taps\r\n");
            printf("Calibration successful!\r\n\r\n");
            return SENSOR_OK;
        }
    }
    
    printf("[WARNING] Sensor not responding to taps\r\n");
    printf("-> Decrease sensitivity threshold (turn potentiometer counter-clockwise)\r\n\r\n");
    
    return SENSOR_ERROR;
}


