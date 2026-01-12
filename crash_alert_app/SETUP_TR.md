# Kaza Bildirim Sistemi - Kurulum Rehberi (TR)

Bu repo içindeki Flutter uygulaması, **HC-05 Bluetooth Classic (SPP)** üzerinden STM32’den gelen kaza verisini dinler.

Uygulama **kaza algılayınca**:
- Kırmızı bir alarm bannerı gösterir
- Alarm sesi çalar ("Sustur" ile durdurulabilir)
- Alarmı 60 saniye içinde otomatik durdurur

Not: Uygulamada artık “Test Kazası” butonu yok; test için karttan gerçek bir crash payload’ı gelmesi gerekir.

## Gereksinimler

- Flutter SDK (stable)
- Android Studio / Android SDK
- Android cihaz (Bluetooth Classic gerekli; emülatörde çalışmaz)

## Kurulum

1) Paketleri indir

```bash
cd C:\Users\Baskan\Desktop\mpu6050\crash_alert_app
flutter pub get
```

2) Android cihazda çalıştır

```bash
flutter run
```

3) Telefon ile HC-05 eşleştir

- Android Ayarlar → Bluetooth → HC-05’i eşleştir
- PIN genelde `1234` veya `0000`

4) Uygulamada bağlan

- Uygulama içinden HC-05’i seçip bağlan
- Bağlantı sonrası karttan gelen JSON içindeki `crash_detected: true` event’lerini dinler

## Karttan Beklenen Veri Formatı

Uygulama, HC-05 üzerinden gelen UART metni içinde **JSON obje** yakalayıp parse eder.

Minimum örnek:

```json
{
  "crash_detected": true,
  "impact_force": 2.3,
  "max_rotation": 180.0,
  "timestamp": 1700000000000,
  "type": "IMPACT"
}
```

Alanlar:
- `crash_detected` (bool): `true` olunca event işlenir
- `impact_force` (num): g cinsinden
- `max_rotation` (num): dps cinsinden
- `timestamp` (num, opsiyonel): ms epoch; yoksa uygulama kendi zamanını kullanır
- `type` (string, opsiyonel): `IMPACT`, `FALL`, `COLLISION`, `ROLL` (tanınmazsa `unknown`)

## Android İzinleri

Manifest tarafı projede zaten güncel. Çalıştırınca Android şunları isteyebilir:
- Bluetooth izinleri (Android 12+)
- Konum izni (konum + harita açma için)
- Bildirim izni (Android 13+)

İzinleri reddederseniz cihaz listeleme/konum/bildirim özellikleri kısıtlanır.

## Opsiyonel: Firebase (FCM + Firestore)

Bu uygulamada Firebase **opsiyonel**. Firebase config yoksa uygulama çalışmaya devam eder; sadece init aşamasında log’larda hata görebilirsiniz.

Firebase’i aktif etmek için (Android):

1) Firebase Console’da proje oluşturun ve Android app ekleyin
- Package name: `com.example.crash_alert_app`

2) `google-services.json` dosyasını indirin ve şuraya koyun:
- `crash_alert_app/android/app/google-services.json`

3) Tekrar çalıştırın:

```bash
flutter clean
flutter pub get
flutter run
```

## Opsiyonel: Backend URL

Backend entegrasyonu kullanacaksanız, URL’yi şu dosyada güncelleyin:
- `lib/services/api_service.dart` içindeki `baseUrl = 'YOUR_CLOUD_FUNCTION_URL'`

Backend kurulu değilse/URL boşsa uygulama backend’e istek atlaması yapar.

## Dosya Yapısı (Özet)

```
lib/
├── models/
│   └── crash_event.dart
├── services/
│   ├── ble_service.dart           # BT Classic (HC-05) bağlantı + JSON parse
│   ├── location_service.dart      # Konum
│   ├── alarm_service.dart         # Alarm sesi + 60sn auto-stop
│   ├── api_service.dart           # (opsiyonel) backend
│   ├── firebase_service.dart      # (opsiyonel) FCM/Firestore
│   └── crash_manager.dart         # Koordinatör
├── screens/
│   └── home_screen_v2.dart        # Aktif ana ekran
└── main.dart
```

## Sorun Giderme

**HC-05 listede çıkmıyor / bağlanmıyor:**
- Telefon Bluetooth’undan HC-05’i önce eşleştirin (bonded)
- Android 12+ için Bluetooth izinlerini verin
- HC-05’in adı farklıysa (HC05 gibi) adından emin olun

**Kaza algılanmıyor:**
- Kartın gerçekten JSON içinde `crash_detected: true` gönderdiğini doğrulayın
- JSON’un `{` ile başlayıp `}` ile bittiğinden emin olun (uygulama brace parser kullanıyor)

**Konum alınamıyor / adres gelmiyor:**
- Konum izni + GPS açık olmalı
- Kapalı alanda GPS zayıf olabilir

**Firebase init hatası görünüyor:**
- `google-services.json` doğru klasörde mi?
- Package name Firebase Console’da `com.example.crash_alert_app` ile aynı mı?
