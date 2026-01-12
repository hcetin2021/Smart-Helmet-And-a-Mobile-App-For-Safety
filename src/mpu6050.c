/**
 * @file mpu6050.c
 * @brief MPU6050 İvme ve Gyro Sensörü Sürücü İmplementasyonu
 * @date 2025-12-17
 * 
 * MPU6050: 6-axis Motion Tracking Device
 * - 3-axis Accelerometer (±2/4/8/16g)
 * - 3-axis Gyroscope (±250/500/1000/2000 °/s)
 * - I2C interface (400kHz Fast Mode)
 * - Digital Motion Processor (DMP) - Kullanılmıyor
 */

#include "mpu6050.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

/* ========== ÖZEL YARDIMCI FONKSİYONLAR ========== */

/**
 * @brief Register okuma fonksiyonu
 */
SensorStatus_t MPU6050_Read_Register(MPU6050_t *mpu, uint8_t reg, uint8_t *data)
{
    if (mpu == NULL || data == NULL) {
        return SENSOR_ERROR;
    }
    
    HAL_StatusTypeDef status = HAL_I2C_Mem_Read(mpu->hi2c, mpu->address, 
                                                reg, I2C_MEMADD_SIZE_8BIT,
                                                data, 1, I2C_TIMEOUT);
    
    return (status == HAL_OK) ? SENSOR_OK : SENSOR_ERROR;
}

/**
 * @brief Register yazma fonksiyonu
 */
SensorStatus_t MPU6050_Write_Register(MPU6050_t *mpu, uint8_t reg, uint8_t data)
{
    if (mpu == NULL) {
        return SENSOR_ERROR;
    }
    
    HAL_StatusTypeDef status = HAL_I2C_Mem_Write(mpu->hi2c, mpu->address,
                                                 reg, I2C_MEMADD_SIZE_8BIT,
                                                 &data, 1, I2C_TIMEOUT);
    
    return (status == HAL_OK) ? SENSOR_OK : SENSOR_ERROR;
}

/**
 * @brief Çoklu register okuma fonksiyonu
 */
SensorStatus_t MPU6050_Read_Registers(MPU6050_t *mpu, uint8_t reg, 
                                      uint8_t *data, uint8_t length)
{
    if (mpu == NULL || data == NULL) {
        return SENSOR_ERROR;
    }
    
    HAL_StatusTypeDef status = HAL_I2C_Mem_Read(mpu->hi2c, mpu->address,
                                                reg, I2C_MEMADD_SIZE_8BIT,
                                                data, length, I2C_TIMEOUT);
    
    return (status == HAL_OK) ? SENSOR_OK : SENSOR_ERROR;
}

/**
 * @brief Scale faktörlerini hesaplar
 */
static void MPU6050_Calculate_Scale_Factors(MPU6050_t *mpu)
{
    // Accelerometer scale factor (LSB/g)
    switch (mpu->accel_range) {
        case 2:  mpu->accel_scale = 16384.0f; break;
        case 4:  mpu->accel_scale = 8192.0f;  break;
        case 8:  mpu->accel_scale = 4096.0f;  break;
        case 16: mpu->accel_scale = 2048.0f;  break;
        default: mpu->accel_scale = 4096.0f;  // Default 8g
    }
    
    // Gyroscope scale factor (LSB/(°/s))
    switch (mpu->gyro_range) {
        case 250:  mpu->gyro_scale = 131.0f;   break;
        case 500:  mpu->gyro_scale = 65.5f;    break;
        case 1000: mpu->gyro_scale = 32.8f;    break;
        case 2000: mpu->gyro_scale = 16.4f;    break;
        default:   mpu->gyro_scale = 65.5f;    // Default 500°/s
    }
}

/* ========== ANA FONKSİYONLAR ========== */

/**
 * @brief MPU6050 sensörünü başlatır
 */
