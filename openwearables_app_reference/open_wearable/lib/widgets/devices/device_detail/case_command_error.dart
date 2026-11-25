String caseCommandError(Object error) {
  final raw = error.toString().replaceFirst('Bad state: ', '');
  final hint = raw.contains('DEBUG REQUIRED')
      ? 'Zuerst Debug einschalten.'
      : raw.contains('TURN BOOST OFF')
          ? 'Zuerst Boost ausschalten, dann erneut versuchen.'
          : raw.contains(':-11') || raw.contains('HALL OPEN')
              ? 'Noch nicht bereit: Deckel öffnen und Messwerte abwarten.'
              : raw.contains(':-34')
                  ? 'Messwert außerhalb des erlaubten Bereichs. Spannung und Temperatur prüfen.'
                  : raw.contains(':-16')
                      ? 'Ein anderer Betriebszustand verhindert den Wechsel.'
                      : 'Keine erfolgreiche Bestätigung. Verbindung und Case-Zustand prüfen.';
  return '$hint\n$raw';
}
