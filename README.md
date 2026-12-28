# Starkins · Dirt Town

[Starkins Launcher herunterladen](https://raw.githubusercontent.com/Lechon88/Starkins-Launcher/main/packages/2.0.0/Starkins_Launcher_v2.0.0.exe) · [Zum Launcher-Repository](https://github.com/Lechon88/Starkins-Launcher)

Hier liegen das Dirt-Town-Modul und der Mod-Katalog. Im Starkins Launcher **Dirt Town → Laden und öffnen** wählen. Der Online-Katalog enthält **Leitplanken**, **Sortierer**, **GoldRush** und **GreenKeeper**. Die Modnamen im Spiel können abweichen. Unterstützt wird Dirt Town auf Steam, Build 27535554.

Dirt Town einmal über Steam öffnen und beenden. Im Modul unter **Einstellungen** Spielordner und Profil prüfen. Mods installieren und im Spiel unter MODS aktivieren. Windows kann für Änderungen im Steam-Ordner eine Bestätigung verlangen.

## Leitplanken (RoadGuard)

![Leitplanken und Kurven](art/roadguard-0.3.4.png)

An der Baustellenstation nach **ROADGUARD** suchen. Zur Auswahl stehen 2, 4, 6 und 8 Meter lange Geraden sowie 30°, 45° und 90° in beiden Richtungen. An den beiden Kettenösen lässt sich jedes Teil mit der Maschine umsetzen.

- **F7** verankert oder löst die nächste einzelne Planke. Zu Fuß danebenstellen und kurz warten.
- Kopplung und Automatik wurden entfernt. Nach dem Laden einer früher verbundenen Reihe jede Planke einzeln prüfen und bei Bedarf neu verankern. Host und Gäste müssen aktualisieren.

Für die Übertragung eines Spielstands die gleichnamige Begleitdatei mit der Endung `.starkins-roadguard` mitnehmen.

## Sortierer (Ironworks XL 2)

Die mobile Siebanlage ist weiterhin separat verfügbar. Das gelbe Förderband transportiert Eisenerz, das türkise den Rest. Host-Sortierung im Multiplayer ist experimentell. Alle Mitspieler sollten dieselbe Mod-Version verwenden.

## Updates veröffentlichen

Das Dirt-Town-Modul liest die Datei `catalog.json` aus dem Hauptbranch `main`. Er überprüft Dateigröße und SHA-256 der Pakete und die Prüfsummen der einzelnen Mod-Dateien. Beim Öffnen des Moduls und über „Updates prüfen“ wird der Katalog neu geladen. Ohne Verbindung funktionieren die eingebetteten und bereits heruntergeladenen Pakete weiter.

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

## Bibliothek und Freigaben

Modul 1.1.0 zeigt mit **Nur Updates** alle offenen Aktualisierungen und Reparaturen. Du kannst längere Listen mit dem Mausrad, der Leiste oder der Tastatur bedienen.

Die Bibliothek zeigt nur Einträge aus `mods`. Einträge in `hiddenMods` bleiben im öffentlichen Repository abrufbar. Nach dem Katalogabgleich verschwinden sie aus der Liste. Lokale Dateien bleiben erhalten. Die News des Hauptlaunchers stehen in `news`. Eine ältere Modversion akzeptiert das Modul nur bei höherer Katalogrevision und ausdrücklicher Rücknahme des betreffenden Pakets über `withdrawn`. Die Installation erfolgt manuell.

## Dirt-Town-Modul aktualisieren

Die aktuellen Quellen liegen in `module/`. Im Modulordner zuerst `./Resources.ps1` ausführen. Das Skript liest die Bilder und die gebündelten Pakete aus der geprüften Erstversion. Danach mit `./build.ps1` kompilieren. Bei einer neuen Version Dateiversion, Build und Manifest anpassen, die EXE in einen neuen Versionsordner unter `packages/` legen und `project.json` mit Version, Downloadlink, Größe und SHA-256 aktualisieren. Ältere Downloads erhalten.

Bei reinen Mod-Updates genügt der Mod-Katalog mit den neuen Paketen. Das Feld `launcher` in `catalog.json` dient dem Umstieg von 1.x auf 2.0.0 und bleibt erhalten. Der Hauptlauncher erhält seine Updates aus seinem eigenen Repository. Die alten Werkzeuge im Stammverzeichnis gehören zum früheren Launcher.

Mod-Pakete enthalten die Lizenztexte des jeweiligen Loaders. Dirt Town selbst ist nicht Bestandteil des Repositories.

