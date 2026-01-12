/**
 * @file crash_detection.c
 * @brief Kaza Algılama Algoritması İmplementasyonu
 * @date 2025-12-17
 * 
 * Çoklu Sensör Füzyon Yaklaşımı:
 * 1. SW-420 titreşim sensörü (tetikleme)
 * 2. MPU6050 ivme verisi (darbe analizi)
 * 3. MPU6050 gyro verisi (dönüş analizi)
 * 4. Zaman serisi analizi (düşme tespiti)
 */

#include "crash_detection.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

/* M_PI tanımı yoksa ekle */
#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

/* ========== YARDIMCI FONKSİYONLAR ========== */

/**
 * @brief Hareketli ortalama filtresi başlatır
 */
void Moving_Average_Init(MovingAverage_t *filter)
{
    if (filter == NULL) {
        return;
    }
    
    memset(filter->buffer, 0, sizeof(filter->buffer));
    filter->index = 0;
    filter->sum = 0.0f;
    filter->is_full = false;
}

/**
 * @brief Hareketli ortalama filtresine değer ekler
 */
float Moving_Average_Update(MovingAverage_t *filter, float value)
{
    if (filter == NULL) {
        return value;
    }
    
    /* Eski değeri çıkar */
    filter->sum -= filter->buffer[filter->index];
    
    /* Yeni değeri ekle */
    filter->buffer[filter->index] = value;
    filter->sum += value;
    
    /* Index'i ilerlet */
    filter->index = (filter->index + 1) % MOVING_AVERAGE_SAMPLES;
    
    /* Buffer dolu mu kontrol et */
    if (filter->index == 0) {
        filter->is_full = true;
    }
    
    /* Ortalama döndür */
    if (filter->is_full) {
        return filter->sum / MOVING_AVERAGE_SAMPLES;
    } else {
        return filter->sum / (filter->index + 1);
    }
}

/**
 * @brief Hareketli ortalama filtresini sıfırlar
 */
void Moving_Average_Reset(MovingAverage_t *filter)
{
    if (filter == NULL) {
        return;
    }
    
    Moving_Average_Init(filter);
}

/**
 * @brief Vektör büyüklüğünü hesaplar
 */
float Vector_Magnitude(Vector3_t v)
{
    return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
}

/**
 * @brief Vektörleri normalize eder
 */
void Vector_Normalize(Vector3_t *v)
{
    if (v == NULL) {
        return;
    }
    
    float mag = Vector_Magnitude(*v);
    
    if (mag > 0.0001f) {  // Sıfıra bölme kontrolü
        v->x /= mag;
        v->y /= mag;
        v->z /= mag;
    }
}

/**
 * @brief İki vektör arasındaki açıyı hesaplar
 */
float Vector_Angle(Vector3_t v1, Vector3_t v2)
{
    /* Normalize et */
    Vector_Normalize(&v1);
    Vector_Normalize(&v2);
    
    /* Dot product */
    float dot = v1.x * v2.x + v1.y * v2.y + v1.z * v2.z;
    
    /* Açıyı hesapla (derece) */
    float angle_rad = acosf(dot);
    float angle_deg = angle_rad * 180.0f / M_PI;
    
    return angle_deg;
}

/* ========== ANA FONKSİYONLAR ========== */

/**
 * @brief Kaza algılama sistemini başlatır
 */
SensorStatus_t Crash_Detection_Init(CrashDetector_t *detector)
{
    if (detector == NULL) {
        return SENSOR_ERROR;
    }
    
    /* Yapıyı sıfırla */
    memset(detector, 0, sizeof(CrashDetector_t));
    
    /* Filtreleri başlat */
    Moving_Average_Init(&detector->accel_filter);
    Moving_Average_Init(&detector->gyro_filter);
    
    detector->is_monitoring = false;
    detector->freefall_detected = false;
    detector->crash_confirm_counter = 0;
    detector->max_impact = 0.0f;
    detector->max_rotation = 0.0f;
    detector->detected_type = CRASH_TYPE_NONE;
    
    #if DEBUG_ENABLE
    printf("[CRASH] Detection system initialized\r\n");
    #endif
    
    return SENSOR_OK;
}

/**
 * @brief Varsayılan eşik değerlerini yükler
 */
