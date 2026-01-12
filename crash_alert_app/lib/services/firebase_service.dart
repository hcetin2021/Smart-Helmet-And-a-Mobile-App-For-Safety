import 'dart:async';
import 'package:flutter/foundation.dart' show debugPrint, kIsWeb;
import 'package:firebase_core/firebase_core.dart';
import 'package:firebase_messaging/firebase_messaging.dart';
import 'package:cloud_firestore/cloud_firestore.dart';
import '../models/crash_event.dart';

/// Firebase servisi - FCM ve Firestore yönetimi
class FirebaseService {
  FirebaseMessaging? _messaging;
  FirebaseFirestore? _firestore;
  bool _initialized = false;
  
  static const String crashEventsCollection = 'crash_events';
  static const String alertsTopic = 'alerts';
  
  /// Firebase'i başlat
  Future<void> initialize() async {
    if (kIsWeb) {
      // Bu projede web için Firebase konfigürasyonu yok (firebase_options / index.html config).
      // Chrome üzerinde UI sanity-check için Firebase'i devre dışı bırakıyoruz.
      return;
    }

    try {
      await Firebase.initializeApp();

      _messaging = FirebaseMessaging.instance;
      _firestore = FirebaseFirestore.instance;
      _initialized = true;

      // FCM izinlerini iste
      final settings = await _messaging!.requestPermission(
        alert: true,
        badge: true,
        sound: true,
      );
      
      debugPrint('[Firebase] İzin durumu: ${settings.authorizationStatus}');
      
      // FCM token al (debug için)
      final token = await _messaging!.getToken();
      debugPrint('[Firebase] FCM Token: $token');
      
      // Topic'e subscribe ol
      await _messaging!.subscribeToTopic(alertsTopic);
      debugPrint('[Firebase] Topic abone olundu: $alertsTopic');
      
      // Bildirim handler'larını ayarla
      _setupNotificationHandlers();
      
    } catch (e) {
      debugPrint('[Firebase] Başlatma hatası: $e');
    }
  }
  
  /// Bildirim handler'larını ayarla
  void _setupNotificationHandlers() {
    // Uygulama foreground'da iken
    FirebaseMessaging.onMessage.listen((RemoteMessage message) {
      debugPrint('[Firebase] Foreground bildirim: ${message.notification?.title}');
      // TODO: Local notification göster veya UI güncelle
    });
    
    // Bildirime tıklanınca
    FirebaseMessaging.onMessageOpenedApp.listen((RemoteMessage message) {
      debugPrint('[Firebase] Bildirim açıldı: ${message.data}');
      // TODO: İlgili ekrana yönlendir
    });
  }
  
  /// Firestore'dan son kaza olaylarını al
  Stream<List<CrashEvent>> getCrashEventsStream({int limit = 50}) {
    if (!_initialized || _firestore == null) {
      return const Stream.empty();
    }

    return _firestore!
        .collection(crashEventsCollection)
        .orderBy('created_at', descending: true)
        .limit(limit)
        .snapshots()
        .map((snapshot) {
      return snapshot.docs.map((doc) {
        try {
          return CrashEvent.fromJson(doc.data());
        } catch (e) {
          debugPrint('[Firebase] Parse hatası: $e');
          return null;
        }
      }).whereType<CrashEvent>().toList();
    });
  }
  
  /// Tekil kaza olayını al
  Future<CrashEvent?> getCrashEvent(String eventId) async {
    if (!_initialized || _firestore == null) {
      return null;
    }

    try {
      final doc = await _firestore!
          .collection(crashEventsCollection)
          .doc(eventId)
          .get();
      
      if (doc.exists) {
        return CrashEvent.fromJson(doc.data()!);
      }
    } catch (e) {
      debugPrint('[Firebase] Olay alma hatası: $e');
    }
    return null;
  }
}

/// Background message handler (global fonksiyon olmalı)
@pragma('vm:entry-point')
Future<void> firebaseMessagingBackgroundHandler(RemoteMessage message) async {
  if (kIsWeb) {
    return;
  }

  await Firebase.initializeApp();
  debugPrint('[Firebase] Background mesaj: ${message.notification?.title}');
}
