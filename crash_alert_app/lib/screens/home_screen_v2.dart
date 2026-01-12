import 'dart:async';

import 'package:flutter/material.dart';
import 'package:flutter/foundation.dart' show debugPrint, kIsWeb;
import 'package:flutter_bluetooth_serial/flutter_bluetooth_serial.dart';
import 'package:url_launcher/url_launcher.dart';

import '../models/crash_event.dart';
import '../services/ble_service.dart';
import '../services/alarm_service.dart';
import '../services/crash_manager.dart';
import '../services/firebase_service.dart';

class HomeScreenV2 extends StatefulWidget {
  const HomeScreenV2({super.key});

  @override
  State<HomeScreenV2> createState() => _HomeScreenV2State();
}

class _HomeScreenV2State extends State<HomeScreenV2> {
  final CrashManager _crashManager = CrashManager();
  final FirebaseService _firebaseService = FirebaseService();
  final AlarmService _alarmService = AlarmService.instance;

  BleConnectionState _connectionState = BleConnectionState.disconnected;
  List<CrashEvent> _crashEvents = [];
  bool _alarmActive = false;
  StreamSubscription<bool>? _alarmSub;

  @override
  void initState() {
    super.initState();
    _initialize();
  }

  Future<void> _initialize() async {
    _alarmActive = _alarmService.isActive;
    _alarmSub = _alarmService.activeStream.listen((active) {
      if (!mounted) return;
      setState(() {
        _alarmActive = active;
      });
    });

    // Canlı crash event'lerini dinle (Android/BT veya test crash). Firebase olmasa bile listede göster.
    _crashManager.crashEventStream.listen((event) {
      if (!mounted) return;
      setState(() {
        _crashEvents = _mergeEvents([event], _crashEvents);
      });
    });

    // Firebase'i başlat
    if (!kIsWeb) {
      try {
        await _firebaseService.initialize();

        // Firestore'dan crash event stream'i dinle
        _firebaseService.getCrashEventsStream(limit: 20).listen((events) {
          if (mounted) {
            setState(() {
              _crashEvents = _mergeEvents(events, _crashEvents);
            });
          }
        });
      } catch (e) {
        debugPrint('[HomeV2] Firebase başlatılamadı: $e');
      }
    }

    // BLE bağlantı durumunu dinle
    _crashManager.bleService.connectionStateStream.listen((state) {
      if (mounted) {
        setState(() {
          _connectionState = state;
        });
      }
    });

    // Konum izni iste
    await _crashManager.locationService.requestPermissions();
  }

