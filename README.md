# Starkins Dirt Town Launcher

## Download

[Starkins Dirt Town Launcher v1.0.0 (Windows x64)](https://github.com/Lechon88/Starkins-DirtTown-Launcher/releases/download/v1.0.0/Starkins_DirtTown_Launcher_v1.0.0.exe)

Die einzelne EXE enthält bereits Ironworks XL 2 v0.2.3 samt Mod-Setup und Community Loader 4.0.8. Windows 10/11 mit .NET Framework 4.8, kein Python erforderlich. Die EXE ist nicht digital signiert.

1. Dirt Town einmal über Steam öffnen und beenden.
2. Launcher starten, unter Einstellungen Spielordner und Profil wählen.
3. In der Mod-Bibliothek die gewünschte Mod installieren oder aktualisieren. Im geöffneten Setup dieselben Ordner auswählen.
4. Dirt Town starten und die Mod im Spiel unter MODS aktivieren.

Die XL 2 benötigt Steam-Build 27535554. Host-Sortierung im Multiplayer ist experimentell. Alle Mitspieler benötigen dieselbe Mod-Version. Das Setup schützt fremde Dateien und sichert bekannte Vorgängerversionen.

## Updates veröffentlichen

Der Launcher liest die Datei `catalog.json` aus dem Hauptbranch `main`. Er überprüft die Dateigröße und SHA-256 jedes Setups, bevor es geöffnet wird. Beim Start und über „Updates prüfen“ wird der Katalog neu geladen. Ohne Verbindung funktionieren die eingebetteten und bereits heruntergeladenen Pakete weiter.

Für ein Mod-Update:

1. Ein neues, eigenständiges Windows-Mod-Setup bauen. Es muss Installieren, Aktualisieren und Sicherungen für seine Mod selbst beherrschen.
2. Die Metadaten der Mod gemäß `catalog.json` als einzelne JSON-Datei vorbereiten. `id` muss bei Updates gleich bleiben. `version` erhöhen und die Prüfliste `checks` auf die Dateien der neuen Mod-Version abstimmen. `scope` ist entweder `game` (Dirt-Town-Installationsordner) oder `profile` (ausgewähltes Dirt-Town-Profil). Alle Pfade sind relativ.
3. Im geklonten Repository das Skript ausführen, zum Beispiel:

   ```powershell
   .\Publish-Mod.ps1 -Metadata .\ironworks-neu.json -Setup .\Ironworks_Setup_0.2.4.exe
   ```

   Das Skript berechnet Prüfsumme und Dateigröße, kopiert das Setup in einen neuen Versionsordner und aktualisiert den Katalog. Es funktioniert ebenso für neue Mods mit neuer ID. Bestehende Versionsdateien werden nicht überschrieben.
4. Die Änderungen prüfen und veröffentlichen:

   ```powershell
   git add catalog.json packages/
   git commit -m "Ironworks XL 2 v0.2.4"
   git push origin main
   ```

   Deine Freunde klicken danach auf „Updates prüfen“. Versionsordner bleiben erhalten, damit Downloads aus älteren Katalogen funktionieren.

Optional kann ein Setup auch als GitHub Release Asset veröffentlicht werden. Der Katalog akzeptiert HTTPS-URLs für Release-Dateien genau dieses Repositories sowie die versionierten Dateien unter `main/packages/`.

### Launcher selbst aktualisieren

Neue Launcher-EXE in `packages/launcher/NEUE-VERSION/` ablegen. Unter `launcher` in `catalog.json` die Version und den Asset-Eintrag (Name, Größe, SHA-256, URL) aktualisieren, `revision` erhöhen und pushen. In den Launcher-Einstellungen erscheint dann „Launcher-Update laden“. Die neue EXE wird bewusst als eigene Datei gespeichert und vom Spieler gestartet.

## Quellcode lokal bauen

`src/` enthält den C#-Code. `Build.ps1` baut mit dem Windows-.NET-Framework-Compiler und dem im Katalog ausgewiesenen Ironworks-Setup. Bei Änderungen des Launchers auch Assembly-Version, Anzeige und `Catalogs.Current` aktualisieren.

Mod-Pakete enthalten die Lizenztexte des jeweiligen Loaders. Dirt Town selbst ist nicht Bestandteil des Repositories. Der Launcher ist ein eigenständiges Community-Projekt von Starkins.
