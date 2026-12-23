# Starkins Dirt Town Launcher

[Launcher 1.2.0 für Windows x64 herunterladen](https://github.com/Lechon88/Starkins-DirtTown-Launcher/releases/download/v1.2.0/Starkins_DirtTown_Launcher_v1.2.0.exe)

Die einzelne EXE enthält RoadGuard 0.2.0 und Ironworks XL 2 0.4.5. Beide Pakete nutzen den Community Loader 4.0.8. Für Windows 10/11 mit .NET Framework 4.8 und Dirt Town auf Steam, Build 27535554. Die EXE ist nicht digital signiert.

1. Dirt Town einmal über Steam öffnen und beenden.
2. Im Launcher unter „Einstellungen“ den Spielordner und das Profil prüfen. Wer bereits 1.1.0 nutzt, wählt „Updates prüfen“ und dann „Launcher aktualisieren“.
3. In der Mod-Bibliothek die gewünschte Mod installieren oder aktualisieren. Windows kann für Änderungen im Steam-Ordner eine Bestätigung verlangen.
4. Dirt Town starten und die Mod im Spiel unter MODS aktivieren.

## RoadGuard

![RoadGuard mit einer 90-Grad-Kurve und einem geraden Anschlussstück](art/roadguard-0.2.0.png)

An der Baustellenstation nach **ROADGUARD** suchen. Zur Auswahl stehen 2, 4, 6 und 8 Meter lange Geraden sowie 30°, 45° und 90° in beiden Richtungen. An den beiden Kettenösen lässt sich jedes Teil mit der Maschine umsetzen.

- **F6** verbindet oder trennt zwei abgelegte Enden. Zu Fuß danebenstellen und kurz warten. Die Enden dürfen höchstens 65 cm auseinander und 30 cm in der Höhe versetzt sein.
- **F7** verankert die Leitplanke oder eine ganze Reihe und löst die Verankerung wieder.

Die bisher getrennten Einträge „RoadGuard 4M“ und „Verankerungs-Test“ werden gemeinsam aktualisiert. Vor dem Update möglichst Ketten abhängen, da die Ösen versetzt wurden. Alle zehn Artikel-IDs bleiben erhalten. Zum Übertragen eines Spielstands die gleichnamige Begleitdatei mit der Endung `.starkins-roadguard` mitnehmen. Multiplayer ist experimentell. Die Bedienung übernimmt der Host.

## Ironworks XL 2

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

`src/`, `Build.ps1` und `Publish-Mod.ps1` im Hauptverzeichnis gehören zum ursprünglichen Launcher mit separaten Setups. Die aktuelle Windows-Version gibt es im oben verlinkten Release.

Mod-Pakete enthalten die Lizenztexte des jeweiligen Loaders. Dirt Town selbst ist nicht Bestandteil des Repositories. Der Launcher ist ein eigenständiges Community-Projekt von Starkins.