void Crash_Load_Default_Thresholds(CrashThresholds_t *thresholds)
{
    if (thresholds == NULL) {
        return;
    }
    
    thresholds->accel_threshold_high = CRASH_THRESHOLD_HIGH;
    thresholds->accel_threshold_medium = CRASH_THRESHOLD_MEDIUM;
    thresholds->freefall_threshold = FREEFALL_THRESHOLD;
    thresholds->gyro_threshold_high = GYRO_THRESHOLD_HIGH;
    thresholds->gyro_threshold_medium = GYRO_THRESHOLD_MEDIUM;
    thresholds->detection_window = CRASH_DETECTION_WINDOW;
    thresholds->freefall_min_duration = FREEFALL_MIN_DURATION;
    thresholds->confirm_count = CRASH_CONFIRM_COUNT;
}

/**
 * @brief Eşik değerlerini ayarlar
 */
void Crash_Set_Thresholds(CrashDetector_t *detector, CrashThresholds_t *thresholds)
{
    if (detector == NULL || thresholds == NULL) {
        return;
    }
    
    // Threshold değerleri CrashDetector_t içinde saklanmıyor
    // İhtiyaç durumunda eklenebilir
    
    #if DEBUG_ENABLE
    printf("[CRASH] Thresholds updated\r\n");
    #endif
}

/**
 * @brief Sensör verisini analiz eder ve kaza algılama yapar
 */
CrashDetectionStatus_t Crash_Analyze(CrashDetector_t *detector, 
                                     SensorData_t *data, 
                                     CrashEvent_t *event)
{
    if (detector == NULL || data == NULL || event == NULL) {
        return CRASH_NO_EVENT;
    }
    
    if (!detector->is_monitoring) {
        return CRASH_NO_EVENT;
    }
    
    uint32_t current_time = HAL_GetTick();
    
    /* Filtreleri güncelle */
    float filtered_accel = Moving_Average_Update(&detector->accel_filter, 
                                                 data->accel_magnitude);
    float filtered_gyro = Moving_Average_Update(&detector->gyro_filter,
                                                Vector_Magnitude(data->gyro));
    
    /* Maksimum değerleri kaydet */
    if (filtered_accel > detector->max_impact) {
        detector->max_impact = filtered_accel;
    }
    
    if (filtered_gyro > detector->max_rotation) {
        detector->max_rotation = filtered_gyro;
    }
    
    /* Farklı kaza tiplerini kontrol et */
    bool impact_detected = Crash_Detect_Impact(detector, data);
    bool fall_detected = Crash_Detect_Fall(detector, data);
    bool roll_detected = Crash_Detect_Roll(detector, data);
    
    #if DEBUG_CRASH_ALGORITHM
    if (impact_detected || fall_detected || roll_detected) {
        printf("[CRASH] Impact=%d, Fall=%d, Roll=%d | Accel=%.2f, Gyro=%.2f\r\n",
               impact_detected, fall_detected, roll_detected,
               filtered_accel, filtered_gyro);
    }
    #endif
    
    /* Kaza tespit edildi mi? */
    if (impact_detected || fall_detected || roll_detected) {
        detector->crash_confirm_counter++;
        
        /* Kaza tipini belirle */
        if (fall_detected) {
            detector->detected_type = CRASH_TYPE_FALL;
        } else if (impact_detected && filtered_gyro > GYRO_THRESHOLD_MEDIUM) {
            detector->detected_type = CRASH_TYPE_COLLISION;
        } else if (roll_detected) {
            detector->detected_type = CRASH_TYPE_ROLL;
        } else {
            detector->detected_type = CRASH_TYPE_IMPACT;
        }
        
        /* Onay sayısı yeterli mi? */
        if (detector->crash_confirm_counter >= CRASH_CONFIRM_COUNT) {
            /* Yanlış alarm kontrolü */
            if (Crash_Validate_Event(detector, data)) {
                /* KAZA ONAYLI */
                event->crash_detected = true;
                event->impact_force = detector->max_impact;
                event->max_rotation = detector->max_rotation;
                event->detection_time = current_time;
                strncpy(event->crash_type, 
                       Crash_Type_To_String(detector->detected_type),
                       sizeof(event->crash_type) - 1);
                
                #if DEBUG_ENABLE
                printf("[CRASH] *** CONFIRMED *** Type: %s, Force: %.2fg\r\n",
                       event->crash_type, event->impact_force);
                #endif
                
                return CRASH_CONFIRMED;
            } else {
                /* Yanlış alarm */
                #if DEBUG_ENABLE
                printf("[CRASH] False alarm detected, resetting\r\n");
                #endif
                
                detector->crash_confirm_counter = 0;
                return CRASH_FALSE_ALARM;
            }
        }
        
        return CRASH_POSSIBLE;
    }
    
    return CRASH_NO_EVENT;
}

