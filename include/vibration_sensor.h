/**
 * @file vibration_sensor.h
 * @brief Titreşim Sensörü (SW-420) Sürücü Başlık Dosyası
 * @date 2025-12-17
 */

#ifndef VIBRATION_SENSOR_H
#define VIBRATION_SENSOR_H

#include "system_config.h"

/* ========== TİP TANIMLARI ========== */
typedef struct {
    GPIO_TypeDef *port;
    uint16_t pin;
    uint32_t last_trigger_time;
    uint32_t trigger_count;
    bool is_triggered;
    bool debounce_active;
} VibrationSensor_t;

/* ========== FONKSİYON PROTOTİPLERİ ========== */

/**
 * @brief Titreşim sensörünü başlatır
 * @param sensor Titreşim sensörü yapısı pointer'ı
 * @param port GPIO port
 * @param pin GPIO pin
 * @return SensorStatus_t durum kodu
 */
SensorStatus_t Vibration_Init(VibrationSensor_t *sensor, GPIO_TypeDef *port, uint16_t pin);

/**
 * @brief Interrupt'ı aktif eder
 * @param sensor Titreşim sensörü yapısı pointer'ı
 */
void Vibration_Enable_Interrupt(VibrationSensor_t *sensor);

/**
 * @brief Interrupt'ı devre dışı bırakır
 * @param sensor Titreşim sensörü yapısı pointer'ı
 */
void Vibration_Disable_Interrupt(VibrationSensor_t *sensor);

/**
 * @brief Sensör durumunu okur
 * @param sensor Titreşim sensörü yapısı pointer'ı
 * @return true tetiklendi, false tetiklenmedi
 */
bool Vibration_Is_Triggered(VibrationSensor_t *sensor);

/**
 * @brief Tetikleme flagını temizler
 * @param sensor Titreşim sensörü yapısı pointer'ı
 */
void Vibration_Clear_Flag(VibrationSensor_t *sensor);

/**
 * @brief Tetikleme sayacını okur
 * @param sensor Titreşim sensörü yapısı pointer'ı
 * @return uint32_t toplam tetikleme sayısı
 */
uint32_t Vibration_Get_Trigger_Count(VibrationSensor_t *sensor);

/**
 * @brief Tetikleme sayacını sıfırlar
 * @param sensor Titreşim sensörü yapısı pointer'ı
 */
void Vibration_Reset_Counter(VibrationSensor_t *sensor);

/**
 * @brief Son tetikleme zamanını okur
 * @param sensor Titreşim sensörü yapısı pointer'ı
 * @return uint32_t son tetikleme zamanı (ms)
 */
uint32_t Vibration_Get_Last_Trigger_Time(VibrationSensor_t *sensor);

/**
 * @brief Debounce işlemi gerçekleştirir
 * @param sensor Titreşim sensörü yapısı pointer'ı
 * @return true geçerli tetikleme, false sahte tetikleme
 */
bool Vibration_Debounce(VibrationSensor_t *sensor);

/**
 * @brief Interrupt handler callback
 * @param sensor Titreşim sensörü yapısı pointer'ı
 * @note Bu fonksiyon HAL_GPIO_EXTI_Callback içinden çağrılmalı
 */
void Vibration_IRQ_Handler(VibrationSensor_t *sensor);

/**
 * @brief SW-420 sensör durumunu polling ile kontrol eder
 * @param sensor Titreşim sensörü yapısı pointer'ı
 * @return true tetiklendi, false tetiklenmedi
 * @note Interrupt kullanmak istemiyorsanız bu fonksiyonu kullanın
 */
bool Vibration_Poll(VibrationSensor_t *sensor);

/**
 * @brief SW-420 sensör istatistiklerini yazdırır
 * @param sensor Titreşim sensörü yapısı pointer'ı
 */
void Vibration_Print_Stats(VibrationSensor_t *sensor);

/**
 * @brief SW-420 hassasiyet testi yapar
 * @param sensor Titreşim sensörü yapısı pointer'ı
 * @param duration_ms Test süresi (ms)
 * @note Potansiyometre ayarı için kullanın
 */
void Vibration_Sensitivity_Test(VibrationSensor_t *sensor, uint32_t duration_ms);

/**
 * @brief SW-420 sensörünü kalibre eder
 * @param sensor Titreşim sensörü yapısı pointer'ı
 * @return SensorStatus_t durum kodu
 * @note Sensör hareketsiz yüzeyde olmalı
 */
SensorStatus_t Vibration_Calibrate(VibrationSensor_t *sensor);

#endif // VIBRATION_SENSOR_H