SensorStatus_t MPU6050_Init(MPU6050_t *mpu, I2C_HandleTypeDef *hi2c, uint8_t addr)
{
    if (mpu == NULL || hi2c == NULL) {
        return SENSOR_ERROR;
    }
    
    /* Yapıyı sıfırla */
    memset(mpu, 0, sizeof(MPU6050_t));
    
    /* I2C ve adres bilgilerini kaydet */
    mpu->hi2c = hi2c;
    mpu->address = addr;
    
    /* Cihaz bağlantı testi */
    if (!MPU6050_Test_Connection(mpu)) {
        #if DEBUG_ENABLE
        printf("[MPU6050] Device not found at address 0x%02X\r\n", addr);
        #endif
        return SENSOR_ERROR;
    }
    
    #if DEBUG_ENABLE
    printf("[MPU6050] Device found at address 0x%02X\r\n", addr);
    #endif
    
    /* Power Management 1 - Wake up device */
    if (MPU6050_Write_Register(mpu, MPU6050_REG_PWR_MGMT_1, 0x00) != SENSOR_OK) {
        return SENSOR_ERROR;
    }
    HAL_Delay(100);  // Wake up süresi
    
    /* Signal path reset */
    if (MPU6050_Write_Register(mpu, MPU6050_REG_SIGNAL_PATH_RESET, 0x07) != SENSOR_OK) {
        return SENSOR_ERROR;
    }
    HAL_Delay(100);
    
    /* Clock source - PLL with X axis gyroscope reference */
    if (MPU6050_Write_Register(mpu, MPU6050_REG_PWR_MGMT_1, MPU6050_CLOCK_PLL_XGYRO) != SENSOR_OK) {
        return SENSOR_ERROR;
    }
    
    mpu->is_initialized = true;
    
    #if DEBUG_ENABLE
    printf("[MPU6050] Initialization complete\r\n");
    #endif
    
    return SENSOR_OK;
}

/**
 * @brief MPU6050 sensörünü yapılandırır
 */
SensorStatus_t MPU6050_Config(MPU6050_t *mpu, uint16_t accel_range, 
                              uint16_t gyro_range, uint8_t dlpf)
{
    if (mpu == NULL || !mpu->is_initialized) {
        return SENSOR_ERROR;
    }
    
    uint8_t accel_config, gyro_config;
    
    /* Accelerometer aralığını ayarla */
    mpu->accel_range = accel_range;
    switch (accel_range) {
        case 2:  accel_config = MPU6050_ACCEL_FS_2G;  break;
        case 4:  accel_config = MPU6050_ACCEL_FS_4G;  break;
        case 8:  accel_config = MPU6050_ACCEL_FS_8G;  break;
        case 16: accel_config = MPU6050_ACCEL_FS_16G; break;
        default: accel_config = MPU6050_ACCEL_FS_8G; mpu->accel_range = 8;
    }
    
    if (MPU6050_Write_Register(mpu, MPU6050_REG_ACCEL_CONFIG, accel_config) != SENSOR_OK) {
        return SENSOR_ERROR;
    }
    
    /* Gyroscope aralığını ayarla */
    mpu->gyro_range = gyro_range;
    switch (gyro_range) {
        case 250:  gyro_config = MPU6050_GYRO_FS_250;  break;
        case 500:  gyro_config = MPU6050_GYRO_FS_500;  break;
        case 1000: gyro_config = MPU6050_GYRO_FS_1000; break;
        case 2000: gyro_config = MPU6050_GYRO_FS_2000; break;
        default:   gyro_config = MPU6050_GYRO_FS_500; mpu->gyro_range = 500;
    }
    
    if (MPU6050_Write_Register(mpu, MPU6050_REG_GYRO_CONFIG, gyro_config) != SENSOR_OK) {
        return SENSOR_ERROR;
    }
    
    /* Digital Low Pass Filter (DLPF) ayarla */
    if (dlpf > 6) dlpf = 3;  // Default 44Hz
    if (MPU6050_Write_Register(mpu, MPU6050_REG_CONFIG, dlpf) != SENSOR_OK) {
        return SENSOR_ERROR;
    }
    
    /* Sample Rate Divider - 1kHz / (1 + divider) */
    uint8_t sample_rate_div = (1000 / MPU6050_SAMPLE_RATE) - 1;
    if (MPU6050_Write_Register(mpu, MPU6050_REG_SMPLRT_DIV, sample_rate_div) != SENSOR_OK) {
        return SENSOR_ERROR;
    }
    
    /* Scale faktörlerini hesapla */
    MPU6050_Calculate_Scale_Factors(mpu);
    
    #if DEBUG_ENABLE
    printf("[MPU6050] Config: Accel=±%dg, Gyro=±%d°/s, DLPF=%d\r\n",
           mpu->accel_range, mpu->gyro_range, dlpf);
    printf("[MPU6050] Scale factors: Accel=%.1f, Gyro=%.1f\r\n",
           mpu->accel_scale, mpu->gyro_scale);
    #endif
    
    return SENSOR_OK;
}

/**
 * @brief MPU6050 cihaz kimliğini kontrol eder
 */
bool MPU6050_Test_Connection(MPU6050_t *mpu)
{
    if (mpu == NULL) {
        return false;
    }
    
    uint8_t who_am_i;
    if (MPU6050_Read_Register(mpu, MPU6050_REG_WHO_AM_I, &who_am_i) != SENSOR_OK) {
        return false;
    }
    
    return (who_am_i == MPU6050_WHO_AM_I_VALUE);
}

