/**
 * @file bluetooth_module.c
 * @brief HC-05 Bluetooth Modül İmplementasyonu
 * @date 2026-01-01
 */

#include "bluetooth_module.h"
#include <string.h>
#include <stdio.h>

/* ========== YARDIMCI FONKSİYONLAR ========== */

/**
 * @brief Bluetooth modülünü başlatır
 */
BtStatus_t BT_Init(BluetoothModule_t *bt, UART_HandleTypeDef *huart)
{
    if (bt == NULL || huart == NULL) {
        return BT_ERROR;
    }
    
    bt->huart = huart;
    bt->state = BT_STATE_DISCONNECTED;
    bt->initialized = true;
    bt->tx_count = 0;
    bt->rx_count = 0;
    bt->error_count = 0;
    
    #if DEBUG_ENABLE
    printf("[BT] Module initialized (UART Baudrate: %d)\r\n", BT_UART_BAUDRATE);
    #endif
    
    return BT_OK;
}

/**
 * @brief String gönderir
 */
BtStatus_t BT_SendString(BluetoothModule_t *bt, const char *str)
{
    if (bt == NULL || str == NULL || !bt->initialized) {
        return BT_NOT_INITIALIZED;
    }
    
    uint16_t len = strlen(str);
    HAL_StatusTypeDef status = HAL_UART_Transmit(bt->huart, 
                                                  (uint8_t*)str, 
                                                  len, 
                                                  BT_TIMEOUT_MS);
    
    if (status == HAL_OK) {
        bt->tx_count += len;
        return BT_OK;
    } else if (status == HAL_TIMEOUT) {
        bt->error_count++;
        return BT_TIMEOUT;
    } else {
        bt->error_count++;
        return BT_ERROR;
    }
}

/**
 * @brief Ham veri gönderir
 */
BtStatus_t BT_SendData(BluetoothModule_t *bt, const uint8_t *data, uint16_t len)
{
    if (bt == NULL || data == NULL || !bt->initialized) {
        return BT_NOT_INITIALIZED;
    }
    
    HAL_StatusTypeDef status = HAL_UART_Transmit(bt->huart, 
                                                  (uint8_t*)data, 
                                                  len, 
                                                  BT_TIMEOUT_MS);
    
    if (status == HAL_OK) {
        bt->tx_count += len;
        return BT_OK;
    } else if (status == HAL_TIMEOUT) {
        bt->error_count++;
        return BT_TIMEOUT;
    } else {
        bt->error_count++;
        return BT_ERROR;
    }
}

/**
 * @brief Kaza olayını JSON formatında gönderir
 */
BtStatus_t BT_SendCrashEvent(BluetoothModule_t *bt, CrashEvent_t *event)
{
    if (bt == NULL || event == NULL || !bt->initialized) {
        return BT_NOT_INITIALIZED;
    }
    
    char buffer[256];
    int len = snprintf(buffer, sizeof(buffer),
        "{\n"
        "  \"crash_detected\": %s,\n"
        "  \"type\": \"%s\",\n"
        "  \"impact_force\": %.2f,\n"
        "  \"max_rotation\": %.2f,\n"
        "  \"timestamp\": %lu\n"
        "}\n",
        event->crash_detected ? "true" : "false",
        event->crash_type,
        event->impact_force,
        event->max_rotation,
        event->detection_time
    );
    
    if (len > 0 && len < sizeof(buffer)) {
        return BT_SendString(bt, buffer);
    }
    
    return BT_ERROR;
}

/**
 * @brief Kaza olayını binary formatında gönderir (BLE uyumlu - 11 byte)
 * Payload format:
 * - bytes[0-3]: timestamp (u32, little endian)
 * - bytes[4-5]: impact force (u16, centi-g)
 * - bytes[6-7]: gyro rotation (u16, dps)
 * - bytes[8]: crash type (u8)
 * - bytes[9]: battery level (u8) - şimdilik sabit 100
 * - bytes[10]: reserved (u8)
 */
BtStatus_t BT_SendCrashEventBinary(BluetoothModule_t *bt, 
                                   CrashEvent_t *event,
                                   SensorData_t *data)
{
    if (bt == NULL || event == NULL || !bt->initialized) {
        return BT_NOT_INITIALIZED;
    }
    
    uint8_t payload[11];
    uint32_t timestamp = event->detection_time;
    uint16_t impact_cg = (uint16_t)(event->impact_force * 100.0f);
    uint16_t gyro_dps = (uint16_t)(event->max_rotation);
    uint8_t crash_type = 1; // Default: impact
    uint8_t battery = 100; // TODO: Gerçek batarya seviyesi
    
    // Crash type mapping
    if (strstr(event->crash_type, "FALL")) {
        crash_type = 2;
    } else if (strstr(event->crash_type, "COLLISION")) {
        crash_type = 3;
    } else if (strstr(event->crash_type, "ROLL")) {
        crash_type = 4;
    }
    
    // Little endian encoding
    payload[0] = (timestamp >> 0) & 0xFF;
    payload[1] = (timestamp >> 8) & 0xFF;
    payload[2] = (timestamp >> 16) & 0xFF;
    payload[3] = (timestamp >> 24) & 0xFF;
    payload[4] = (impact_cg >> 0) & 0xFF;
    payload[5] = (impact_cg >> 8) & 0xFF;
    payload[6] = (gyro_dps >> 0) & 0xFF;
    payload[7] = (gyro_dps >> 8) & 0xFF;
    payload[8] = crash_type;
    payload[9] = battery;
    payload[10] = 0; // reserved
    
    #if DEBUG_ENABLE
    printf("[BT] Sending binary crash: ts=%lu, impact=%u cg, gyro=%u dps, type=%u\r\n",
           timestamp, impact_cg, gyro_dps, crash_type);
    #endif
    
    return BT_SendData(bt, payload, sizeof(payload));
}

