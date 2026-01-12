/**
 * @file bluetooth_module.h
 * @brief HC-05 Bluetooth Modül Sürücüsü
 * @date 2026-01-01
 * 
 * HC-05 klasik Bluetooth modülü ile UART üzerinden iletişim
 */

#ifndef BLUETOOTH_MODULE_H
#define BLUETOOTH_MODULE_H

#include "system_config.h"
#include "crash_detection.h"

/* ========== BT AYARLARI ========== */
#define BT_UART_BAUDRATE        9600    // HC-05 data mode (projede doğrulandı)
#define BT_TIMEOUT_MS           1000    // ms
#define BT_TX_BUFFER_SIZE       256
#define BT_RX_BUFFER_SIZE       128

/* ========== BT DURUM ========== */
typedef enum {
    BT_OK = 0,
    BT_ERROR,
    BT_TIMEOUT,
    BT_NOT_INITIALIZED,
    BT_NOT_CONNECTED
} BtStatus_t;

typedef enum {
    BT_STATE_DISCONNECTED = 0,
    BT_STATE_CONNECTED,
    BT_STATE_ERROR
} BtConnectionState_t;

/* ========== BT MODÜL YAPISI ========== */
typedef struct {
    UART_HandleTypeDef *huart;
    BtConnectionState_t state;
    bool initialized;
    uint32_t tx_count;
    uint32_t rx_count;
    uint32_t error_count;
} BluetoothModule_t;

/* ========== FONKSİYON PROTOTİPLERİ ========== */

/**
 * @brief Bluetooth modülünü başlatır
 * @param bt Bluetooth modül yapısı
 * @param huart UART handle (örn: &huart2)
 * @return BtStatus_t durum kodu
 */
BtStatus_t BT_Init(BluetoothModule_t *bt, UART_HandleTypeDef *huart);

/**
 * @brief String gönderir
 * @param bt Bluetooth modül yapısı
 * @param str String pointer
 * @return BtStatus_t durum kodu
 */
BtStatus_t BT_SendString(BluetoothModule_t *bt, const char *str);

/**
 * @brief Ham veri gönderir
 * @param bt Bluetooth modül yapısı
 * @param data Veri pointer
 * @param len Veri uzunluğu
 * @return BtStatus_t durum kodu
 */
BtStatus_t BT_SendData(BluetoothModule_t *bt, const uint8_t *data, uint16_t len);

/**
 * @brief Kaza olayını JSON formatında gönderir
 * @param bt Bluetooth modül yapısı
 * @param event Kaza olayı
 * @return BtStatus_t durum kodu
 */
BtStatus_t BT_SendCrashEvent(BluetoothModule_t *bt, CrashEvent_t *event);

/**
 * @brief Kaza olayını binary formatında gönderir (BLE protokol uyumlu)
 * @param bt Bluetooth modül yapısı
 * @param event Kaza olayı
 * @param data Sensör verisi
 * @return BtStatus_t durum kodu
 */
BtStatus_t BT_SendCrashEventBinary(BluetoothModule_t *bt, 
                                   CrashEvent_t *event,
                                   SensorData_t *data);

/**
 * @brief Sensör verilerini text formatında gönderir (debug)
 * @param bt Bluetooth modül yapısı
 * @param data Sensör verisi
 * @return BtStatus_t durum kodu
 */
BtStatus_t BT_SendSensorData(BluetoothModule_t *bt, SensorData_t *data);

/**
 * @brief Bağlantı durumunu kontrol eder
 * @param bt Bluetooth modül yapısı
 * @return true bağlı, false bağlı değil
 */
bool BT_IsConnected(BluetoothModule_t *bt);

/**
 * @brief Modül istatistiklerini gönderir
 * @param bt Bluetooth modül yapısı
 * @return BtStatus_t durum kodu
 */
BtStatus_t BT_SendStats(BluetoothModule_t *bt);

/**
 * @brief AT komutu gönderir (konfigürasyon için)
 * @param bt Bluetooth modül yapısı
 * @param cmd AT komutu
 * @param response Cevap buffer (NULL olabilir)
 * @param timeout_ms Zaman aşımı (ms)
 * @return BtStatus_t durum kodu
 */
BtStatus_t BT_SendATCommand(BluetoothModule_t *bt, 
                            const char *cmd,
                            char *response,
                            uint32_t timeout_ms);

/**
 * @brief Modül bilgilerini yazdırır (debug)
 * @param bt Bluetooth modül yapısı
 */
void BT_PrintInfo(BluetoothModule_t *bt);

/**
 * @brief Durum string'e çevirir
 * @param status Durum kodu
 * @return const char* Durum string'i
 */
const char* BT_StatusToString(BtStatus_t status);

#endif // BLUETOOTH_MODULE_H
