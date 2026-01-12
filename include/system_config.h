/**
 * @file system_config.h
 * @brief Sistem yapılandırma ve pin tanımlamaları
 * @date 2025-12-17
 * 
 * Güvenli Kask Projesi - Nucleo L476RG
 * MPU6050 + Titreşim Sensörü + WiFi Modülü
 */

#ifndef SYSTEM_CONFIG_H
#define SYSTEM_CONFIG_H

#include "stm32l4xx_hal.h"
#include <stdint.h>
#include <stdbool.h>

/* ========== PIN TANIMLARI ========== */

// MPU6050 (I2C1)
#define MPU6050_I2C                 I2C1
#define MPU6050_I2C_SCL_PIN         GPIO_PIN_8   // PB8 (D15)
#define MPU6050_I2C_SCL_PORT        GPIOB
#define MPU6050_I2C_SDA_PIN         GPIO_PIN_9   // PB9 (D14)
#define MPU6050_I2C_SDA_PORT        GPIOB
// NOT: PA10 (D2) pratikte USART1_RX (HC-05) ile çakışabiliyor.
// MPU6050 INT kullanılmayacaksa boş bırakın.
#define MPU6050_INT_PIN             GPIO_PIN_0   // (kullanılmıyor)
#define MPU6050_INT_PORT            GPIOC

// Titreşim Sensörü (SW-420)
// SW-420 özellikleri:
// - Dijital çıkış (DO pin): Normal=LOW, Titreşim=HIGH
// - Hassasiyet ayarı: Potansiyometre ile (saat yönü=daha az hassas)
// - Çalışma voltajı: 3.3V - 5V
// - Tepki süresi: ~10ms
#define VIBRATION_PIN               GPIO_PIN_3   // PB3 (D3)
#define VIBRATION_PORT              GPIOB
#define VIBRATION_EXTI_IRQn         EXTI3_IRQn

// WiFi Modülü (ESP8266 - UART2)
#define WIFI_UART                   USART2
#define WIFI_UART_TX_PIN            GPIO_PIN_2   // PA2 (D1)
#define WIFI_UART_TX_PORT           GPIOA
#define WIFI_UART_RX_PIN            GPIO_PIN_3   // PA3 (D0)
#define WIFI_UART_RX_PORT           GPIOA
#define WIFI_ENABLE_PIN             GPIO_PIN_4   // PA4 (D7) - CH_PD/EN
#define WIFI_ENABLE_PORT            GPIOA
#define WIFI_RESET_PIN              GPIO_PIN_5   // PA5 (D13) - RST (opsiyonel)
#define WIFI_RESET_PORT             GPIOA



/* ========== I2C AYARLARI ========== */
#define MPU6050_I2C_ADDR            0x68         // AD0 = GND (veya 0x69 AD0=VCC)
#define I2C_TIMEOUT                 100          // ms
#define I2C_CLOCK_SPEED             400000       // 400kHz (Fast Mode)

/* ========== UART AYARLARI ========== */
#define WIFI_UART_BAUDRATE          115200
#define DEBUG_UART                  USART2       // ST-LINK VCP üzerinden debug
#define DEBUG_UART_BAUDRATE         115200
#define UART_TIMEOUT                1000         // ms

/* ========== MPU6050 AYARLARI ========== */
#define MPU6050_ACCEL_RANGE         8            // ±8g (2, 4, 8, 16)
#define MPU6050_GYRO_RANGE          500          // ±500 °/s (250, 500, 1000, 2000)
#define MPU6050_DLPF_CFG            3            // Digital Low Pass Filter (0-6)
#define MPU6050_SAMPLE_RATE         100          // Hz (1-1000)

/* ========== KAZA ALGILAMA PARAMETRELERİ ========== */
// İvme eşik değerleri (g cinsinden)
// TEST MODU: Sallama ile tetiklemeyi kolaylaştırmak için düşürüldü.
#define CRASH_THRESHOLD_HIGH        1.5f         // Yüksek darbe eşiği (test)
#define CRASH_THRESHOLD_MEDIUM      1.5f         // Orta darbe eşiği (test)
#define FREEFALL_THRESHOLD          0.5f         // Serbest düşüş eşiği

// Gyro eşik değerleri (°/s cinsinden)
#define GYRO_THRESHOLD_HIGH         300.0f       // Ani dönüş eşiği
#define GYRO_THRESHOLD_MEDIUM       150.0f       // Normal dönüş eşiği

// Zaman penceresi ayarları (ms)
#define CRASH_DETECTION_WINDOW      100          // Kaza teyit süresi
#define FREEFALL_MIN_DURATION       200          // Min serbest düşüş süresi
#define VIBRATION_DEBOUNCE_TIME     50           // Titreşim debounce süresi
#define MONITORING_DURATION         2000         // Tetikleme sonrası izleme süresi (test)

