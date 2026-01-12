/**
 * @file crash_detection.h
 * @brief Kaza Algılama Algoritması Başlık Dosyası
 * @date 2025-12-17
 */

#ifndef CRASH_DETECTION_H
#define CRASH_DETECTION_H

#include "system_config.h"

/* ========== KAZA TİPLERİ ========== */
typedef enum {
    CRASH_TYPE_NONE,
    CRASH_TYPE_IMPACT,          // Darbe
    CRASH_TYPE_FALL,            // Düşme
    CRASH_TYPE_COLLISION,       // Çarpışma
    CRASH_TYPE_ROLL             // Yuvarlanma
} CrashType_t;

/* ========== ALGILAMA DURUMU ========== */
typedef enum {
    CRASH_NO_EVENT,
    CRASH_POSSIBLE,
    CRASH_CONFIRMED,
    CRASH_FALSE_ALARM
} CrashDetectionStatus_t;

/* ========== FİLTRE YAPILARI ========== */
typedef struct {
    float buffer[MOVING_AVERAGE_SAMPLES];
    uint8_t index;
    float sum;
    bool is_full;
} MovingAverage_t;

typedef struct {
    float accel_threshold_high;
    float accel_threshold_medium;
    float freefall_threshold;
    float gyro_threshold_high;
    float gyro_threshold_medium;
    uint32_t detection_window;
    uint32_t freefall_min_duration;
    uint8_t confirm_count;
} CrashThresholds_t;

typedef struct {
    bool is_monitoring;
    uint32_t monitoring_start_time;
    uint32_t freefall_start_time;
    bool freefall_detected;
    uint8_t crash_confirm_counter;
    float max_impact;
    float max_rotation;
    CrashType_t detected_type;
    MovingAverage_t accel_filter;
    MovingAverage_t gyro_filter;
    uint32_t last_crash_time;
} CrashDetector_t;

/* ========== FONKSİYON PROTOTİPLERİ ========== */

/**
 * @brief Kaza algılama sistemini başlatır
 * @param detector Kaza algılayıcı yapısı pointer'ı
 * @return SensorStatus_t durum kodu
 */
SensorStatus_t Crash_Detection_Init(CrashDetector_t *detector);

/**
 * @brief Eşik değerlerini ayarlar
 * @param detector Kaza algılayıcı yapısı pointer'ı
 * @param thresholds Eşik değerleri yapısı
 */
void Crash_Set_Thresholds(CrashDetector_t *detector, CrashThresholds_t *thresholds);

/**
 * @brief Varsayılan eşik değerlerini yükler
 * @param thresholds Eşik değerleri yapısı pointer'ı
 */
void Crash_Load_Default_Thresholds(CrashThresholds_t *thresholds);

/**
 * @brief Sensör verisini analiz eder ve kaza algılama yapar
 * @param detector Kaza algılayıcı yapısı pointer'ı
 * @param data Sensör verisi
 * @param event Kaza olayı (çıkış)
 * @return CrashDetectionStatus_t algılama durumu
 */
CrashDetectionStatus_t Crash_Analyze(CrashDetector_t *detector, 
                                     SensorData_t *data, 
                                     CrashEvent_t *event);

/**
 * @brief Darbe tespiti yapar
 * @param detector Kaza algılayıcı yapısı pointer'ı
 * @param data Sensör verisi
 * @return true darbe algılandı, false algılanmadı
 */
bool Crash_Detect_Impact(CrashDetector_t *detector, SensorData_t *data);

/**
 * @brief Düşme tespiti yapar
 * @param detector Kaza algılayıcı yapısı pointer'ı
 * @param data Sensör verisi
 * @return true düşme algılandı, false algılanmadı
 */
bool Crash_Detect_Fall(CrashDetector_t *detector, SensorData_t *data);

/**
 * @brief Yuvarlanma tespiti yapar
 * @param detector Kaza algılayıcı yapısı pointer'ı
 * @param data Sensör verisi
 * @return true yuvarlanma algılandı, false algılanmadı
 */
bool Crash_Detect_Roll(CrashDetector_t *detector, SensorData_t *data);

/**
 * @brief Serbest düşüş tespiti yapar
 * @param detector Kaza algılayıcı yapısı pointer'ı
 * @param data Sensör verisi
 * @return true serbest düşüş algılandı, false algılanmadı
 */
bool Crash_Detect_Freefall(CrashDetector_t *detector, SensorData_t *data);

/**
 * @brief Yanlış alarm kontrolü yapar
 * @param detector Kaza algılayıcı yapısı pointer'ı
 * @param data Sensör verisi
 * @return true geçerli kaza, false yanlış alarm
 */
bool Crash_Validate_Event(CrashDetector_t *detector, SensorData_t *data);

/**
 * @brief İzleme modunu başlatır
 * @param detector Kaza algılayıcı yapısı pointer'ı
 */
void Crash_Start_Monitoring(CrashDetector_t *detector);

/**
 * @brief İzleme modunu durdurur
 * @param detector Kaza algılayıcı yapısı pointer'ı
 */
void Crash_Stop_Monitoring(CrashDetector_t *detector);

/**
 * @brief İzleme durumunu kontrol eder
 * @param detector Kaza algılayıcı yapısı pointer'ı
 * @return true izleme aktif, false pasif
 */
bool Crash_Is_Monitoring(CrashDetector_t *detector);

/**
 * @brief Algılayıcı durumunu sıfırlar
 * @param detector Kaza algılayıcı yapısı pointer'ı
 */
void Crash_Reset(CrashDetector_t *detector);

/**
 * @brief Hareketli ortalama filtresi başlatır
 * @param filter Filtre yapısı pointer'ı
 */
void Moving_Average_Init(MovingAverage_t *filter);

/**
 * @brief Hareketli ortalama filtresine değer ekler
 * @param filter Filtre yapısı pointer'ı
 * @param value Yeni değer
 * @return float Filtrelenmiş değer
 */
float Moving_Average_Update(MovingAverage_t *filter, float value);

/**
 * @brief Hareketli ortalama filtresini sıfırlar
 * @param filter Filtre yapısı pointer'ı
 */
void Moving_Average_Reset(MovingAverage_t *filter);

/**
 * @brief İki vektör arasındaki açıyı hesaplar
 * @param v1 İlk vektör
 * @param v2 İkinci vektör
 * @return float Açı (derece)
 */
float Vector_Angle(Vector3_t v1, Vector3_t v2);

/**
 * @brief Vektör büyüklüğünü hesaplar
 * @param v Vektör
 * @return float Büyüklük
 */
float Vector_Magnitude(Vector3_t v);

/**
 * @brief Vektörleri normalize eder
 * @param v Vektör (girdi/çıktı)
 */
void Vector_Normalize(Vector3_t *v);

/**
 * @brief Kaza tipini string'e çevirir
 * @param type Kaza tipi
 * @return const char* Kaza tipi string'i
 */
const char* Crash_Type_To_String(CrashType_t type);

/**
 * @brief Algılama durumunu string'e çevirir
 * @param status Algılama durumu
 * @return const char* Durum string'i
 */
const char* Crash_Status_To_String(CrashDetectionStatus_t status);

/**
 * @brief Kaza olayı istatistiklerini yazdırır
 * @param event Kaza olayı
 */
void Crash_Print_Event(CrashEvent_t *event);

/**
 * @brief Algılayıcı bilgilerini yazdırır (debug)
 * @param detector Kaza algılayıcı yapısı pointer'ı
 */
void Crash_Debug_Info(CrashDetector_t *detector);

#endif // CRASH_DETECTION_H