  @override
  void dispose() {
    _alarmSub?.cancel();
    _crashManager.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: const Text('Kaza Bildirim Sistemi'),
        elevation: 2,
      ),
      body: Column(
        children: [
          if (_alarmActive) _buildAlarmBanner(),
          _buildConnectionCard(),
          const Divider(height: 1),
          Expanded(child: _buildCrashList()),
        ],
      ),
    );
  }

  Widget _buildAlarmBanner() {
    return Container(
      width: double.infinity,
      margin: const EdgeInsets.fromLTRB(16, 16, 16, 0),
      padding: const EdgeInsets.all(12),
      decoration: BoxDecoration(
        color: Colors.red.shade700,
        borderRadius: BorderRadius.circular(12),
      ),
      child: Row(
        children: [
          const Icon(Icons.notification_important, color: Colors.white),
          const SizedBox(width: 8),
          const Icon(Icons.warning_rounded, color: Colors.white),
          const SizedBox(width: 8),
          const Expanded(
            child: Text(
              'ALARM! Kaza algılandı.\n60 sn içinde otomatik kapanır.',
              style: TextStyle(color: Colors.white, fontWeight: FontWeight.w600),
            ),
          ),
          const SizedBox(width: 8),
          TextButton(
            onPressed: () => _alarmService.stop(),
            style: TextButton.styleFrom(
              foregroundColor: Colors.white,
            ),
            child: const Text('Sustur'),
          ),
        ],
      ),
    );
  }

  Widget _buildConnectionCard() {
    final isConnected = _connectionState == BleConnectionState.connected;
    final isScanning = _connectionState == BleConnectionState.scanning;

    IconData icon;
    Color color;
    String statusText;

    switch (_connectionState) {
      case BleConnectionState.connected:
        icon = Icons.bluetooth_connected;
        color = Colors.green;
        statusText = 'Bağlı';
        break;
      case BleConnectionState.connecting:
        icon = Icons.bluetooth_searching;
        color = Colors.orange;
        statusText = 'Bağlanıyor...';
        break;
      case BleConnectionState.scanning:
        icon = Icons.bluetooth_searching;
        color = Colors.blue;
        statusText = 'Taranıyor...';
        break;
      case BleConnectionState.error:
        icon = Icons.bluetooth_disabled;
        color = Colors.red;
        statusText = 'Hata';
        break;
      default:
        icon = Icons.bluetooth;
        color = Colors.grey;
        statusText = 'Bağlı Değil';
    }

    return Card(
      margin: const EdgeInsets.all(16),
      child: Padding(
        padding: const EdgeInsets.all(16),
        child: Row(
          children: [
            Icon(icon, size: 48, color: color),
            const SizedBox(width: 16),
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(
                    'Cihaz Durumu',
                    style: Theme.of(context).textTheme.titleMedium,
                  ),
                  const SizedBox(height: 4),
                  Text(
                    statusText,
                    style: TextStyle(color: color, fontWeight: FontWeight.bold),
                  ),
                ],
              ),
            ),
            if (!isConnected && !isScanning)
              ElevatedButton.icon(
                onPressed: () => _connectWithPicker(context),
                icon: const Icon(Icons.search),
                label: const Text('Bağlan'),
              ),
            if (isConnected)
              IconButton(
                onPressed: () => _crashManager.disconnect(),
                icon: const Icon(Icons.close),
                color: Colors.red,
              ),
          ],
        ),
      ),
    );
  }

  Future<void> _connectWithPicker(BuildContext context) async {
    if (kIsWeb) {
      ScaffoldMessenger.of(context).showSnackBar(
        const SnackBar(content: Text('Web hedefinde Bluetooth Classic desteklenmiyor. Android cihazda deneyin.')),
      );
      return;
    }

    List<BluetoothDevice> devices;
    try {
      devices = await _crashManager.bleService.getBondedDevices();
    } catch (e) {
      if (!context.mounted) return;
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(content: Text('Bluetooth cihazları alınamadı: $e')),
      );
      return;
    }

    if (!context.mounted) return;

    if (devices.isEmpty) {
      ScaffoldMessenger.of(context).showSnackBar(
        const SnackBar(content: Text('Eşleşmiş Bluetooth cihazı bulunamadı. Önce Android ayarlarından HC-05 ile eşleştir.')),
      );
      return;
    }

    // HC-05 varsa listede üste al.
    devices.sort((a, b) {
      int score(BluetoothDevice d) {
        final name = (d.name ?? '').toUpperCase();
        if (name.contains('HC-05') || name.contains('HC05')) return 0;
        return 1;
      }

      final sa = score(a);
      final sb = score(b);
      if (sa != sb) return sa - sb;

      final an = (a.name ?? '').toLowerCase();
      final bn = (b.name ?? '').toLowerCase();
      return an.compareTo(bn);
    });

    final selected = await showDialog<BluetoothDevice>(
      context: context,
      builder: (ctx) {
        return SimpleDialog(
          title: const Text('Bluetooth cihaz seç'),
          children: [
            ...devices.map((d) {
              final name = (d.name == null || d.name!.trim().isEmpty) ? '(isimsiz cihaz)' : d.name!.trim();
              return SimpleDialogOption(
                onPressed: () => Navigator.of(ctx).pop(d),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(name, style: Theme.of(ctx).textTheme.bodyLarge),
                    const SizedBox(height: 2),
                    Text(d.address, style: Theme.of(ctx).textTheme.bodySmall),
                  ],
                ),
              );
            }),
            const SizedBox(height: 8),
            SimpleDialogOption(
              onPressed: () => Navigator.of(ctx).pop(null),
              child: const Text('İptal'),
            ),
          ],
        );
      },
    );

    if (selected == null) return;

    await _crashManager.startScanning(deviceAddress: selected.address);
  }

  Widget _buildCrashList() {
    if (_crashEvents.isEmpty) {
      return Center(
        child: Column(
          mainAxisAlignment: MainAxisAlignment.center,
          children: [
            Icon(Icons.inbox, size: 64, color: Colors.grey[400]),
            const SizedBox(height: 16),
            Text(
              'Henüz kaza bildirimi yok',
              style: TextStyle(color: Colors.grey[600]),
            ),
          ],
        ),
      );
    }

    return ListView.builder(
      itemCount: _crashEvents.length,
      padding: const EdgeInsets.symmetric(vertical: 8),
      itemBuilder: (context, index) {
        final event = _crashEvents[index];
        return _buildCrashCard(event);
      },
    );
  }

  List<CrashEvent> _mergeEvents(List<CrashEvent> incoming, List<CrashEvent> existing) {
    final map = <String, CrashEvent>{};

    String keyOf(CrashEvent e) => '${e.deviceId}-${e.timestamp.millisecondsSinceEpoch}';

    for (final e in existing) {
      map[keyOf(e)] = e;
    }
    for (final e in incoming) {
      map[keyOf(e)] = e;
    }

    final merged = map.values.toList();
    merged.sort((a, b) => b.timestamp.compareTo(a.timestamp));
    return merged;
  }

  Widget _buildCrashCard(CrashEvent event) {
    final formattedTime = _formatDateTime(event.timestamp);

    return Card(
      margin: const EdgeInsets.symmetric(horizontal: 16, vertical: 8),
      child: InkWell(
        onTap: () => _openMaps(event),
        child: Padding(
          padding: const EdgeInsets.all(16),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Row(
                children: [
                  Icon(
                    _getCrashIcon(event.crashType),
                    color: Colors.red,
                    size: 32,
                  ),
                  const SizedBox(width: 12),
                  Expanded(
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        Text(
                          event.crashType.label,
                          style: const TextStyle(
                            fontSize: 18,
                            fontWeight: FontWeight.bold,
                          ),
                        ),
                        Text(
                          event.deviceId,
                          style: TextStyle(
                            color: Colors.grey[600],
                            fontSize: 14,
                          ),
                        ),
                      ],
                    ),
                  ),
                  Text(
                    formattedTime,
                    style: TextStyle(color: Colors.grey[600]),
                  ),
                ],
              ),
              const SizedBox(height: 12),
              _buildInfoRow(Icons.location_on, event.locationWithAdminString),
              if (event.impactForce != null)
                _buildInfoRow(Icons.speed, '${event.impactForce!.toStringAsFixed(2)}g'),
              if (event.gyroRotation != null)
                _buildInfoRow(Icons.rotate_right, '${event.gyroRotation!.toStringAsFixed(0)}°/s'),
              if (event.batteryLevel != null)
                _buildInfoRow(Icons.battery_std, '%${event.batteryLevel}'),
              const SizedBox(height: 8),
              Align(
                alignment: Alignment.centerRight,
                child: TextButton.icon(
                  onPressed: () => _openMaps(event),
                  icon: const Icon(Icons.map),
                  label: const Text('Haritada Aç'),
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }

  // V2 farkı: uzun metinlerde taşmayı engelle.
  Widget _buildInfoRow(IconData icon, String text) {
    return Padding(
      padding: const EdgeInsets.only(top: 4),
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Icon(icon, size: 16, color: Colors.grey[600]),
          const SizedBox(width: 8),
          Expanded(
            child: Text(
              text,
              softWrap: true,
            ),
          ),
        ],
      ),
    );
  }

  Future<void> _openMaps(CrashEvent event) async {
    final lat = event.latitude;
    final lon = event.longitude;

    final label = Uri.encodeComponent('Kaza');
    final geoUri = Uri.parse('geo:$lat,$lon?q=$lat,$lon($label)');

    try {
      final ok = await launchUrl(geoUri, mode: LaunchMode.externalApplication);
      if (ok) return;
    } catch (_) {
      // Fallback aşağıda.
    }

    final webUri = Uri.parse(event.mapsUrl);
    try {
      await launchUrl(webUri, mode: LaunchMode.externalApplication);
    } catch (_) {
      if (!mounted) return;
      ScaffoldMessenger.of(context).showSnackBar(
        const SnackBar(content: Text('Harita açılamadı')),
      );
    }
  }

  IconData _getCrashIcon(CrashType type) {
    switch (type) {
      case CrashType.impact:
        return Icons.warning;
      case CrashType.fall:
        return Icons.arrow_downward;
      case CrashType.collision:
        return Icons.car_crash;
      case CrashType.roll:
        return Icons.rotate_right;
      default:
        return Icons.error;
    }
  }

  String _formatDateTime(DateTime dt) {
    final now = DateTime.now();
    final diff = now.difference(dt);

    if (diff.inMinutes < 1) return 'Şimdi';
    if (diff.inHours < 1) return '${diff.inMinutes}dk önce';
    if (diff.inDays < 1) return '${diff.inHours}sa önce';

    return '${dt.day}/${dt.month}/${dt.year}';
  }
}
