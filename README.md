# Starkins Dirt Town Launcher

[Launcher 1.5.0 für Windows x64 herunterladen](https://raw.githubusercontent.com/Lechon88/Starkins-DirtTown-Launcher/main/packages/launcher/1.5.0/Starkins_DirtTown_Launcher_v1.5.0.exe) · [Aktive Installationen der letzten 30 Tage](https://starkins-dirttown-stats.lechon88.chatgpt.site)

Die EXE enthält **Leitplanken 1.0.0**, **Sortierer 1.0.0** und die pausierte Testversion **GoldRush 0.10.0**. Die Modnamen im Spiel können abweichen. Für Windows 10/11 mit .NET Framework 4.8 und Dirt Town auf Steam, Build 27535554. Die EXE ist nicht digital signiert.

1. Dirt Town einmal über Steam öffnen und beenden.
2. Die EXE starten. Bei älteren Launchern unter „Updates prüfen“ die Option „Launcher aktualisieren“ wählen.
3. Beim ersten Start einen lokalen Anzeigenamen wählen. Den Namen und die freiwillige Teilnahme an der Statistik kannst du später oben rechts im Profil ändern.
4. Unter „Einstellungen“ den Spielordner und das Dirt-Town-Profil prüfen. Die gewünschte Mod installieren und im Spiel unter MODS aktivieren. Windows kann für Änderungen im Steam-Ordner eine Bestätigung verlangen.

Ab 1.5.0 prüft der Launcher vor dem Öffnen der Bibliothek auf neue Versionen. Wenn eine neuere Launcher-Version erkannt wurde, ist das Update erforderlich. Offline bleibt der letzte gültige Katalog verfügbar.

## Freiwillige Statistik

Der Anzeigename bleibt lokal. Bei Teilnahme überträgt der Launcher eine zufällige Installationskennung über HTTPS an die Statistikseite. Dort werden der Hash der Kennung und der letzte Meldezeitpunkt gespeichert. Öffentlich sichtbar ist die Gesamtzahl der teilnehmenden Installationen der letzten 30 Tage. Nach dem Ausschalten werden keine weiteren Meldungen gesendet. Einträge, die älter als 30 Tage sind, werden bei der nächsten Meldung entfernt.

## Leitplanken (RoadGuard)

![Leitplanken und Kurven](art/roadguard-0.3.4.png)

An der Baustellenstation nach **ROADGUARD** suchen. Zur Auswahl stehen 2, 4, 6 und 8 Meter lange Geraden sowie 30°, 45° und 90° in beiden Richtungen. An den beiden Kettenösen lässt sich jedes Teil mit der Maschine umsetzen.

- **F6** verbindet oder trennt zwei abgelegte Enden. Zu Fuß danebenstellen und kurz warten. Die Enden dürfen höchstens 65 cm auseinander und 30 cm in der Höhe versetzt sein.
- **F7** verankert die Leitplanke oder eine ganze Reihe und löst die Verankerung wieder.

- **F9** schaltet die Einrast-Automatik um.

Für die Übertragung eines Spielstands die gleichnamige Begleitdatei mit der Endung `.starkins-roadguard` mitnehmen.

## Sortierer (Ironworks XL 2)

Die mobile Siebanlage ist weiterhin separat verfügbar. Das gelbe Förderband transportiert Eisenerz, das türkise den Rest. Host-Sortierung im Multiplayer ist experimentell. Alle Mitspieler sollten dieselbe Mod-Version verwenden.

## Updates veröffentlichen

Der Launcher liest die Datei `catalog.json` aus dem Hauptbranch `main`. Er überprüft Dateigröße und SHA-256 der Pakete und die Prüfsummen der einzelnen Mod-Dateien. Beim Start und über „Updates prüfen“ wird der Katalog neu geladen. Ohne Verbindung funktionieren die eingebetteten und bereits heruntergeladenen Pakete weiter.

So veröffentlichst du ein Mod-Update

1. Ein ZIP mit den benötigten Dateien bauen. Die Einträge in `checks` verbinden über `entry` den jeweiligen ZIP-Pfad mit `scope` und `path`. Der Launcher installiert bekannte Vorgänger mit Sicherung.
2. Die Metadaten der Mod gemäß `catalog.json` als einzelne JSON-Datei vorbereiten. `id` muss bei Updates gleich bleiben. `version` erhöhen und die Prüfliste `checks` auf die Dateien der neuen Mod-Version abstimmen. `scope` ist entweder `game` (Dirt-Town-Installationsordner) oder `profile` (ausgewähltes Dirt-Town-Profil). Alle Pfade sind relativ.
3. Das ZIP unter `packages/` in einem neuen Versionsordner ablegen. Die Prüfsummen der bisherigen Versionen in `previous` übernehmen, Größe, Dateiname, URL und SHA-256 im Katalog aktualisieren und `revision` erhöhen. Ältere Pakete bleiben unverändert.
4. Die Änderungen prüfen und veröffentlichen.

   ```powershell
   git add catalog.json packages/
   git commit -m "Ironworks XL 2 v0.2.4"
   git push origin main
   ```

   Deine Freunde klicken danach auf „Updates prüfen“. Versionsordner bleiben erhalten, damit Downloads aus älteren Katalogen funktionieren.

Ein Paket kann auch als GitHub Release Asset veröffentlicht werden. Der Katalog akzeptiert HTTPS-URLs für Release-Dateien genau dieses Repositories sowie die versionierten Dateien unter `main/packages/`.

### Launcher selbst aktualisieren

Vor der Freigabe den GitHub-Release und seinen SHA-256-Wert prüfen. Erst dann in `catalog.json` die Launcher-Version, den Asset-Eintrag und die Katalogrevision aktualisieren. Ab 1.1.0 ersetzt der Launcher nach Auswahl von „Launcher aktualisieren“ die bisherige EXE im Benutzerprofil und startet neu.

## Ältere Build-Werkzeuge

`src/`, `Build.ps1` und `Publish-Mod.ps1` im Hauptverzeichnis gehören zum ursprünglichen Launcher mit separaten Setups. Die aktuelle Windows-Version ist oben direkt verlinkt.

Mod-Pakete enthalten die Lizenztexte des jeweiligen Loaders. Dirt Town selbst ist nicht Bestandteil des Repositories. Der Launcher ist ein eigenständiges Community-Projekt von Starkins.
