import 'dart:convert';
import 'package:flutter/foundation.dart' show debugPrint;
import 'package:http/http.dart' as http;
import '../models/crash_event.dart';

/// Backend API servisi
class ApiService {
  // TODO: Firebase Functions deploy edildikten sonra gerçek URL'i buraya yaz
  // Örnek: https://us-central1-your-project.cloudfunctions.net/crash
  static const String baseUrl = 'YOUR_CLOUD_FUNCTION_URL';

  bool get _isConfigured {
    // Placeholder bırakıldıysa veya URL şeması yoksa çağrı yapma.
    if (baseUrl.isEmpty) return false;
    if (baseUrl == 'YOUR_CLOUD_FUNCTION_URL') return false;
    return baseUrl.startsWith('http://') || baseUrl.startsWith('https://');
  }
  
  /// Kaza olayını backend'e gönder
  Future<bool> reportCrash(CrashEvent event) async {
    if (!_isConfigured) {
      debugPrint('[API] Backend URL ayarlı değil (ApiService.baseUrl). Backend raporu atlanıyor.');
      return false;
    }

    try {
      debugPrint('[API] Kaza rapor ediliyor: ${event.deviceId}');
      
      final response = await http.post(
        Uri.parse('$baseUrl/crash'),
        headers: {
          'Content-Type': 'application/json',
        },
        body: jsonEncode(event.toJson()),
      ).timeout(
        const Duration(seconds: 10),
        onTimeout: () {
          throw Exception('İstek zaman aşımı');
        },
      );
      
      if (response.statusCode == 200 || response.statusCode == 201) {
        debugPrint('[API] Kaza başarıyla rapor edildi');
        return true;
      } else {
        debugPrint('[API] Hata: ${response.statusCode} - ${response.body}');
        return false;
      }
      
    } catch (e) {
      debugPrint('[API] İstek hatası: $e');
      return false;
    }
  }
  
  /// Birden fazla deneme ile kaza raporu gönder
  Future<bool> reportCrashWithRetry(
    CrashEvent event, {
    int maxRetries = 3,
    Duration retryDelay = const Duration(seconds: 2),
  }) async {
    if (!_isConfigured) {
      // Konfigürasyon yoksa tekrar denemek gereksiz spam yaratır.
      return false;
    }

    for (int i = 0; i < maxRetries; i++) {
      final success = await reportCrash(event);
      if (success) return true;
      
      if (i < maxRetries - 1) {
        debugPrint('[API] Yeniden deneniyor (${i + 1}/$maxRetries)...');
        await Future.delayed(retryDelay);
      }
    }
    
    debugPrint('[API] Tüm denemeler başarısız oldu');
    return false;
  }
}
