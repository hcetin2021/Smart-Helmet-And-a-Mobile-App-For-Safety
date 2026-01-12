import 'package:flutter/foundation.dart' show debugPrint;
import 'package:geocoding/geocoding.dart';
import 'package:geolocator/geolocator.dart';

/// Konum servisi - GPS verilerini yönetir
class LocationService {
  /// Konum izinlerini kontrol et ve gerekirse iste
  Future<bool> requestPermissions() async {
    bool serviceEnabled;
    LocationPermission permission;
    
    // Konum servisi aktif mi?
    serviceEnabled = await Geolocator.isLocationServiceEnabled();
    if (!serviceEnabled) {
      debugPrint('[Location] Konum servisi kapalı');
      return false;
    }
    
    // İzin durumunu kontrol et
    permission = await Geolocator.checkPermission();
    if (permission == LocationPermission.denied) {
      permission = await Geolocator.requestPermission();
      if (permission == LocationPermission.denied) {
        debugPrint('[Location] Konum izni reddedildi');
        return false;
      }
    }
    
    if (permission == LocationPermission.deniedForever) {
      debugPrint('[Location] Konum izni kalıcı olarak reddedildi');
      return false;
    }
    
    debugPrint('[Location] Konum izni verildi');
    return true;
  }
  
  /// Mevcut konumu al
  Future<Position?> getCurrentLocation() async {
    try {
      final hasPermission = await requestPermissions();
      if (!hasPermission) return null;
      
      debugPrint('[Location] Konum alınıyor...');
      
      final position = await Geolocator.getCurrentPosition(
        locationSettings: const LocationSettings(
          accuracy: LocationAccuracy.high,
          distanceFilter: 0,
        ),
      ).timeout(
        const Duration(seconds: 10),
        onTimeout: () {
          throw Exception('Konum alma zaman aşımı');
        },
      );
      
      debugPrint('[Location] Konum alındı: ${position.latitude}, ${position.longitude}');
      return position;
      
    } catch (e) {
      debugPrint('[Location] Konum alma hatası: $e');
      return null;
    }
  }

  /// Koordinatlardan il/ilçe bilgisini çöz (best-effort).
  Future<({String? neighborhood, String? district, String? city})?> reverseGeocode(
    double latitude,
    double longitude,
  ) async {
    try {
      final placemarks = await placemarkFromCoordinates(
        latitude,
        longitude,
      ).timeout(
        const Duration(seconds: 6),
        onTimeout: () => <Placemark>[],
      );

      if (placemarks.isEmpty) return null;
      final p = placemarks.first;

      // Türkiye'de genelde:
      // - administrativeArea: il
      // - subAdministrativeArea: ilçe
      final city = (p.administrativeArea ?? '').trim();
      final district = (p.subAdministrativeArea ?? p.locality ?? '').trim();
      final neighborhood = (p.subLocality ?? '').trim();

      return (
        neighborhood: neighborhood.isEmpty ? null : neighborhood,
        district: district.isEmpty ? null : district,
        city: city.isEmpty ? null : city,
      );
    } catch (e) {
      debugPrint('[Location] Reverse geocode hatası: $e');
      return null;
    }
  }
  
  /// Konum değişikliklerini dinle (opsiyonel)
  Stream<Position> getLocationStream() {
    return Geolocator.getPositionStream(
      locationSettings: const LocationSettings(
        accuracy: LocationAccuracy.high,
        distanceFilter: 10, // 10 metre değişiklik
      ),
    );
  }
}
