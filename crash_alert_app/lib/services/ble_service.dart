import 'dart:async';
import 'dart:convert';
import 'dart:typed_data';

import 'package:flutter/foundation.dart' show debugPrint, kIsWeb;
import 'package:flutter_bluetooth_serial/flutter_bluetooth_serial.dart';
import 'package:permission_handler/permission_handler.dart';

import '../models/crash_event.dart';

/// Bluetooth Classic (HC-05) servis yöneticisi.
///
/// Not: Bu dosyada isimler (BleService/BleConnectionState/BleRawCrashData)
/// mevcut UI ve CrashManager ile uyumluluk için korunmuştur.
class BleService {
  BluetoothConnection? _connection;
  StreamSubscription<Uint8List>? _inputSubscription;

  bool _disposed = false;

  bool _isConnecting = false;
  bool _isScanning = false;

  final _connectionStateController = StreamController<BleConnectionState>.broadcast();
  final _crashEventController = StreamController<BleRawCrashData>.broadcast();

  Stream<BleConnectionState> get connectionStateStream => _connectionStateController.stream;
  Stream<BleRawCrashData> get crashEventStream => _crashEventController.stream;

  BleConnectionState _currentState = BleConnectionState.disconnected;

  BleConnectionState get currentState => _currentState;
  bool get isConnected => _currentState == BleConnectionState.connected;

  // Gelen UART akışı hem metin hem de binary içerebilir.
  // JSON objelerini çıkarmak için basit bir brace parser kullanıyoruz.
  final StringBuffer _textBuffer = StringBuffer();
  bool _jsonCollecting = false;
  int _braceDepth = 0;

  /// Android'de eşleşmiş (bonded) Bluetooth cihazlarını getirir.
  ///
  /// UI tarafında cihaz seçimi için kullanılır.
  Future<List<BluetoothDevice>> getBondedDevices() async {
    if (kIsWeb) return const <BluetoothDevice>[];

    await _ensureRuntimePermissions();

    final bt = FlutterBluetoothSerial.instance;
    final enabled = await bt.isEnabled;
    if (enabled != true) {
      await bt.requestEnable();
    }

    final devices = await bt.getBondedDevices();
    return devices;
  }

  /// "Tarama" başlat: Android'de eşleşmiş cihazlardan HC-05'i bulup bağlanır.
  Future<void> startScan({Duration timeout = const Duration(seconds: 10)}) async {
    if (_isScanning || _isConnecting || isConnected) return;

    if (kIsWeb) {
      debugPrint('[BT] Web hedefinde Bluetooth Classic desteklenmiyor. Android cihazda deneyin.');
      _updateState(BleConnectionState.error);
      return;
    }

    _isScanning = true;
    _updateState(BleConnectionState.scanning);

    try {
      final devices = await getBondedDevices();

      // Sadece HC-05 (veya HC05) hedefle. Daha geniş eşleştirme (KASK/CRASH)
      // rastgele farklı cihazlara bağlanmaya sebep olabiliyor.
      final hc05 = devices.where((d) {
        final name = (d.name ?? '').toUpperCase();
        return name.contains('HC-05') || name.contains('HC05');
      }).toList();

      if (hc05.isEmpty) {
        debugPrint('[BT] Eşleşmiş cihazlarda HC-05 bulunamadı. Önce Android Bluetooth ayarlarından eşleştir.');
        _updateState(BleConnectionState.disconnected);
        return;
      }

      if (hc05.length > 1) {
        debugPrint('[BT] Birden fazla HC-05 bulundu. Uygulamada cihaz seçerek bağlanın.');
        _updateState(BleConnectionState.disconnected);
        return;
      }

      final target = hc05.first;
      debugPrint('[BT] Hedef cihaz: ${target.name} (${target.address})');
      await connectToDevice(target.address);
    } catch (e) {
      debugPrint('[BT] Tarama/bağlantı hazırlık hatası: $e');
      _updateState(BleConnectionState.error);
    } finally {
      _isScanning = false;
    }

    // Basit timeout: hâlâ bağlanamadıysa disconnected'e dön.
    Future.delayed(timeout, () {
      if (!isConnected && _currentState == BleConnectionState.scanning) {
        _updateState(BleConnectionState.disconnected);
      }
    });
  }

  Future<void> stopScan() async {
    _isScanning = false;
  }

  /// Cihaza bağlan (Bluetooth address).
  Future<void> connectToDevice(String deviceId) async {
    if (_isConnecting) return;

    if (kIsWeb) {
      debugPrint('[BT] Web hedefinde Bluetooth Classic desteklenmiyor. Android cihazda deneyin.');
      _updateState(BleConnectionState.error);
      return;
    }

    _isConnecting = true;
    _updateState(BleConnectionState.connecting);

    try {
      await _ensureRuntimePermissions();

      await _cleanup();
      _connection = await _connectWithRetry(deviceId);
      _updateState(BleConnectionState.connected);
      _subscribeToInput();
    } catch (e) {
      debugPrint('[BT] Bağlantı hatası: $e');
      _updateState(BleConnectionState.error);
      await _cleanup();
    } finally {
      _isConnecting = false;
    }
  }

