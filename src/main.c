/**
 * @file main.c
 * @brief Güvenli Kask Projesi - Ana Program
 * @date 2026-01-01
 * 
 * Nucleo L476RG + MPU6050 + SW420 + HC-05 Bluetooth
 * Kaza algılama ve Bluetooth bildirim sistemi
 */

#include "main.h"
#include "system_config.h"
#include "mpu6050.h"
#include "vibration_sensor.h"
#include "crash_detection.h"
#include "bluetooth_module.h"
#include <stdio.h>
#include <string.h>

/* ========== GLOBAL DEĞİŞKENLER ========== */
// Peripheral handle'ları
I2C_HandleTypeDef hi2c1;
UART_HandleTypeDef huart1;
UART_HandleTypeDef huart2;

// Sensör ve modül yapıları
MPU6050_t mpu6050;
VibrationSensor_t vibration_sensor;
BluetoothModule_t bluetooth;
CrashDetector_t crash_detector;

// Sistem durumu
SystemState_t system_state = SYSTEM_STATE_INIT;
SensorData_t sensor_data;
CrashEvent_t crash_event;
CrashThresholds_t crash_thresholds;

// Zamanlayıcılar
uint32_t last_sensor_read_time = 0;
uint32_t last_status_send_time = 0;
uint32_t last_led_toggle_time = 0;

// Flagler
volatile bool vibration_triggered = false;
bool system_initialized = false;

/* ========== FONKSİYON PROTOTİPLERİ ========== */
void SystemClock_Config(void);
void GPIO_Init(void);
void I2C1_Init(void);
void USART1_UART_Init(void);
void USART2_UART_Init(void);
void Error_Handler(void);
static void I2C1_Scan(void);
static void I2C1_Print_Line_Levels(const char *tag);
void System_Init_All(void);
void System_Main_Loop(void);
void Process_Crash_Event(void);
void Send_Status_Data(void);
char* Create_JSON_Packet(SensorData_t *data, CrashEvent_t *event);

/* ========== INTERRUPT CALLBACK'LERİ ========== */
/**
 * @brief External interrupt callback (Titreşim sensörü)
 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == VIBRATION_PIN) {
        // Debounce kontrolü (NOT: last_trigger_time sadece kabul edilen tetiklerde güncellenmeli)
        if (Vibration_Debounce(&vibration_sensor)) {
            // Kabul edilen tetikleme: sayaç/son zaman güncelle
            Vibration_IRQ_Handler(&vibration_sensor);
            vibration_triggered = true;
            
            // İzleme modunu başlat
            if (system_state == SYSTEM_STATE_IDLE) {
                system_state = SYSTEM_STATE_MONITORING;
                Crash_Start_Monitoring(&crash_detector);
                
                #if DEBUG_ENABLE
                printf("[VIBRATION] Triggered! Starting monitoring...\r\n");
                #endif
            }
        }
    }
}

// UART callback - gerekirse eklenebilir

/* ========== ANA PROGRAM ========== */
int main(void)
{
    /* HAL kütüphanesini başlat */
    HAL_Init();
    
    /* System clock'u yapılandır */
    SystemClock_Config();
    
    /* Tüm sistemi başlat */
    System_Init_All();
    
    /* Ana döngü */
    while (1) {
        System_Main_Loop();
    }
}

/**
 * @brief Tüm sistem bileşenlerini başlatır
 */
