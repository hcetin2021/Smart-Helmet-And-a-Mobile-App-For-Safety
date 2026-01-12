/**
 * @file mpu6050.h
 * @brief MPU6050 İvme ve Gyro Sensörü Sürücü Başlık Dosyası
 * @date 2025-12-17
 */

#ifndef MPU6050_H
#define MPU6050_H

#include "system_config.h"

/* ========== MPU6050 REGISTER ADRESleri ========== */
#define MPU6050_REG_WHO_AM_I        0x75
#define MPU6050_REG_PWR_MGMT_1      0x6B
#define MPU6050_REG_PWR_MGMT_2      0x6C
#define MPU6050_REG_SMPLRT_DIV      0x19
#define MPU6050_REG_CONFIG          0x1A
#define MPU6050_REG_GYRO_CONFIG     0x1B
#define MPU6050_REG_ACCEL_CONFIG    0x1C
#define MPU6050_REG_INT_ENABLE      0x38
#define MPU6050_REG_INT_STATUS      0x3A
#define MPU6050_REG_ACCEL_XOUT_H    0x3B
#define MPU6050_REG_TEMP_OUT_H      0x41
#define MPU6050_REG_GYRO_XOUT_H     0x43
#define MPU6050_REG_SIGNAL_PATH_RESET 0x68
#define MPU6050_REG_USER_CTRL       0x6A

/* ========== MPU6050 DEGER TANIMLARI ========== */
#define MPU6050_WHO_AM_I_VALUE      0x68

// Power Management değerleri
#define MPU6050_CLOCK_PLL_XGYRO     0x01
#define MPU6050_SLEEP               0x40
#define MPU6050_TEMP_DIS            0x08

// Accelerometer ölçüm aralıkları
#define MPU6050_ACCEL_FS_2G         0x00
#define MPU6050_ACCEL_FS_4G         0x08
#define MPU6050_ACCEL_FS_8G         0x10
#define MPU6050_ACCEL_FS_16G        0x18

// Gyroscope ölçüm aralıkları
#define MPU6050_GYRO_FS_250         0x00
#define MPU6050_GYRO_FS_500         0x08
#define MPU6050_GYRO_FS_1000        0x10
#define MPU6050_GYRO_FS_2000        0x18

// Digital Low Pass Filter (DLPF) ayarları
#define MPU6050_DLPF_BW_260         0x00
#define MPU6050_DLPF_BW_184         0x01
#define MPU6050_DLPF_BW_94          0x02
#define MPU6050_DLPF_BW_44          0x03
#define MPU6050_DLPF_BW_21          0x04
#define MPU6050_DLPF_BW_10          0x05
#define MPU6050_DLPF_BW_5           0x06

/* ========== KALIBRASYON YAPILANDIRMASI ========== */
#define MPU6050_CALIB_SAMPLES       1000    // Kalibrasyon örnek sayısı
#define MPU6050_CALIB_DELAY         2       // Örnekler arası gecikme (ms)

/* ========== TİP TANIMLARI ========== */
typedef struct {
    float x_offset;
    float y_offset;
    float z_offset;
} MPU6050_Offset_t;

typedef struct {
    I2C_HandleTypeDef *hi2c;
    uint8_t address;
    uint16_t accel_range;        // 2, 4, 8, 16 (g)
    uint16_t gyro_range;         // 250, 500, 1000, 2000 (°/s)
    float accel_scale;
    float gyro_scale;
    MPU6050_Offset_t accel_offset;
    MPU6050_Offset_t gyro_offset;
    bool is_initialized;
    bool is_calibrated;
} MPU6050_t;

/* ========== FONKSİYON PROTOTİPLERİ ========== */

/**
 * @brief MPU6050 sensörünü başlatır
 * @param mpu MPU6050 yapısı pointer'ı
 * @param hi2c I2C handle pointer'ı
 * @param addr I2C cihaz adresi (0x68 veya 0x69)
 * @return SensorStatus_t durum kodu
 */
SensorStatus_t MPU6050_Init(MPU6050_t *mpu, I2C_HandleTypeDef *hi2c, uint8_t addr);

/**
 * @brief MPU6050 sensörünü yapılandırır
 * @param mpu MPU6050 yapısı pointer'ı
 * @param accel_range İvme ölçüm aralığı (2, 4, 8, 16)
 * @param gyro_range Gyro ölçüm aralığı (250, 500, 1000, 2000)
 * @param dlpf Digital low-pass filter ayarı
 * @return SensorStatus_t durum kodu
 */
SensorStatus_t MPU6050_Config(MPU6050_t *mpu, uint16_t accel_range, 
                              uint16_t gyro_range, uint8_t dlpf);

/**
 * @brief MPU6050 cihaz kimliğini kontrol eder
 * @param mpu MPU6050 yapısı pointer'ı
 * @return true cihaz tespit edildi, false tespit edilemedi
 */
bool MPU6050_Test_Connection(MPU6050_t *mpu);