/**
 * @brief Sensör verilerini text formatında gönderir
 */
BtStatus_t BT_SendSensorData(BluetoothModule_t *bt, SensorData_t *data)
{
    if (bt == NULL || data == NULL || !bt->initialized) {
        return BT_NOT_INITIALIZED;
    }
    
    char buffer[200];
    int len = snprintf(buffer, sizeof(buffer),
        "SENSOR: Accel=%.2fg, Gyro=(%.1f,%.1f,%.1f), Vib=%d\r\n",
        data->accel_magnitude,
        data->gyro.x,
        data->gyro.y,
        data->gyro.z,
        data->vibration_triggered
    );
    
    if (len > 0 && len < sizeof(buffer)) {
        return BT_SendString(bt, buffer);
    }
    
    return BT_ERROR;
}

/**
 * @brief Bağlantı durumunu kontrol eder
 * Not: HC-05 STATE pini varsa onu okuyabilirsin
 */
bool BT_IsConnected(BluetoothModule_t *bt)
{
    if (bt == NULL || !bt->initialized) {
        return false;
    }
    
    // TODO: HC-05 STATE pini bağlıysa GPIO okuyarak kontrol et
    // Şimdilik her zaman bağlı kabul ediyoruz
    return true;
}

/**
 * @brief Modül istatistiklerini gönderir
 */
BtStatus_t BT_SendStats(BluetoothModule_t *bt)
{
    if (bt == NULL || !bt->initialized) {
        return BT_NOT_INITIALIZED;
    }
    
    char buffer[128];
    int len = snprintf(buffer, sizeof(buffer),
        "BT Stats: TX=%lu, RX=%lu, Errors=%lu\r\n",
        bt->tx_count,
        bt->rx_count,
        bt->error_count
    );
    
    if (len > 0 && len < sizeof(buffer)) {
        return BT_SendString(bt, buffer);
    }
    
    return BT_ERROR;
}

/**
 * @brief AT komutu gönderir
 * Not: HC-05'i AT moduna almak için KEY pinini HIGH yapmalısın
 */
BtStatus_t BT_SendATCommand(BluetoothModule_t *bt, 
                            const char *cmd,
                            char *response,
                            uint32_t timeout_ms)
{
    if (bt == NULL || cmd == NULL || !bt->initialized) {
        return BT_NOT_INITIALIZED;
    }
    
    // AT komutunu gönder
    BtStatus_t status = BT_SendString(bt, cmd);
    if (status != BT_OK) {
        return status;
    }
    
    // Cevap bekliyorsak
    if (response != NULL) {
        HAL_StatusTypeDef hal_status = HAL_UART_Receive(bt->huart,
                                                         (uint8_t*)response,
                                                         BT_RX_BUFFER_SIZE - 1,
                                                         timeout_ms);
        
        if (hal_status == HAL_OK) {
            bt->rx_count++;
            return BT_OK;
        } else if (hal_status == HAL_TIMEOUT) {
            return BT_TIMEOUT;
        } else {
            bt->error_count++;
            return BT_ERROR;
        }
    }
    
    return BT_OK;
}

/**
 * @brief Modül bilgilerini yazdırır
 */
void BT_PrintInfo(BluetoothModule_t *bt)
{
    if (bt == NULL) {
        return;
    }
    
    printf("\r\n");
    printf("========== BLUETOOTH MODULE ==========\r\n");
    printf("Initialized: %s\r\n", bt->initialized ? "YES" : "NO");
    printf("State: %s\r\n", bt->state == BT_STATE_CONNECTED ? "CONNECTED" : "DISCONNECTED");
    printf("TX Count: %lu bytes\r\n", bt->tx_count);
    printf("RX Count: %lu bytes\r\n", bt->rx_count);
    printf("Error Count: %lu\r\n", bt->error_count);
    printf("=======================================\r\n");
    printf("\r\n");
}

/**
 * @brief Durum string'e çevirir
 */
const char* BT_StatusToString(BtStatus_t status)
{
    switch (status) {
        case BT_OK:                 return "OK";
        case BT_ERROR:              return "ERROR";
        case BT_TIMEOUT:            return "TIMEOUT";
        case BT_NOT_INITIALIZED:    return "NOT_INITIALIZED";
        case BT_NOT_CONNECTED:      return "NOT_CONNECTED";
        default:                    return "UNKNOWN";
    }
}
