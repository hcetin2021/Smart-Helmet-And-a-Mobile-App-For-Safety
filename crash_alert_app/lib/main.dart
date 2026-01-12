import 'package:flutter/material.dart';

import 'screens/home_screen_v2.dart';
import 'services/notification_service.dart';

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();

  // Local notification altyapısı (kaza bildirimi için)
  await NotificationService.instance.initialize();

  runApp(const CrashAlertApp());
}

class CrashAlertApp extends StatelessWidget {
  const CrashAlertApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'Kaza Bildirim Sistemi',
      debugShowCheckedModeBanner: false,
      theme: ThemeData(
        colorScheme: ColorScheme.fromSeed(seedColor: Colors.deepPurple),
        useMaterial3: true,
      ),
      home: const HomeScreenV2(),
    );
  }
}
