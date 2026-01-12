/// Kaza olayı veri modeli
class CrashEvent {
  final String deviceId;
  final DateTime timestamp;
  final double latitude;
  final double longitude;
  final double? accuracy;
  final String? neighborhood; // mahalle
  final String? district; // ilçe
  final String? city; // il
  final double? impactForce; // g cinsinden
  final double? gyroRotation; // derece/saniye
  final CrashType crashType;
  final int? batteryLevel; // yüzde
  
  CrashEvent({
    required this.deviceId,
    required this.timestamp,
    required this.latitude,
    required this.longitude,
    this.accuracy,
    this.neighborhood,
    this.district,
    this.city,
    this.impactForce,
    this.gyroRotation,
    this.crashType = CrashType.unknown,
    this.batteryLevel,
  });
  
  /// Backend'e gönderilecek JSON formatı
  Map<String, dynamic> toJson() => {
    'device_id': deviceId,
    'ts': timestamp.millisecondsSinceEpoch,
    'lat': latitude,
    'lon': longitude,
    if (accuracy != null) 'accuracy': accuracy,
    if (neighborhood != null && neighborhood!.isNotEmpty) 'neighborhood': neighborhood,
    if (district != null && district!.isNotEmpty) 'district': district,
    if (city != null && city!.isNotEmpty) 'city': city,
    if (impactForce != null) 'impact_cg': (impactForce! * 100).round(),
    if (gyroRotation != null) 'gyro_dps': gyroRotation!.round(),
    'type': crashType.value,
    if (batteryLevel != null) 'battery': batteryLevel,
  };
  
  /// Firestore'dan okunan JSON'dan oluşturma
  factory CrashEvent.fromJson(Map<String, dynamic> json) => CrashEvent(
    deviceId: json['device_id'] ?? 'unknown',
    timestamp: json['ts'] != null 
        ? DateTime.fromMillisecondsSinceEpoch(json['ts'])
        : DateTime.now(),
    latitude: (json['lat'] ?? 0.0).toDouble(),
    longitude: (json['lon'] ?? 0.0).toDouble(),
    accuracy: json['accuracy']?.toDouble(),
    neighborhood: json['neighborhood']?.toString(),
    district: json['district']?.toString(),
    city: json['city']?.toString(),
    impactForce: json['impact_cg'] != null 
        ? json['impact_cg'] / 100.0 
        : null,
    gyroRotation: json['gyro_dps']?.toDouble(),
    crashType: CrashType.fromValue(json['type'] ?? 0),
    batteryLevel: json['battery'],
  );
  
  /// Google Maps linki
  // Android ve web için çalışır bir Google Maps URL'i.
  // (Pin/arama sonucu olarak konumu görsel gösterir.)
  String get mapsUrl => 'https://www.google.com/maps/search/?api=1&query=$latitude,$longitude';
  
  /// Konum string formatı
  String get locationString => '${latitude.toStringAsFixed(5)}, ${longitude.toStringAsFixed(5)}';

  /// Koordinat + ilçe/il (varsa)
  String get locationWithAdminString {
    final parts = <String>[];
    if (neighborhood != null && neighborhood!.trim().isNotEmpty) parts.add(neighborhood!.trim());
    if (district != null && district!.trim().isNotEmpty) parts.add(district!.trim());
    if (city != null && city!.trim().isNotEmpty) parts.add(city!.trim());
    if (parts.isEmpty) return locationString;
    return '$locationString (${parts.join(', ')})';
  }
}

/// Kaza tipleri (karttan gelen enum ile eşleşmeli)
enum CrashType {
  none(0, 'Yok'),
  impact(1, 'Darbe'),
  fall(2, 'Düşme'),
  collision(3, 'Çarpışma'),
  roll(4, 'Yuvarlanma'),
  unknown(99, 'Bilinmeyen');
  
  final int value;
  final String label;
  
  const CrashType(this.value, this.label);
  
  static CrashType fromValue(int value) {
    return CrashType.values.firstWhere(
      (type) => type.value == value,
      orElse: () => CrashType.unknown,
    );
  }
}