/**
 * @brief Ham ivme verisini okur
 */
SensorStatus_t MPU6050_Read_Accel_Raw(MPU6050_t *mpu, int16_t *accel)
{
    if (mpu == NULL || accel == NULL || !mpu->is_initialized) {
        return SENSOR_ERROR;
    }
    
    uint8_t data[6];
    
    /* 6 byte oku (X_H, X_L, Y_H, Y_L, Z_H, Z_L) */
    if (MPU6050_Read_Registers(mpu, MPU6050_REG_ACCEL_XOUT_H, data, 6) != SENSOR_OK) {
        return SENSOR_ERROR;
    }
    
    /* Big-endian formatından dönüştür */
    accel[0] = (int16_t)((data[0] << 8) | data[1]);  // X
    accel[1] = (int16_t)((data[2] << 8) | data[3]);  // Y
    accel[2] = (int16_t)((data[4] << 8) | data[5]);  // Z
    
    return SENSOR_OK;
}

/**
 * @brief Ham gyro verisini okur
 */
SensorStatus_t MPU6050_Read_Gyro_Raw(MPU6050_t *mpu, int16_t *gyro)
{
    if (mpu == NULL || gyro == NULL || !mpu->is_initialized) {
        return SENSOR_ERROR;
    }
    
    uint8_t data[6];
    
    /* 6 byte oku (X_H, X_L, Y_H, Y_L, Z_H, Z_L) */
    if (MPU6050_Read_Registers(mpu, MPU6050_REG_GYRO_XOUT_H, data, 6) != SENSOR_OK) {
        return SENSOR_ERROR;
    }
    
    /* Big-endian formatından dönüştür */
    gyro[0] = (int16_t)((data[0] << 8) | data[1]);  // X
    gyro[1] = (int16_t)((data[2] << 8) | data[3]);  // Y
    gyro[2] = (int16_t)((data[4] << 8) | data[5]);  // Z
    
    return SENSOR_OK;
}

/**
 * @brief İvme verisini g cinsinden okur
 */
SensorStatus_t MPU6050_Read_Accel(MPU6050_t *mpu, Vector3_t *accel)
{
    if (mpu == NULL || accel == NULL) {
        return SENSOR_ERROR;
    }
    
    int16_t raw_data[3];
    
    if (MPU6050_Read_Accel_Raw(mpu, raw_data) != SENSOR_OK) {
        return SENSOR_ERROR;
    }
    
    /* Ham veriden g cinsine çevir ve offset uygula */
    accel->x = ((float)raw_data[0] / mpu->accel_scale) - mpu->accel_offset.x_offset;
    accel->y = ((float)raw_data[1] / mpu->accel_scale) - mpu->accel_offset.y_offset;
    accel->z = ((float)raw_data[2] / mpu->accel_scale) - mpu->accel_offset.z_offset;
    
    return SENSOR_OK;
}

/**
 * @brief Gyro verisini °/s cinsinden okur
 */
SensorStatus_t MPU6050_Read_Gyro(MPU6050_t *mpu, Vector3_t *gyro)
{
    if (mpu == NULL || gyro == NULL) {
        return SENSOR_ERROR;
    }
    
    int16_t raw_data[3];
    
    if (MPU6050_Read_Gyro_Raw(mpu, raw_data) != SENSOR_OK) {
        return SENSOR_ERROR;
    }
    
    /* Ham veriden °/s cinsine çevir ve offset uygula */
    gyro->x = ((float)raw_data[0] / mpu->gyro_scale) - mpu->gyro_offset.x_offset;
    gyro->y = ((float)raw_data[1] / mpu->gyro_scale) - mpu->gyro_offset.y_offset;
    gyro->z = ((float)raw_data[2] / mpu->gyro_scale) - mpu->gyro_offset.z_offset;
    
    return SENSOR_OK;
}

/**
 * @brief Sıcaklık verisini okur
 */
SensorStatus_t MPU6050_Read_Temperature(MPU6050_t *mpu, float *temp)
{
    if (mpu == NULL || temp == NULL || !mpu->is_initialized) {
        return SENSOR_ERROR;
    }
    
    uint8_t data[2];
    
    /* 2 byte oku (TEMP_H, TEMP_L) */
    if (MPU6050_Read_Registers(mpu, MPU6050_REG_TEMP_OUT_H, data, 2) != SENSOR_OK) {
        return SENSOR_ERROR;
    }
    
    /* Big-endian formatından dönüştür */
    int16_t raw_temp = (int16_t)((data[0] << 8) | data[1]);
    
    /* Sıcaklık formülü: Temp = (raw / 340) + 36.53 */
    *temp = ((float)raw_temp / 340.0f) + 36.53f;
    
    return SENSOR_OK;
}

