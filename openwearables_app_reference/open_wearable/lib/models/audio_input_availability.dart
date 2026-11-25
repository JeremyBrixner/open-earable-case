import 'package:flutter/foundation.dart';

/// Platform availability for app-local microphone capture.
///
/// The case-focused web build does not use a computer microphone. Native
/// macOS is also disabled because the recorder plugin can hang while stopping
/// file-backed microphone sessions on that platform.
class AudioInputAvailability {
  /// Whether local microphone selection, monitoring, and recording are enabled.
  static bool get isSupported {
    if (kIsWeb) {
      return false;
    }
    return defaultTargetPlatform != TargetPlatform.macOS;
  }
}