  Future<void> _ensureRuntimePermissions() async {
    if (kIsWeb) {
      // permission_handler bluetooth izinleri web'de uygulanmıyor.
      return;
    }

    // Android 12+ Bluetooth izinleri runtime ister.
    // permission_handler eski Android sürümlerinde bunları otomatik no-op yapar.
    final permissions = <Permission>[
      Permission.bluetoothConnect,
      Permission.bluetoothScan,
      Permission.location,
      Permission.notification,
    ];

    for (final p in permissions) {
      final status = await p.status;
      if (status.isDenied) {
        await p.request();
      }
    }
  }

  Future<BluetoothConnection> _connectWithRetry(String address) async {
    try {
      return await BluetoothConnection.toAddress(address);
    } catch (e) {
      // HC-05 bazen ilk denemede socket kapanabiliyor; kısa bir bekleme ile bir kez daha dene.
      await Future.delayed(const Duration(milliseconds: 800));
      return await BluetoothConnection.toAddress(address);
    }
  }

  void _subscribeToInput() {
    final input = _connection?.input;
    if (input == null) return;

    _inputSubscription = input.listen(
      (data) {
        // Binary+text karışık gelebilir; UTF8'i bozmamak için allowMalformed.
        final chunk = utf8.decode(data, allowMalformed: true);
        _ingestText(chunk);
      },
      onDone: () {
        debugPrint('[BT] Bağlantı kapandı');
        _updateState(BleConnectionState.disconnected);
      },
      onError: (e) {
        debugPrint('[BT] Input hatası: $e');
        _updateState(BleConnectionState.error);
      },
      cancelOnError: true,
    );
  }

  void _ingestText(String chunk) {
    for (int i = 0; i < chunk.length; i++) {
      final ch = chunk[i];

      if (!_jsonCollecting) {
        if (ch == '{') {
          _jsonCollecting = true;
          _braceDepth = 1;
          _textBuffer.clear();
          _textBuffer.write(ch);
        }
        continue;
      }

      // collecting
      _textBuffer.write(ch);
      if (ch == '{') {
        _braceDepth++;
      } else if (ch == '}') {
        _braceDepth--;
        if (_braceDepth <= 0) {
          final jsonStr = _textBuffer.toString();
          _jsonCollecting = false;
          _braceDepth = 0;
          _tryParseCrashJson(jsonStr);
        }
      }
    }
  }

  void _tryParseCrashJson(String jsonStr) {
    try {
      final decoded = jsonDecode(jsonStr);
      if (decoded is! Map<String, dynamic>) return;

      final crashDetected = decoded['crash_detected'] == true;
      if (!crashDetected) return;

      final impact = (decoded['impact_force'] is num) ? (decoded['impact_force'] as num).toDouble() : null;
      final rotation = (decoded['max_rotation'] is num) ? (decoded['max_rotation'] as num).toDouble() : null;
      final ts = (decoded['timestamp'] is num) ? (decoded['timestamp'] as num).toInt() : DateTime.now().millisecondsSinceEpoch;

      // Firmware tarafında crash_type string geliyor ("IMPACT", "FALL"...) -> enum'a map.
      final typeStr = (decoded['type'] ?? '').toString().toUpperCase();
      CrashType type = CrashType.unknown;
      if (typeStr.contains('IMPACT')) type = CrashType.impact;
      if (typeStr.contains('FALL')) type = CrashType.fall;
      if (typeStr.contains('COLLISION')) type = CrashType.collision;
      if (typeStr.contains('ROLL')) type = CrashType.roll;

      if (_disposed || _crashEventController.isClosed) return;

      _crashEventController.add(
        BleRawCrashData(
          timestampMs: ts,
          impactForceG: impact ?? 0,
          gyroRotationDps: rotation ?? 0,
          crashType: type,
          batteryLevel: 100,
        ),
      );
    } catch (e) {
      // JSON olmayan / yarım payload'lar olabilir.
      debugPrint('[BT] JSON parse hatası: $e');
    }
  }

  Future<void> disconnect() async {
    await _cleanup();
    _updateState(BleConnectionState.disconnected);
  }

  void _updateState(BleConnectionState newState) {
    if (_disposed || _connectionStateController.isClosed) return;
    _currentState = newState;
    _connectionStateController.add(newState);
  }

  Future<void> _cleanup() async {
    await _inputSubscription?.cancel();
    _inputSubscription = null;

    try {
      _connection?.dispose();
    } catch (_) {}
    _connection = null;
  }

  void dispose() {
    _disposed = true;
    stopScan();
    unawaited(_cleanup());
    _connectionStateController.close();
    _crashEventController.close();
  }
}

/// BLE bağlantı durumları
enum BleConnectionState {
  disconnected,
  scanning,
  connecting,
  connected,
  error,
}

/// BLE'den gelen ham kaza verisi
class BleRawCrashData {
  final int timestampMs;
  final double impactForceG;
  final double gyroRotationDps;
  final CrashType crashType;
  final int batteryLevel;
  
  BleRawCrashData({
    required this.timestampMs,
    required this.impactForceG,
    required this.gyroRotationDps,
    required this.crashType,
    required this.batteryLevel,
  });
}
