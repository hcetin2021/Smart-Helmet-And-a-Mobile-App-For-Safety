// BLE sabitleri ve konfigürasyon
// Kart ile uygulama arasındaki sözleşme

class BleConstants {
  // Service ve Characteristic UUID'leri
  // Not: Gerçek BLE modülü geldiğinde bu UUID'ler kartın firmware'ine de yazılacak
  static const String serviceUuid = 'd0af0001-0000-4000-8000-000000000000';
  static const String crashAlertCharUuid = 'd0af0002-0000-4000-8000-000000000000';
  static const String ackCharUuid = 'd0af0003-0000-4000-8000-000000000000';
  
  // Cihaz arama kriterleri
  static const String deviceNamePrefix = 'CRASH_DEVICE';
  
  // Timeout süreleri (ms)
  static const int scanTimeout = 10000;
  static const int connectionTimeout = 15000;
  
  // Payload boyutları (byte)
  static const int crashAlertPayloadSize = 11;
  
  /// Crash Alert Payload Formatı (11 byte):
  /// - bytes[0-3]: timestamp (u32, little endian) - ms cinsinden
  /// - bytes[4-5]: impact force (u16, little endian) - centi-g (örn: 200 = 2.00g)
  /// - bytes[6-7]: gyro rotation (u16, little endian) - derece/saniye
  /// - bytes[8]: crash type (u8) - 0:none, 1:impact, 2:fall, 3:collision, 4:roll
  /// - bytes[9]: battery level (u8) - yüzde (0-100)
  /// - bytes[10]: reserved (u8) - gelecek kullanım için
}