/**
 * @brief Darbe tespiti yapar
 */
bool Crash_Detect_Impact(CrashDetector_t *detector, SensorData_t *data)
{
    if (detector == NULL || data == NULL) {
        return false;
    }
    
    /* Yüksek ivme kontrolü */
    if (data->accel_magnitude > CRASH_THRESHOLD_HIGH) {
        return true;
    }
    
    /* Orta seviye ivme + titreşim sensörü tetiklenmişse */
    if (data->accel_magnitude > CRASH_THRESHOLD_MEDIUM && 
        data->vibration_triggered) {
        return true;
    }
    
    return false;
}

/**
 * @brief Düşme tespiti yapar
 */
bool Crash_Detect_Fall(CrashDetector_t *detector, SensorData_t *data)
{
    if (detector == NULL || data == NULL) {
        return false;
    }
    
    uint32_t current_time = HAL_GetTick();
    
    /* Serbest düşüş kontrolü */
    if (Crash_Detect_Freefall(detector, data)) {
        if (!detector->freefall_detected) {
            /* Serbest düşüş başladı */
            detector->freefall_detected = true;
            detector->freefall_start_time = current_time;
            
            #if DEBUG_CRASH_ALGORITHM
            printf("[CRASH] Freefall started\r\n");
            #endif
        }
        
        return false;  // Henüz düşme değil, sadece serbest düşüş
    } else {
        /* Serbest düşüş bitti */
        if (detector->freefall_detected) {
            uint32_t freefall_duration = current_time - detector->freefall_start_time;
            
            #if DEBUG_CRASH_ALGORITHM
            printf("[CRASH] Freefall ended: %lu ms\r\n", freefall_duration);
            #endif
            
            /* Serbest düşüş + darbe = Düşme */
            if (freefall_duration >= FREEFALL_MIN_DURATION &&
                data->accel_magnitude > CRASH_THRESHOLD_MEDIUM) {
                
                detector->freefall_detected = false;
                
                #if DEBUG_ENABLE
                printf("[CRASH] Fall detected! (freefall: %lu ms)\r\n", 
                       freefall_duration);
                #endif
                
                return true;
            }
            
            detector->freefall_detected = false;
        }
    }
    
    return false;
}

/**
 * @brief Yuvarlanma tespiti yapar
 */
bool Crash_Detect_Roll(CrashDetector_t *detector, SensorData_t *data)
{
    if (detector == NULL || data == NULL) {
        return false;
    }
    
    /* Yüksek dönüş hızı kontrolü */
    float gyro_magnitude = Vector_Magnitude(data->gyro);
    
    if (gyro_magnitude > GYRO_THRESHOLD_HIGH) {
        return true;
    }
    
    return false;
}

/**
 * @brief Serbest düşüş tespiti yapar
 */
bool Crash_Detect_Freefall(CrashDetector_t *detector, SensorData_t *data)
{
    if (detector == NULL || data == NULL) {
        return false;
    }
    
    /* İvme büyüklüğü ~0g ise serbest düşüş */
    if (data->accel_magnitude < FREEFALL_THRESHOLD) {
        return true;
    }
    
    return false;
}

/**
 * @brief Yanlış alarm kontrolü yapar
 */
bool Crash_Validate_Event(CrashDetector_t *detector, SensorData_t *data)
{
    if (detector == NULL || data == NULL) {
        return false;
    }
    
    /* Minimum darbe şiddeti kontrolü */
    if (detector->max_impact < CRASH_THRESHOLD_MEDIUM) {
        return false;
    }
    
    /* Titreşim sensörü tetiklenmemişse şüpheli */
    if (!data->vibration_triggered && 
        detector->max_impact < CRASH_THRESHOLD_HIGH) {
        return false;
    }
    
    /* Çok kısa süreli darbeler (false positive) */
    uint32_t monitoring_duration = HAL_GetTick() - detector->monitoring_start_time;
    if (monitoring_duration < 50) {  // 50ms'den kısa
        return false;
    }
    
    /* Geçerli kaza olayı */
    return true;
}

/**
 * @brief İzleme modunu başlatır
 */
