import 'package:flutter_local_notifications/flutter_local_notifications.dart';

import '../models/crash_event.dart';

class NotificationService {
  NotificationService._();

  static final NotificationService instance = NotificationService._();

  final FlutterLocalNotificationsPlugin _plugin = FlutterLocalNotificationsPlugin();

  static const String _channelId = 'crash_alerts';
  static const String _channelName = 'Kaza Bildirimleri';
  static const String _channelDescription = 'Kaza algılandığında gösterilen bildirimler';

  Future<void> initialize() async {
    const androidInit = AndroidInitializationSettings('@mipmap/ic_launcher');

    const initSettings = InitializationSettings(android: androidInit);
    await _plugin.initialize(initSettings);

    const channel = AndroidNotificationChannel(
      _channelId,
      _channelName,
      description: _channelDescription,
      importance: Importance.max,
    );

    final androidPlugin = _plugin
        .resolvePlatformSpecificImplementation<AndroidFlutterLocalNotificationsPlugin>();
    await androidPlugin?.createNotificationChannel(channel);
  }

  Future<void> showCrashNotification(CrashEvent event) async {
    final title = 'Kaza Algılandı: ${event.crashType.label}';
    final body = [
      if (event.impactForce != null) 'Darbe: ${event.impactForce!.toStringAsFixed(2)}g',
      if (event.gyroRotation != null) 'Dönüş: ${event.gyroRotation!.toStringAsFixed(0)}°/s',
      'Konum: ${event.locationWithAdminString}',
    ].join(' | ');

    const androidDetails = AndroidNotificationDetails(
      _channelId,
      _channelName,
      channelDescription: _channelDescription,
      importance: Importance.max,
      priority: Priority.high,
      category: AndroidNotificationCategory.alarm,
    );

    const details = NotificationDetails(android: androidDetails);

    await _plugin.show(
      DateTime.now().millisecondsSinceEpoch ~/ 1000,
      title,
      body,
      details,
    );
  }
}
