import 'dart:async';

import 'package:flutter/foundation.dart' show debugPrint;
import 'package:flutter_ringtone_player/flutter_ringtone_player.dart';

class AlarmService {
  AlarmService._();

  static final AlarmService instance = AlarmService._();

  final StreamController<bool> _activeController = StreamController<bool>.broadcast();
  Stream<bool> get activeStream => _activeController.stream;

  bool _isActive = false;
  bool get isActive => _isActive;

  Timer? _autoStopTimer;

  /// Starts an audible alarm and schedules an auto-stop.
  /// If already active, resets the auto-stop timer.
  void start({Duration autoStopAfter = const Duration(seconds: 60)}) {
    _autoStopTimer?.cancel();

    if (!_isActive) {
      _isActive = true;
      _activeController.add(true);

      try {
        FlutterRingtonePlayer().playAlarm(
          looping: true,
          volume: 1.0,
          asAlarm: true,
        );
      } catch (e) {
        debugPrint('[Alarm] playAlarm failed: $e');
      }
    }

    _autoStopTimer = Timer(autoStopAfter, () {
      stop();
    });
  }

  /// Stops the alarm immediately.
  void stop() {
    _autoStopTimer?.cancel();
    _autoStopTimer = null;

    if (!_isActive) return;

    _isActive = false;
    _activeController.add(false);

    try {
      FlutterRingtonePlayer().stop();
    } catch (e) {
      debugPrint('[Alarm] stop failed: $e');
    }
  }

  void dispose() {
    _autoStopTimer?.cancel();
    _autoStopTimer = null;
    _activeController.close();
  }
}