void Crash_Start_Monitoring(CrashDetector_t *detector)
{
    if (detector == NULL) {
        return;
    }
    
    detector->is_monitoring = true;
    detector->monitoring_start_time = HAL_GetTick();
    detector->crash_confirm_counter = 0;
    detector->max_impact = 0.0f;
    detector->max_rotation = 0.0f;
    detector->freefall_detected = false;
    
    /* Filtreleri sıfırla */
    Moving_Average_Reset(&detector->accel_filter);
    Moving_Average_Reset(&detector->gyro_filter);
    
    #if DEBUG_ENABLE
    printf("[CRASH] Monitoring started\r\n");
    #endif
}

/**
 * @brief İzleme modunu durdurur
 */
void Crash_Stop_Monitoring(CrashDetector_t *detector)
{
    if (detector == NULL) {
        return;
    }
    
    detector->is_monitoring = false;
    
    #if DEBUG_ENABLE
    printf("[CRASH] Monitoring stopped\r\n");
    #endif
}

/**
 * @brief İzleme durumunu kontrol eder
 */
bool Crash_Is_Monitoring(CrashDetector_t *detector)
{
    if (detector == NULL) {
        return false;
    }
    
    return detector->is_monitoring;
}

/**
 * @brief Algılayıcı durumunu sıfırlar
 */
void Crash_Reset(CrashDetector_t *detector)
{
    if (detector == NULL) {
        return;
    }
    
    detector->is_monitoring = false;
    detector->freefall_detected = false;
    detector->crash_confirm_counter = 0;
    detector->max_impact = 0.0f;
    detector->max_rotation = 0.0f;
    detector->detected_type = CRASH_TYPE_NONE;
    
    Moving_Average_Reset(&detector->accel_filter);
    Moving_Average_Reset(&detector->gyro_filter);
    
    #if DEBUG_ENABLE
    printf("[CRASH] Detector reset\r\n");
    #endif
}

/**
 * @brief Kaza tipini string'e çevirir
 */
const char* Crash_Type_To_String(CrashType_t type)
{
    switch (type) {
        case CRASH_TYPE_NONE:      return "NONE";
        case CRASH_TYPE_IMPACT:    return "IMPACT";
        case CRASH_TYPE_FALL:      return "FALL";
        case CRASH_TYPE_COLLISION: return "COLLISION";
        case CRASH_TYPE_ROLL:      return "ROLL";
        default:                   return "UNKNOWN";
    }
}

/**
 * @brief Algılama durumunu string'e çevirir
 */
const char* Crash_Status_To_String(CrashDetectionStatus_t status)
{
    switch (status) {
        case CRASH_NO_EVENT:    return "NO_EVENT";
        case CRASH_POSSIBLE:    return "POSSIBLE";
        case CRASH_CONFIRMED:   return "CONFIRMED";
        case CRASH_FALSE_ALARM: return "FALSE_ALARM";
        default:                return "UNKNOWN";
    }
}

/**
 * @brief Kaza olayı istatistiklerini yazdırır
 */
void Crash_Print_Event(CrashEvent_t *event)
{
    if (event == NULL) {
        return;
    }
    
    printf("\r\n");
    printf("========== CRASH EVENT ==========\r\n");
    printf("Detected: %s\r\n", event->crash_detected ? "YES" : "NO");
    printf("Type: %s\r\n", event->crash_type);
    printf("Impact Force: %.2f g\r\n", event->impact_force);
    printf("Max Rotation: %.2f °/s\r\n", event->max_rotation);
    printf("Time: %lu ms\r\n", event->detection_time);
    printf("==================================\r\n");
    printf("\r\n");
}

/**
 * @brief Algılayıcı bilgilerini yazdırır (debug)
 */
void Crash_Debug_Info(CrashDetector_t *detector)
{
    if (detector == NULL) {
        return;
    }
    
    printf("\r\n");
    printf("========== DETECTOR INFO ==========\r\n");
    printf("Monitoring: %s\r\n", detector->is_monitoring ? "ACTIVE" : "IDLE");
    printf("Freefall: %s\r\n", detector->freefall_detected ? "YES" : "NO");
    printf("Confirm Count: %d\r\n", detector->crash_confirm_counter);
    printf("Max Impact: %.2f g\r\n", detector->max_impact);
    printf("Max Rotation: %.2f °/s\r\n", detector->max_rotation);
    printf("Detected Type: %s\r\n", Crash_Type_To_String(detector->detected_type));
    printf("====================================\r\n");
    printf("\r\n");
}
