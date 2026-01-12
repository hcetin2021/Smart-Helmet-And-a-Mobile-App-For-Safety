import 'dart:async';

import 'package:flutter/foundation.dart' show debugPrint;

import 'ble_service.dart';
import 'location_service.dart';
import 'api_service.dart';
import 'notification_service.dart';
import 'alarm_service.dart';
import '../models/crash_event.dart';

/// Ana kaza yönetim servisi - tüm servisleri koordine eder
class CrashManager {
  final BleService _bleService = BleService();
  final LocationService _locationService = LocationService();
  final ApiService _apiService = ApiService();
  final NotificationService _notificationService = NotificationService.instance;
  final AlarmService _alarmService = AlarmService.instance;

  final _crashEventController = StreamController<CrashEvent>.broadcast();
  
  static const String defaultDeviceId = 'CRASH_DEV_001';
  
  CrashManager() {
    _initializeCrashListener();
  }
  
  BleService get bleService => _bleService;
  LocationService get locationService => _locationService;
  Stream<CrashEvent> get crashEventStream => _crashEventController.stream;
  
  /// BLE'den gelen crash bildirimleri dinle
  void _initializeCrashListener() {
    _bleService.crashEventStream.listen((bleData) async {
      debugPrint('[Manager] Kaza bildirimi alındı, işleniyor...');
      await _handleCrashEvent(bleData);
    });
  }
  
  /// Kaza olayını işle: konum al + backend'e gönder
  Future<void> _handleCrashEvent(BleRawCrashData bleData) async {
    try {
      // 1. Konum al
      final position = await _locationService.getCurrentLocation();
      if (position == null) {
        debugPrint('[Manager] Konum alınamadı, kaza rapor edilemedi');
        return;
      }

      // 1b. İl/ilçe çöz (best-effort)
      final admin = await _locationService.reverseGeocode(position.latitude, position.longitude);
      
      // 2. CrashEvent oluştur
      final crashEvent = CrashEvent(
        deviceId: defaultDeviceId,
        timestamp: DateTime.now(),
        latitude: position.latitude,
        longitude: position.longitude,
        accuracy: position.accuracy,
        neighborhood: admin?.neighborhood,
        district: admin?.district,
        city: admin?.city,
        impactForce: bleData.impactForceG,
        gyroRotation: bleData.gyroRotationDps,
        crashType: bleData.crashType,
        batteryLevel: bleData.batteryLevel,
      );

      // UI tarafına anında ilet (Firestore/backend olmasa bile listede görünsün)
      _crashEventController.add(crashEvent);

      // 2. Alarmı başlat (kullanıcı susturmazsa 60sn sonra otomatik kapanır)
      _alarmService.start(autoStopAfter: const Duration(seconds: 60));

      // 2. Kullanıcıya anlık bildirim göster
      await _notificationService.showCrashNotification(crashEvent);
      
      // 3. Backend'e gönder (retry ile)
      debugPrint('[Manager] Backend\'e gönderiliyor...');
      final success = await _apiService.reportCrashWithRetry(crashEvent);
      
      if (success) {
        debugPrint('[Manager] ✓ Kaza başarıyla rapor edildi');
      } else {
        debugPrint('[Manager] ✗ Kaza rapor edilemedi');
        // TODO: Local storage'a kaydet, sonra tekrar dene
      }
      
    } catch (e) {
      debugPrint('[Manager] Kaza işleme hatası: $e');
    }
  }
  
  /// Test için manuel kaza tetikleme
  Future<void> triggerTestCrash() async {
    debugPrint('[Manager] Test kazası tetikleniyor...');
    
    final testData = BleRawCrashData(
      timestampMs: DateTime.now().millisecondsSinceEpoch,
      impactForceG: 3.5,
      gyroRotationDps: 180.0,
      crashType: CrashType.impact,
      batteryLevel: 85,
    );
    
    await _handleCrashEvent(testData);
  }
  
  /// Cihaz tarama başlat
  Future<void> startScanning({String? deviceAddress}) async {
    if (deviceAddress != null && deviceAddress.trim().isNotEmpty) {
      await _bleService.connectToDevice(deviceAddress.trim());
      return;
    }

    await _bleService.startScan();
  }
  
  /// Bağlantıyı kes
  Future<void> disconnect() async {
    await _bleService.disconnect();
  }
  
  /// Kaynakları temizle
  void dispose() {
    _bleService.dispose();
    _alarmService.stop();
    _crashEventController.close();
  }
}