void System_Init_All(void)
{
    SensorStatus_t status;

    /* Peripheral'leri başlat */
    GPIO_Init();
    USART2_UART_Init();

    printf("\r\n");
    printf("========================================\r\n");
    printf("  Güvenli Kask Projesi v%s\r\n", FIRMWARE_VERSION);
    printf("  Nucleo L476RG + MPU6050 + Bluetooth\r\n");
    printf("========================================\r\n\r\n");
    printf("[INIT] Initializing peripherals...\r\n");

    I2C1_Init();
    I2C1_Scan();
    USART1_UART_Init();
    
    /* MPU6050 başlat */
    printf("[INIT] Initializing MPU6050...\r\n");
    status = MPU6050_Init(&mpu6050, &hi2c1, MPU6050_I2C_ADDR << 1);
    if (status != SENSOR_OK) {
        printf("[ERROR] MPU6050 initialization failed!\r\n");
        Error_Handler();
    }
    
    /* MPU6050 yapılandır */
    status = MPU6050_Config(&mpu6050, MPU6050_ACCEL_RANGE, 
                            MPU6050_GYRO_RANGE, MPU6050_DLPF_CFG);
    if (status != SENSOR_OK) {
        printf("[ERROR] MPU6050 configuration failed!\r\n");
        Error_Handler();
    }
    
    printf("[INIT] MPU6050 OK - Calibrating...\r\n");
    status = MPU6050_Calibrate(&mpu6050);
    if (status != SENSOR_OK) {
        printf("[WARN] MPU6050 calibration failed, using defaults\r\n");
    } else {
        printf("[INIT] MPU6050 calibration complete\r\n");
    }
    
    /* Titreşim sensörü başlat */
    printf("[INIT] Initializing vibration sensor...\r\n");
    status = Vibration_Init(&vibration_sensor, VIBRATION_PORT, VIBRATION_PIN);
    if (status != SENSOR_OK) {
        printf("[ERROR] Vibration sensor initialization failed!\r\n");
        Error_Handler();
    }
    Vibration_Enable_Interrupt(&vibration_sensor);
    printf("[INIT] Vibration sensor OK\r\n");
    
    /* Kaza algılama sistemi başlat */
    printf("[INIT] Initializing crash detection...\r\n");
    status = Crash_Detection_Init(&crash_detector);
    if (status != SENSOR_OK) {
        printf("[ERROR] Crash detection initialization failed!\r\n");
        Error_Handler();
    }
    
    Crash_Load_Default_Thresholds(&crash_thresholds);
    Crash_Set_Thresholds(&crash_detector, &crash_thresholds);
    printf("[INIT] Crash detection OK\r\n");
    
    /* Bluetooth modülü başlat */
    printf("[INIT] Initializing Bluetooth module...\r\n");
    if (BT_Init(&bluetooth, &huart1) != BT_OK) {
        printf("[ERROR] Bluetooth initialization failed!\r\n");
        Error_Handler();
    }
    printf("[INIT] Bluetooth module OK\r\n");
    BT_SendString(&bluetooth, "\r\n=== Kaza Algılama Sistemi Başlatıldı ===\r\n");
    
    /* Sistem hazır */
    system_state = SYSTEM_STATE_IDLE;
    system_initialized = true;
    
    printf("\r\n[SYSTEM] Initialization complete!\r\n");
    printf("[SYSTEM] Waiting for crash events...\r\n\r\n");
}

static void I2C1_Scan(void)
{
    printf("[I2C] Scan start (I2C1 on PB8/PB9)\r\n");
    I2C1_Print_Line_Levels("before-scan");

    uint8_t found_count = 0;
    for (uint8_t addr7 = 0x08; addr7 <= 0x77; addr7++) {
        if (HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)(addr7 << 1), 3, 50) == HAL_OK) {
            printf("[I2C] Found device at 0x%02X\r\n", addr7);
            found_count++;
        }
    }

    if (found_count == 0) {
        printf("[I2C] No devices found. Check VCC/GND/SDA/SCL, pull-ups, and AD0.\r\n");
        printf("[I2C] Expected MPU6050 at 0x68 (AD0=GND) or 0x69 (AD0=VCC)\r\n");
    }

    printf("[I2C] Scan done\r\n");
}

static void I2C1_Print_Line_Levels(const char *tag)
{
    GPIO_PinState scl = HAL_GPIO_ReadPin(GPIOB, MPU6050_I2C_SCL_PIN);
    GPIO_PinState sda = HAL_GPIO_ReadPin(GPIOB, MPU6050_I2C_SDA_PIN);
    printf("[I2C] Lines(%s): SCL=%d SDA=%d\r\n", tag, (int)scl, (int)sda);
}

/**
 * @brief Ana sistem döngüsü
 */