/**
 * @brief Tüm sensör verilerini okur
 */
SensorStatus_t MPU6050_Read_All(MPU6050_t *mpu, SensorData_t *data)
{
    if (mpu == NULL || data == NULL || !mpu->is_initialized) {
        return SENSOR_ERROR;
    }
    
    /* 14 byte tek seferde oku (Accel + Temp + Gyro) */
    uint8_t raw_data[14];
    
    if (MPU6050_Read_Registers(mpu, MPU6050_REG_ACCEL_XOUT_H, raw_data, 14) != SENSOR_OK) {
        return SENSOR_ERROR;
    }
    
    /* Accelerometer verisi */
    int16_t accel_raw[3];
    accel_raw[0] = (int16_t)((raw_data[0] << 8) | raw_data[1]);
    accel_raw[1] = (int16_t)((raw_data[2] << 8) | raw_data[3]);
    accel_raw[2] = (int16_t)((raw_data[4] << 8) | raw_data[5]);
    
    data->accel.x = ((float)accel_raw[0] / mpu->accel_scale) - mpu->accel_offset.x_offset;
    data->accel.y = ((float)accel_raw[1] / mpu->accel_scale) - mpu->accel_offset.y_offset;
    data->accel.z = ((float)accel_raw[2] / mpu->accel_scale) - mpu->accel_offset.z_offset;
    
    /* Temperature verisi */
    int16_t temp_raw = (int16_t)((raw_data[6] << 8) | raw_data[7]);
    data->temperature = ((float)temp_raw / 340.0f) + 36.53f;
    
    /* Gyroscope verisi */
    int16_t gyro_raw[3];
    gyro_raw[0] = (int16_t)((raw_data[8] << 8) | raw_data[9]);
    gyro_raw[1] = (int16_t)((raw_data[10] << 8) | raw_data[11]);
    gyro_raw[2] = (int16_t)((raw_data[12] << 8) | raw_data[13]);
    
    data->gyro.x = ((float)gyro_raw[0] / mpu->gyro_scale) - mpu->gyro_offset.x_offset;
    data->gyro.y = ((float)gyro_raw[1] / mpu->gyro_scale) - mpu->gyro_offset.y_offset;
    data->gyro.z = ((float)gyro_raw[2] / mpu->gyro_scale) - mpu->gyro_offset.z_offset;
    
    /* İvme büyüklüğünü hesapla */
    data->accel_magnitude = MPU6050_Accel_Magnitude(data->accel);
    
    /* Zaman damgası */
    data->timestamp = HAL_GetTick();
    
    return SENSOR_OK;
}

/**
 * @brief MPU6050 sensörünü kalibre eder
 */
SensorStatus_t MPU6050_Calibrate(MPU6050_t *mpu)
{
    if (mpu == NULL || !mpu->is_initialized) {
        return SENSOR_ERROR;
    }
    
    #if DEBUG_ENABLE
    printf("[MPU6050] Starting calibration...\r\n");
    printf("[MPU6050] Place sensor on flat, stable surface\r\n");
    printf("[MPU6050] Do not move for %d seconds\r\n", 
           (MPU6050_CALIB_SAMPLES * MPU6050_CALIB_DELAY) / 1000);
    #endif
    
    HAL_Delay(2000);  // Hazırlık süresi
    
    /* Offset değerlerini sıfırla */
    MPU6050_Reset_Offsets(mpu);
    
    /* Toplam değerleri */
    float accel_sum[3] = {0, 0, 0};
    float gyro_sum[3] = {0, 0, 0};
    uint32_t valid_samples = 0;
    
    /* Kalibrasyon örnekleri al */
    for (uint32_t i = 0; i < MPU6050_CALIB_SAMPLES; i++) {
        Vector3_t accel, gyro;
        
        if (MPU6050_Read_Accel(mpu, &accel) == SENSOR_OK &&
            MPU6050_Read_Gyro(mpu, &gyro) == SENSOR_OK) {
            
            accel_sum[0] += accel.x;
            accel_sum[1] += accel.y;
            accel_sum[2] += accel.z;
            
            gyro_sum[0] += gyro.x;
            gyro_sum[1] += gyro.y;
            gyro_sum[2] += gyro.z;
            
            valid_samples++;
        }
        
        HAL_Delay(MPU6050_CALIB_DELAY);
        
        /* İlerleme göstergesi */
        if (i % 100 == 0 && i > 0) {
            #if DEBUG_ENABLE
            printf(".");
            #endif
        }
    }
    
    #if DEBUG_ENABLE
    printf("\r\n");
    #endif
    
    if (valid_samples < (MPU6050_CALIB_SAMPLES / 2)) {
        #if DEBUG_ENABLE
        printf("[MPU6050] Calibration failed - not enough valid samples\r\n");
        #endif
        return SENSOR_ERROR;
    }
    
    /* Ortalama değerleri hesapla */
    mpu->accel_offset.x_offset = accel_sum[0] / valid_samples;
    mpu->accel_offset.y_offset = accel_sum[1] / valid_samples;
    mpu->accel_offset.z_offset = (accel_sum[2] / valid_samples) - 1.0f;  // Z ekseninde 1g bekleniyor
    
    mpu->gyro_offset.x_offset = gyro_sum[0] / valid_samples;
    mpu->gyro_offset.y_offset = gyro_sum[1] / valid_samples;
    mpu->gyro_offset.z_offset = gyro_sum[2] / valid_samples;
    
    mpu->is_calibrated = true;
    
    #if DEBUG_ENABLE
    printf("[MPU6050] Calibration complete (%lu samples)\r\n", valid_samples);
    printf("[MPU6050] Accel offsets: X=%.3f, Y=%.3f, Z=%.3f\r\n",
           mpu->accel_offset.x_offset, mpu->accel_offset.y_offset, mpu->accel_offset.z_offset);
    printf("[MPU6050] Gyro offsets: X=%.3f, Y=%.3f, Z=%.3f\r\n",
           mpu->gyro_offset.x_offset, mpu->gyro_offset.y_offset, mpu->gyro_offset.z_offset);
    #endif
    
    return SENSOR_OK;
}