/**
 * @brief Ham ivme verisini okur
 * @param mpu MPU6050 yapısı pointer'ı
 * @param accel Ham ivme verisi (x, y, z)
 * @return SensorStatus_t durum kodu
 */
SensorStatus_t MPU6050_Read_Accel_Raw(MPU6050_t *mpu, int16_t *accel);

/**
 * @brief Ham gyro verisini okur
 * @param mpu MPU6050 yapısı pointer'ı
 * @param gyro Ham gyro verisi (x, y, z)
 * @return SensorStatus_t durum kodu
 */
SensorStatus_t MPU6050_Read_Gyro_Raw(MPU6050_t *mpu, int16_t *gyro);

/**
 * @brief İvme verisini g cinsinden okur
 * @param mpu MPU6050 yapısı pointer'ı
 * @param accel İvme verisi (x, y, z) - g cinsinden
 * @return SensorStatus_t durum kodu
 */
SensorStatus_t MPU6050_Read_Accel(MPU6050_t *mpu, Vector3_t *accel);

/**
 * @brief Gyro verisini °/s cinsinden okur
 * @param mpu MPU6050 yapısı pointer'ı
 * @param gyro Gyro verisi (x, y, z) - °/s cinsinden
 * @return SensorStatus_t durum kodu
 */
SensorStatus_t MPU6050_Read_Gyro(MPU6050_t *mpu, Vector3_t *gyro);

/**
 * @brief Sıcaklık verisini okur
 * @param mpu MPU6050 yapısı pointer'ı
 * @param temp Sıcaklık değeri - °C cinsinden
 * @return SensorStatus_t durum kodu
 */
SensorStatus_t MPU6050_Read_Temperature(MPU6050_t *mpu, float *temp);

/**
 * @brief Tüm sensör verilerini okur
 * @param mpu MPU6050 yapısı pointer'ı
 * @param data Sensör verisi yapısı
 * @return SensorStatus_t durum kodu
 */
SensorStatus_t MPU6050_Read_All(MPU6050_t *mpu, SensorData_t *data);

/**
 * @brief MPU6050 sensörünü kalibre eder
 * @param mpu MPU6050 yapısı pointer'ı
 * @return SensorStatus_t durum kodu
 * @note Sensör hareketsiz yatay yüzeyde olmalı
 */
SensorStatus_t MPU6050_Calibrate(MPU6050_t *mpu);

/**
 * @brief Offset değerlerini manuel ayarlar
 * @param mpu MPU6050 yapısı pointer'ı
 * @param accel_offset İvme offset değerleri
 * @param gyro_offset Gyro offset değerleri
 */
void MPU6050_Set_Offsets(MPU6050_t *mpu, MPU6050_Offset_t accel_offset, 
                         MPU6050_Offset_t gyro_offset);

/**
 * @brief Offset değerlerini sıfırlar
 * @param mpu MPU6050 yapısı pointer'ı
 */
void MPU6050_Reset_Offsets(MPU6050_t *mpu);

/**
 * @brief MPU6050'yi sleep moduna alır
 * @param mpu MPU6050 yapısı pointer'ı
 */
void MPU6050_Sleep(MPU6050_t *mpu);

/**
 * @brief MPU6050'yi sleep modundan uyandırır
 * @param mpu MPU6050 yapısı pointer'ı
 */
void MPU6050_Wake(MPU6050_t *mpu);

/**
 * @brief MPU6050'yi reset eder
 * @param mpu MPU6050 yapısı pointer'ı
 */
void MPU6050_Reset(MPU6050_t *mpu);

/**
 * @brief İvme büyüklüğünü hesaplar
 * @param accel İvme vektörü
 * @return float Toplam ivme büyüklüğü (g)
 */
float MPU6050_Accel_Magnitude(Vector3_t accel);

/**
 * @brief Register okuma fonksiyonu
 * @param mpu MPU6050 yapısı pointer'ı
 * @param reg Register adresi
 * @param data Okunan veri
 * @return SensorStatus_t durum kodu
 */
SensorStatus_t MPU6050_Read_Register(MPU6050_t *mpu, uint8_t reg, uint8_t *data);

/**
 * @brief Register yazma fonksiyonu
 * @param mpu MPU6050 yapısı pointer'ı
 * @param reg Register adresi
 * @param data Yazılacak veri
 * @return SensorStatus_t durum kodu
 */
SensorStatus_t MPU6050_Write_Register(MPU6050_t *mpu, uint8_t reg, uint8_t data);

/**
 * @brief Çoklu register okuma fonksiyonu
 * @param mpu MPU6050 yapısı pointer'ı
 * @param reg Başlangıç register adresi
 * @param data Okunan veri buffer'ı
 * @param length Okunacak byte sayısı
 * @return SensorStatus_t durum kodu
 */
SensorStatus_t MPU6050_Read_Registers(MPU6050_t *mpu, uint8_t reg, 
                                      uint8_t *data, uint8_t length);

#endif // MPU6050_H
