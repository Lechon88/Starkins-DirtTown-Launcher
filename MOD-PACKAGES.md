# Mod-Pakete für den Starkins Launcher

Seit Launcher 1.1.0 installiert die Mod-Bibliothek direkt im Hauptfenster. Ein separater Setup-Prozess ist für die Mod-Installation nicht erforderlich. Wenn Windows Schreibrechte für den Steam-Ordner verlangt, übernimmt ein Hintergrundauftrag mit Windows-Bestätigung die Installation.

## Neue Mod oder Version veröffentlichen

1. Paket erstellen und auf der bestehenden GitHub-Release veröffentlichen.
2. Größe und SHA-256 des herunterladbaren Pakets prüfen.
3. Im Katalog `revision` erhöhen und den Mod-Eintrag ergänzen oder die Version aktualisieren.
4. Für jede installierte Datei in `checks` den Zielpfad, Paketpfad sowie SHA-256 angeben. Bei Updates die bisherigen freigegebenen SHA-256-Werte in `previous` erhalten und den Hash der zuletzt veröffentlichten Version ergänzen.

Der Launcher prüft ausschließlich GitHub-Downloads aus diesem Repository. Unterstützt werden ZIP-Dateien oder bestehende verwaltete Setup-EXEs mit einem eingebetteten ZIP-Datenresource namens `contents`. Das Setup wird dabei nicht ausgeführt. Solange Nutzer noch 1.0.1 verwenden, empfiehlt sich für diese dieselbe EXE-Verpackung wie bei Ironworks; reine ZIP-Pakete benötigen mindestens 1.1.0.

### Dateiliste

- `scope`: `game` für den gewählten Steam-Spielordner oder `profile` für das ausgewählte Dirt-Town-Profil.
- `path`: relativer Zielpfad, beispielsweise `mods/starkins_beispiel/maschine.toml`. Für den Loader ist zusätzlich `version.dll` im Spielordner vorgesehen.
- `entry`: relativer ZIP-Eintrag, beispielsweise `machine/maschine.toml`.
- `sha256`: Hash der neuen Datei.
- `previous`: Array bekannter alter Hashes dieser Datei. Leeres Array für eine neue Datei.

Dateien mit unbekannten abweichenden Hashes werden nicht überschrieben. Änderungen an bekannten Dateien werden vor Beginn gesichert. Änderungen am Spielstand und an fremden Mods sind nicht Teil der Installation. Die Mod muss zur im Katalog angegebenen Spielversion passen.