void System_Main_Loop(void)
{
    uint32_t current_time = HAL_GetTick();
    CrashDetectionStatus_t crash_status;
    
    /* Sistem durumuna göre işlem yap */
    switch (system_state) {
        case SYSTEM_STATE_IDLE:
            /* Düşük güç modu - Sadece titreşim sensörü aktif */
            
            /* Periyodik sensör verisi gönder (debug) */
            if (current_time - last_status_send_time >= 1000) {
                if (MPU6050_Read_All(&mpu6050, &sensor_data) == SENSOR_OK) {
                    BT_SendSensorData(&bluetooth, &sensor_data);
                    last_status_send_time = current_time;
                }
            }
            
            HAL_Delay(MAIN_LOOP_DELAY);
            break;
            
        case SYSTEM_STATE_MONITORING:
            /* Titreşim tetiklendi - MPU6050'den veri oku */
            
            if (current_time - last_sensor_read_time >= 10) {  // 100Hz sampling
                last_sensor_read_time = current_time;
                
                /* Sensör verisini oku */
                if (MPU6050_Read_All(&mpu6050, &sensor_data) == SENSOR_OK) {
                    sensor_data.vibration_triggered = vibration_triggered;
                    sensor_data.timestamp = current_time;
                    
                    /* Kaza analizi yap */
                    crash_status = Crash_Analyze(&crash_detector, &sensor_data, &crash_event);
                    
                    #if DEBUG_SENSOR_RAW_DATA
                    printf("Accel: %.2f, %.2f, %.2f | Mag: %.2f g\r\n",
                           sensor_data.accel.x, sensor_data.accel.y, sensor_data.accel.z,
                           sensor_data.accel_magnitude);
                    #endif
                    
                    /* Kaza onaylandı mı? */
                    if (crash_status == CRASH_CONFIRMED) {
                        system_state = SYSTEM_STATE_CRASH_DETECTED;
                        printf("\r\n[!] CRASH DETECTED!\r\n");
                        Crash_Print_Event(&crash_event);
                    }
                }
            }
            
            /* İzleme süresi doldu mu? */
            if (current_time - crash_detector.monitoring_start_time > MONITORING_DURATION) {
                printf("[MONITOR] Timeout - returning to IDLE\r\n");
                system_state = SYSTEM_STATE_IDLE;
                Crash_Stop_Monitoring(&crash_detector);
                vibration_triggered = false;
                Vibration_Clear_Flag(&vibration_sensor);
            }
            break;
            
        case SYSTEM_STATE_CRASH_DETECTED:
            /* Kaza algılandı - Acil işlemler */
            Process_Crash_Event();
            
            /* Veri gönder */
            system_state = SYSTEM_STATE_SENDING_DATA;
            break;
            
        case SYSTEM_STATE_SENDING_DATA:
            /* Bluetooth üzerinden veri gönder */
            printf("[BT] Sending crash data...\r\n");
            
            BT_SendString(&bluetooth, "\r\n!!! KAZA ALARMİ !!!\r\n");
            BT_SendCrashEvent(&bluetooth, &crash_event);
            BT_SendCrashEventBinary(&bluetooth, &crash_event, &sensor_data);
            
            printf("[BT] Data sent!\r\n");
            
            /* IDLE'a dön */
            system_state = SYSTEM_STATE_IDLE;
            Crash_Reset(&crash_detector);
            vibration_triggered = false;
            Vibration_Clear_Flag(&vibration_sensor);
            
            printf("\r\n[SYSTEM] Ready for next event\r\n\r\n");
            break;
            
        case SYSTEM_STATE_ERROR:
            /* Hata durumu */
            HAL_Delay(200);
            break;
            
        default:
            system_state = SYSTEM_STATE_IDLE;
            break;
    }
}

/**
 * @brief Kaza olayını işler
 */
void Process_Crash_Event(void)
{
    printf("\r\n");
    printf("========================================\r\n");
    printf("       CRASH EVENT DETECTED!           \r\n");
    printf("========================================\r\n");
    printf("Device ID: %s\r\n", DEVICE_ID);
    printf("Crash Type: %s\r\n", crash_event.crash_type);
    printf("Impact Force: %.2f g\r\n", crash_event.impact_force);
    printf("Max Rotation: %.2f deg/s\r\n", crash_event.max_rotation);
    printf("Timestamp: %lu ms\r\n", crash_event.detection_time);
    printf("========================================\r\n");
    printf("\r\n");
}

/* ========== PERIPHERAL BAŞLATMA FONKSİYONLARI ========== */

/**
 * @brief System Clock yapılandırması - 80MHz
 */
void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    /* MSI oscillator yapılandırması */
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_MSI;
    RCC_OscInitStruct.MSIState = RCC_MSI_ON;
    RCC_OscInitStruct.MSICalibrationValue = 0;
    RCC_OscInitStruct.MSIClockRange = RCC_MSIRANGE_6;  // 4MHz
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_MSI;
    RCC_OscInitStruct.PLL.PLLM = 1;
    RCC_OscInitStruct.PLL.PLLN = 40;  // 4MHz * 40 = 160MHz
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV7;
    RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
    RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;  // 160MHz / 2 = 80MHz

    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
        Error_Handler();
    }

    /* CPU, AHB, APB clock'larını yapılandır */
    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;   // 80MHz
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;    // 80MHz
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;    // 80MHz

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK) {
        Error_Handler();
    }
}

/**
 * @brief GPIO başlatma
 */
void GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    /* GPIO clock'larını aç */
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    /* LED pinleri - DEVRE DIŞI */
    // (İstenirse burada LED pinleri konfigüre edilebilir)

    /* Titreşim sensörü - Input with interrupt */
    GPIO_InitStruct.Pin = VIBRATION_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;  // Rising edge trigger
    GPIO_InitStruct.Pull = GPIO_PULLDOWN;
    HAL_GPIO_Init(VIBRATION_PORT, &GPIO_InitStruct);

    HAL_NVIC_SetPriority(VIBRATION_EXTI_IRQn, 2, 0);
    HAL_NVIC_EnableIRQ(VIBRATION_EXTI_IRQn);
}

/**
 * @brief I2C1 başlatma (MPU6050)
 */
void I2C1_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* I2C1 clock'unu aç */
    __HAL_RCC_I2C1_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* I2C1 GPIO yapılandırması
       PB8 -> I2C1_SCL
       PB9 -> I2C1_SDA */
    GPIO_InitStruct.Pin = MPU6050_I2C_SCL_PIN | MPU6050_I2C_SDA_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_OD;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF4_I2C1;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    /* I2C yapılandırması */
    hi2c1.Instance = I2C1;
    // Daha toleranslı olsun diye 100kHz seçildi (80MHz SYSCLK)
    // Not: Bu değer pratikte kablo/pull-up sorunlarında 400kHz'e göre daha stabil.
    hi2c1.Init.Timing = 0x30A0A7FB;  // ~100kHz @ 80MHz
    hi2c1.Init.OwnAddress1 = 0;
    hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c1.Init.OwnAddress2 = 0;
    hi2c1.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
    hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;

    if (HAL_I2C_Init(&hi2c1) != HAL_OK) {
        Error_Handler();
    }

    /* Analog filter */
    if (HAL_I2CEx_ConfigAnalogFilter(&hi2c1, I2C_ANALOGFILTER_ENABLE) != HAL_OK) {
        Error_Handler();
    }

    /* Digital filter */
    if (HAL_I2CEx_ConfigDigitalFilter(&hi2c1, 0) != HAL_OK) {
        Error_Handler();
    }
}

/**
 * @brief USART2 başlatma (WiFi + Debug)
 */
void USART2_UART_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* USART2 clock'unu aç */
    __HAL_RCC_USART2_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    /* USART2 GPIO yapılandırması
       PA2 -> USART2_TX
       PA3 -> USART2_RX */
    GPIO_InitStruct.Pin = WIFI_UART_TX_PIN | WIFI_UART_RX_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* UART yapılandırması */
    huart2.Instance = USART2;
    huart2.Init.BaudRate = WIFI_UART_BAUDRATE;
    huart2.Init.WordLength = UART_WORDLENGTH_8B;
    huart2.Init.StopBits = UART_STOPBITS_1;
    huart2.Init.Parity = UART_PARITY_NONE;
    huart2.Init.Mode = UART_MODE_TX_RX;
    huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart2.Init.OverSampling = UART_OVERSAMPLING_16;
    huart2.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
    huart2.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;

    if (HAL_UART_Init(&huart2) != HAL_OK) {
        Error_Handler();
    }

    /* UART interrupt */
    HAL_NVIC_SetPriority(USART2_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
}

/**
 * @brief USART1 başlatma (HC-05 Bluetooth)
 * PA9  (D8) -> USART1_TX
 * PA10 (D2) -> USART1_RX
 */
void USART1_UART_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_USART1_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    GPIO_InitStruct.Pin = GPIO_PIN_9 | GPIO_PIN_10;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART1;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    huart1.Instance = USART1;
    huart1.Init.BaudRate = BT_UART_BAUDRATE;
    huart1.Init.WordLength = UART_WORDLENGTH_8B;
    huart1.Init.StopBits = UART_STOPBITS_1;
    huart1.Init.Parity = UART_PARITY_NONE;
    huart1.Init.Mode = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;
    huart1.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
    huart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;

    if (HAL_UART_Init(&huart1) != HAL_OK) {
        Error_Handler();
    }
}

/**
 * @brief Printf için retarget (UART2 üzerinden)
 */
int _write(int file, char *ptr, int len)
{
    HAL_UART_Transmit(&huart2, (uint8_t*)ptr, len, HAL_MAX_DELAY);
    return len;
}

/**
 * @brief Hata handler
 */
void Error_Handler(void)
{
    __disable_irq();
    while (1) {
        HAL_Delay(100);
    }
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
    printf("Assert failed: file %s line %lu\r\n", file, line);
    Error_Handler();
}
#endif
