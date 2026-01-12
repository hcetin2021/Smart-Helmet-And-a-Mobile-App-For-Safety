# Crash Alert App (Flutter)

Bu uygulama, STM32 tabanlı kaza algılama kartından **HC‑05 Bluetooth Classic (SPP)** üzerinden gelen veriyi dinler ve **kaza tespit edildiğinde** kullanıcıyı uyarır.

## Özellikler

- HC‑05’e bağlanma (eşleşmiş cihazlar arasından seçerek)
- Kaza geldiğinde kırmızı alarm bannerı + **sesli alarm**
- Alarmı “Sustur” ile durdurma + **60 sn sonra otomatik kapanma**
- Konum alma ve “Haritada Aç” (adres/konum bilgisi)
- Opsiyonel: Firebase (FCM/Firestore) ve backend gönderimi (konfig varsa)

## Gereksinimler

- Flutter SDK (stable)
- Android cihaz (Bluetooth Classic gerekir; emülatörde çalışmaz)

## Hızlı Başlangıç

```bash
cd C:\Users\Baskan\Desktop\mpu6050\crash_alert_app
flutter pub get
flutter run
```

1) Telefon Bluetooth ayarlarından HC‑05’i eşleştir (PIN genelde `1234` veya `0000`).
2) Uygulamayı aç → cihaz listesinden HC‑05’i seç → bağlan.
3) Karttan kaza verisi geldiğinde alarm otomatik tetiklenir.

## Karttan Beklenen Veri (Özet)

Uygulama, seri akış içinde `{ ... }` formatındaki JSON objelerini yakalar. `crash_detected: true` olduğunda event işlenir.

Örnek payload:

```json
{
	"crash_detected": true,
	"impact_force": 2.3,
	"max_rotation": 180.0,
	"timestamp": 1700000000000,
	"type": "IMPACT"
}
```

## İzinler

Android sürümüne göre uygulama sizden şunları isteyebilir:

- Bluetooth izinleri (Android 12+)
- Konum izni (konum/adres/harita için)
- Bildirim izni (Android 13+)

## Opsiyonel Entegrasyonlar

- Firebase: Android’da `google-services.json` eklenirse FCM/Firestore özellikleri devreye girer. Config yoksa uygulama çalışır; log’larda Firebase init hatası görülebilir.
- Backend URL: `lib/services/api_service.dart` içindeki `baseUrl` konfigürasyonu yapılırsa crash event’leri backend’e gönderilebilir.

## Sorun Giderme

- **HC‑05 listede yok / bağlanmıyor:** Önce telefonda eşleştirildiğinden (bonded) ve Bluetooth izinlerinin verildiğinden emin ol.
- **Kaza algılanmıyor:** Kartın JSON içinde `crash_detected: true` gönderdiğini doğrula; JSON’un bütün geldiğine dikkat et.
- **Konum alınamıyor:** Konum izni ve GPS açık olmalı; kapalı alanda GPS zayıf olabilir.

## Dokümantasyon

- Kurulum adımları: `SETUP_TR.md`
