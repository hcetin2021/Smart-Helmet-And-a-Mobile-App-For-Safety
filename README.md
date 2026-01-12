# Güvenli Kask Projesi - MPU6050 + SW-420 + HC-05

## Proje Açıklaması
STM32 Nucleo L476RG tabanlı akıllı kaza tespit sistemi. MPU6050 ivme/gyro sensörü ve SW-420 titreşim sensörü ile kask üzerinde meydana gelen darbe ve düşmeleri algılar; HC-05 Bluetooth (Classic SPP) üzerinden mobil uygulamaya kaza bilgisini iletir.

## Donanım Bileşenleri
- **STM32 Nucleo L476RG** - Ana kontrol kartı (ARM Cortex-M4, 80MHz)
- **MPU6050** - 6-axis Motion Tracking (3-axis accel + 3-axis gyro)
- **SW-420** - Titreşim/darbe sensörü (dijital çıkış)
- **HC-05** - Bluetooth Classic SPP modülü (UART)

## Pin Bağlantıları

### MPU6050 (I2C1)
```
MPU6050     Nucleo L476RG
-------     -------------
VCC    →    3.3V
GND    →    GND
SCL    →    PB8 (D15) - I2C1_SCL
SDA    →    PB9 (D14) - I2C1_SDA
INT    →    PA10 (D2) - Opsiyonel
```

### SW-420 Titreşim Sensörü
```
SW-420      Nucleo L476RG
-------     -------------
VCC    →    3.3V (veya 5V)
GND    →    GND
DO     →    PB3 (D3) - Digital Output + EXTI3
```

### HC-05 Bluetooth Modülü
Bağlantı:
```
HC-05      Nucleo L476RG
-----      -------------
VCC   →    5V veya 3.3V (modül kartına göre)
GND   →    GND
TXD   →    PA10 (USART1_RX) (D2)
RXD   →    PA9  (USART1_TX) (D8)
KEY/EN→    AT modu için HIGH (opsiyonel)
```

Not: HC-05'i PA2/PA3 (D1/D0) pinlerine bağlarsan, PA3 hattı ST-LINK VCP TX ile fiziksel olarak bağlı olabileceği için HC-05 TXD ile çakışabilir. En stabil yöntem HC-05'i USART1'e almak (bu projede D8/D2: PA9/PA10) şeklindedir.

Kullanım:
- PlatformIO `platformio.ini` içinde `build_src_filter` zaten `test_bt_simple.c` seçili.
- UART seçimi için `src/test_bt_simple.c` içindeki `BT_UART_ON_USART1` makrosunu kullan.
- Upload sonrası Serial Monitor'u 115200 baud ile aç.
- AT modunda `AT` yaz (CRLF ile); `OK` cevabı gelmeli.
- Normal data modunda cevap alamazsan `BT_BAUD` değerini `src/test_bt_simple.c` içinden 9600 yapıp tekrar dene.

## Yazılım Mimarisi

### Proje Yapısı
```
mpu6050/
├── include/
│   ├── main.h                  # Ana program header
│   ├── system_config.h         # Sistem yapılandırması, pin tanımları
│   ├── mpu6050.h              # MPU6050 sürücü API
│   ├── vibration_sensor.h     # SW-420 sürücü API
│   ├── bluetooth_module.h     # HC-05 Bluetooth iletişim API
│   └── crash_detection.h      # Kaza algılama API
├── src/
│   ├── main.c                 # Ana program
│   ├── mpu6050.c              # MPU6050 implementasyonu
│   ├── vibration_sensor.c     # SW-420 implementasyonu
│   ├── bluetooth_module.c     # HC-05 Bluetooth implementasyonu
│   └── crash_detection.c      # Kaza algılama algoritması
├── crash_alert_app/           # Flutter mobil uygulama
└── platformio.ini             # PlatformIO yapılandırması
```

### Sistem Çalışma Akışı

```
1. [INIT] Sistem başlatma
   ↓
2. [IDLE] Düşük güç modu
   - MPU6050: Sleep mode
   - SW-420: Interrupt mode (aktif)
   - Bluetooth: Bağlı (opsiyonel)
   ↓
3. [TETİKLEME] SW-420 darbe algıladı!
   ↓
4. [MONITORING] Detaylı analiz (500ms)
   - MPU6050 aktif (100Hz okuma)
   - İvme/gyro verisi toplama
   - Filtreler aktif
   ↓
5. [ANALYSIS] Kaza algoritması
   - Darbe şiddeti kontrolü
   - Serbest düşüş tespiti
   - Dönüş hızı analizi
   - Çoklu doğrulama
   ↓
6. [KARAR]
   ├─ Kaza YOK → IDLE'a dön
   └─ Kaza VAR → ALARM
        ↓
7. [ALARM & İLETİM]
   - JSON veri paketi oluştur
   - Bluetooth üzerinden mobil uygulamaya gönder
   ↓
8. [RESET] IDLE moduna dön
```