// Filtre ayarları
#define MOVING_AVERAGE_SAMPLES      10           // Hareketli ortalama örnek sayısı
#define CRASH_CONFIRM_COUNT         3            // Kaza onay sayısı

/* ========== WİFİ AYARLARI ========== */
#define WIFI_SSID                   "YourSSID"           // WiFi ağ adı
#define WIFI_PASSWORD               "YourPassword"       // WiFi şifresi
#define WIFI_SERVER_IP              "192.168.1.100"      // Server IP adresi
#define WIFI_SERVER_PORT            8080                 // Server port
#define WIFI_CONNECTION_TIMEOUT     10000                // ms
#define WIFI_RETRY_COUNT            3                    // Tekrar deneme sayısı

// Veri gönderim ayarları
#define WIFI_SEND_INTERVAL          1000                 // Normal veri gönderim aralığı (ms)
#define WIFI_EMERGENCY_INTERVAL     500                  // Acil durum gönderim aralığı (ms)

/* ========== CIHAZ BİLGİLERİ ========== */
#define DEVICE_ID                   "KASK_001"           // Cihaz kimliği
#define FIRMWARE_VERSION            "1.0.0"              // Yazılım versiyonu
#define HARDWARE_VERSION            "1.0"                // Donanım versiyonu

/* ========== GÜÇ YÖNETİMİ ========== */
#define POWER_SAVE_ENABLE           1                    // Güç tasarrufu modu
#define IDLE_TIMEOUT                30000                // Idle moda geçiş süresi (ms)
#define BATTERY_CHECK_INTERVAL      60000                // Batarya kontrol aralığı (ms)
#define LOW_BATTERY_THRESHOLD       20                   // Düşük batarya eşiği (%)

/* ========== SİSTEM SABİTLERİ ========== */
#define SYSTEM_CLOCK_FREQ           80000000             // 80 MHz
#define TICK_FREQUENCY              1000                 // 1ms tick
#define MAIN_LOOP_DELAY             10                   // Ana döngü gecikmesi (ms)

// Buffer boyutları
#define UART_RX_BUFFER_SIZE         512
#define UART_TX_BUFFER_SIZE         512
#define JSON_BUFFER_SIZE            512
#define SENSOR_DATA_BUFFER_SIZE     100

/* ========== DEBUG AYARLARI ========== */
#define DEBUG_ENABLE                1                    // Debug mesajları
#define DEBUG_SENSOR_RAW_DATA       0                    // Ham sensör verisi
#define DEBUG_CRASH_ALGORITHM       1                    // Kaza algoritması debug
#define DEBUG_WIFI_COMMANDS         1                    // WiFi komutları debug

/* ========== TİP TANIMLARI ========== */
typedef enum {
    SYSTEM_STATE_INIT,
    SYSTEM_STATE_IDLE,
    SYSTEM_STATE_MONITORING,
    SYSTEM_STATE_ALERT,
    SYSTEM_STATE_CRASH_DETECTED,
    SYSTEM_STATE_SENDING_DATA,
    SYSTEM_STATE_ERROR,
    SYSTEM_STATE_LOW_POWER
} SystemState_t;

typedef enum {
    SENSOR_OK,
    SENSOR_ERROR,
    SENSOR_NOT_READY,
    SENSOR_CALIBRATING
} SensorStatus_t;

typedef struct {
    float x;
    float y;
    float z;
} Vector3_t;

typedef struct {
    Vector3_t accel;           // İvme (g)
    Vector3_t gyro;            // Açısal hız (°/s)
    float temperature;         // Sıcaklık (°C)
    float accel_magnitude;     // Toplam ivme büyüklüğü
    uint32_t timestamp;        // Zaman damgası (ms)
    bool vibration_triggered;  // Titreşim sensörü durumu
} SensorData_t;

typedef struct {
    bool crash_detected;
    float impact_force;        // g cinsinden
    float max_rotation;        // °/s cinsinden
    uint32_t detection_time;
    char crash_type[32];       // "IMPACT", "FALL", "COLLISION"
} CrashEvent_t;

/* ========== MAKROLAR ========== */
#define WIFI_ENABLE()           HAL_GPIO_WritePin(WIFI_ENABLE_PORT, WIFI_ENABLE_PIN, GPIO_PIN_SET)
#define WIFI_DISABLE()          HAL_GPIO_WritePin(WIFI_ENABLE_PORT, WIFI_ENABLE_PIN, GPIO_PIN_RESET)

// Debug print makrosu
#if DEBUG_ENABLE
    #define DEBUG_PRINT(fmt, ...) printf(fmt, ##__VA_ARGS__)
#else
    #define DEBUG_PRINT(fmt, ...)
#endif

/* ========== FONKSİYON PROTOTİPLERİ ========== */
void System_Clock_Config(void);
void GPIO_Init_All(void);
void Error_Handler(void);
uint32_t Get_Tick(void);

#endif // SYSTEM_CONFIG_H