/**
 * @brief Offset değerlerini manuel ayarlar
 */
void MPU6050_Set_Offsets(MPU6050_t *mpu, MPU6050_Offset_t accel_offset, 
                         MPU6050_Offset_t gyro_offset)
{
    if (mpu == NULL) {
        return;
    }
    
    mpu->accel_offset = accel_offset;
    mpu->gyro_offset = gyro_offset;
    mpu->is_calibrated = true;
}

/**
 * @brief Offset değerlerini sıfırlar
 */
void MPU6050_Reset_Offsets(MPU6050_t *mpu)
{
    if (mpu == NULL) {
        return;
    }
    
    memset(&mpu->accel_offset, 0, sizeof(MPU6050_Offset_t));
    memset(&mpu->gyro_offset, 0, sizeof(MPU6050_Offset_t));
    mpu->is_calibrated = false;
}

/**
 * @brief MPU6050'yi sleep moduna alır
 */
void MPU6050_Sleep(MPU6050_t *mpu)
{
    if (mpu == NULL || !mpu->is_initialized) {
        return;
    }
    
    MPU6050_Write_Register(mpu, MPU6050_REG_PWR_MGMT_1, MPU6050_SLEEP);
    
    #if DEBUG_ENABLE
    printf("[MPU6050] Entering sleep mode\r\n");
    #endif
}

/**
 * @brief MPU6050'yi sleep modundan uyandırır
 */
void MPU6050_Wake(MPU6050_t *mpu)
{
    if (mpu == NULL || !mpu->is_initialized) {
        return;
    }
    
    MPU6050_Write_Register(mpu, MPU6050_REG_PWR_MGMT_1, MPU6050_CLOCK_PLL_XGYRO);
    HAL_Delay(10);  // Wake up süresi
    
    #if DEBUG_ENABLE
    printf("[MPU6050] Waking up from sleep\r\n");
    #endif
}

/**
 * @brief MPU6050'yi reset eder
 */
void MPU6050_Reset(MPU6050_t *mpu)
{
    if (mpu == NULL) {
        return;
    }
    
    /* Device reset bit (PWR_MGMT_1, bit 7) */
    MPU6050_Write_Register(mpu, MPU6050_REG_PWR_MGMT_1, 0x80);
    HAL_Delay(100);
    
    /* Signal path reset */
    MPU6050_Write_Register(mpu, MPU6050_REG_SIGNAL_PATH_RESET, 0x07);
    HAL_Delay(100);
    
    mpu->is_initialized = false;
    mpu->is_calibrated = false;
    
    #if DEBUG_ENABLE
    printf("[MPU6050] Device reset\r\n");
    #endif
}

/**
 * @brief İvme büyüklüğünü hesaplar
 */
float MPU6050_Accel_Magnitude(Vector3_t accel)
{
    return sqrtf(accel.x * accel.x + accel.y * accel.y + accel.z * accel.z);
}