## Kaza Algılama Algoritması

### Çoklu Sensör Füzyonu
1. **SW-420 Tetiklemesi:** Hızlı ön filtre (10ms tepki)
2. **MPU6050 İvme:** Darbe şiddeti analizi (±8g aralık)
3. **MPU6050 Gyro:** Dönüş/yuvarlanma tespiti (±500°/s)
4. **Zaman Serisi:** Serbest düşüş + darbe kombinasyonu

### Algılama Kriterleri

#### 1. Darbe (IMPACT)
- İvme > 5g (yüksek eşik)
- VEYA İvme > 3g + SW-420 tetiklendi

#### 2. Düşme (FALL)
- Serbest düşüş tespit (ivme < 0.5g)
- Minimum 200ms süre
- Ardından darbe (ivme > 3g)

#### 3. Yuvarlanma (ROLL)
- Gyro > 300°/s (ani dönüş)

#### 4. Çarpışma (COLLISION)
- Darbe + Yüksek dönüş kombinasyonu

### Yanlış Alarm Önleme
- Debounce filtresi (50ms)
- Hareketli ortalama (10 örnek)
- Çoklu doğrulama (3 ardışık onay)
- Minimum süre kontrolü (50ms)
- Titreşim sensörü çapraz doğrulama

## Bluetooth Veri Gönderimi (HC-05)

### JSON Veri Formatı
```json
{
  "device_id": "KASK_001",
  "timestamp": 1734451200,
  "crash_detected": true,
  "crash_type": "IMPACT",
  "impact_force": 7.8,
  "max_rotation": 245.0,
  "accel_x": 5.2,
  "accel_y": -3.1,
  "accel_z": 8.7,
  "gyro_x": 245.0,
  "gyro_y": -180.0,
  "gyro_z": 120.0,
  "temperature": 28.5,
  "vibration_trigger": true
}
```

## Yapılandırma

### system_config.h İçinde Düzenlenebilir Parametreler

#### Kaza Eşik Değerleri
```c
#define CRASH_THRESHOLD_HIGH        5.0f    // g cinsinden
#define CRASH_THRESHOLD_MEDIUM      3.0f
#define FREEFALL_THRESHOLD          0.5f
#define GYRO_THRESHOLD_HIGH         300.0f  // °/s cinsinden
```

#### MPU6050 Ayarları
```c
#define MPU6050_ACCEL_RANGE    8      // ±8g
#define MPU6050_GYRO_RANGE     500    // ±500°/s
#define MPU6050_SAMPLE_RATE    100    // Hz
```

## Kurulum ve Derleme

### 1. Gereksinimler
- Visual Studio Code
- PlatformIO extension
- ST-Link driver (Nucleo için)

### 2. Projeyi Açma
```bash
cd mpu6050
code .
```

### 3. Derleme
PlatformIO: Build (Ctrl+Alt+B)
```bash
pio run
```

### 4. Yükleme
PlatformIO: Upload (Ctrl+Alt+U)
```bash
pio run --target upload
```

### 5. Serial Monitor
PlatformIO: Serial Monitor (Ctrl+Alt+S)
```bash
pio device monitor
```

## Kalibrasyon

### MPU6050 Kalibrasyonu
1. Kaskı düz, stabil yüzeye koyun
2. Sistem başlatıldığında otomatik kalibrasyon başlar
3. 1000 örnek alınır (~2 saniye)
4. Offset değerleri hesaplanır

```
[MPU6050] Starting calibration...
[MPU6050] Place sensor on flat, stable surface
[MPU6050] Do not move for 2 seconds
....................
[MPU6050] Calibration complete (1000 samples)
[MPU6050] Accel offsets: X=0.023, Y=-0.015, Z=0.012
[MPU6050] Gyro offsets: X=1.234, Y=-0.567, Z=0.891
```

### SW-420 Hassasiyet Ayarı
1. Sensör üzerindeki potansiyometreyi bulun (küçük vida)
2. Test modunu çalıştırın (opsiyonel):
```c
Vibration_Sensitivity_Test(&vibration_sensor, 10000);
```
3. Ayar:
   - **Çok hassas:** Potansiyometre saat yönü tersine (↺)
   - **Az hassas:** Potansiyometre saat yönü (↻)
4. Optimal: Normal yürüyüşte tetiklenmemeli, hafif vuruşta tetiklenmeli

## Test ve Doğrulama

### 1. Sensör Testi
```c
// MPU6050 test
MPU6050_Read_All(&mpu6050, &sensor_data);
printf("Accel: %.2f g, Gyro: %.2f °/s\n", 
       sensor_data.accel_magnitude, 
       Vector_Magnitude(sensor_data.gyro));

// SW-420 test
Vibration_Print_Stats(&vibration_sensor);
```

### 2. Kaza Simülasyonu
- Hafif vuruş (masaya tıklama)
- Düşme testi (1 metre yükseklikten)
- Yan darbe (kaskı yandan vurun)
- Yuvarlanma (kaskı hızlıca çevirin)

## Troubleshooting

### MPU6050 Bulunamıyor
```
[ERROR] MPU6050 Device not found at address 0x68
```
**Çözüm:**
1. I2C bağlantılarını kontrol edin (SCL/SDA)
2. Pull-up resistor var mı? (genelde dahili)
3. Farklı adres deneyin: `0x69` (AD0=VCC)
4. I2C tarayıcı kullanın

### Yanlış Alarm Çok Fazla
```
[CRASH] False alarm detected
```
**Çözüm:**
1. SW-420 hassasiyetini azaltın (↻)
2. Eşik değerlerini artırın (`CRASH_THRESHOLD_HIGH`)
3. Kalibrasyon tekrarlayın
4. Debounce süresini artırın

### Gerçek Kaza Algılanmıyor
```
No crash detected on impact
```
**Çözüm:**
1. SW-420 hassasiyetini artırın (↺)
2. Eşik değerlerini azaltın
3. MPU6050 aralığını artırın (±16g)
4. Debug mesajlarını aktif edin

## Debug Modları

### system_config.h içinde:
```c
#define DEBUG_ENABLE                1    // Genel debug
#define DEBUG_SENSOR_RAW_DATA       1    // Ham sensör verisi
#define DEBUG_CRASH_ALGORITHM       1    // Kaza algoritması
```

### Serial Monitor Çıktısı
```
[SYSTEM] Initialization complete!
[VIBRATION] Triggered! Starting monitoring...
[MONITOR] Accel: 5.23g, Gyro: 245.67°/s
[CRASH] Impact=1, Fall=0, Roll=0 | Accel=5.23, Gyro=245.67
[CRASH] *** CONFIRMED *** Type: IMPACT, Force: 5.23g
[BT] Sending crash data: {...}
```

## Güç Tüketimi

| Mod | Akım | Açıklama |
|-----|------|----------|
| IDLE | ~5mA | SW-420 aktif, diğerleri sleep |
| MONITORING | ~15mA | MPU6050 100Hz okuma |
| ALERT | ~60-130mA | Bluetooth aktif veri gönderimi (cihaza göre) |

**Pil Ömrü Tahmini:**
- 1000mAh pil ile ~48 saat sürekli çalışma
- Kaza başına ~10 saniye aktif mod
- Günde 5 kaza varsayımıyla ~30 gün

## Geliştirme Önerileri

### 1. SD Kart Loglama
- Sürekli veri kaydı
- SPI interface
- Post-crash analizi

### 2. Machine Learning
- TinyML modeli
- Daha akıllı kaza tespiti
- STM32CubeAI kullanımı

### 3. Mobil Uygulama
- Alarm/uyarı deneyimi
- Gerçek zamanlı izleme
- Backend entegrasyonu (opsiyonel)

### 4. Gelişmiş Filtreler
- Kalman filter
- Complementary filter
- Madgwick/Mahony algoritması

## Lisans
Bu proje eğitim amaçlıdır. Ticari kullanım için geliştirici ile iletişime geçin.

## Yazar
- **Tarih:** 17 Aralık 2025
- **Platform:** STM32 Nucleo L476RG
- **Framework:** STM32Cube HAL
- **IDE:** Visual Studio Code + PlatformIO

## Referanslar
- [MPU6050 Datasheet](https://invensense.tdk.com/products/motion-tracking/6-axis/mpu-6050/)
- [STM32L476RG Reference Manual](https://www.st.com/resource/en/reference_manual/dm00083560.pdf)
