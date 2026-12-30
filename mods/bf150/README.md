# Starkins BF 150 · Testversion 0.1.5

Mobiles Vorratsförderband mit eigener Lkw-Rampe für Dirt Town. Die Rampe steht separat, damit der Lkw beim Kippen nicht auf den Stützen der Maschine steht. Das Band führt das Material ungetrennt nach vorne ab.

![BF 150 mit angelegter Lkw-Rampe, gerenderte Modellansicht](station.png)

## Aufstellen

1. Im Starkins Launcher unter Dirt Town die Updates prüfen und **Förderband BF 150** installieren. In Dirt Town unter MODS **STARKINS BF 150** aktivieren.
2. **FOERDERBAND** spawnen und an der gewünschten Stelle auf ebenem Grund positionieren. Hinter der Anlage 32 m Platz lassen.
3. Anhalten und bei Bedarf mit **L** ausklappen. **J** drücken und warten, bis die Stützen Bodenkontakt melden. **K** zeigt den Status. Bei Hubgrenze mit **J** einziehen und auf ebenerem Boden neu ansetzen.
4. Aussteigen, seitlich neben der Anlage stehen und **Alt+R** drücken. Die Rampe soll mit korrektem Abstand und gleicher Ausrichtung hinter der Anlage erscheinen. Eine freie Rampe in der Nähe kann erneut positioniert werden. Im Multiplayer führt der Host die Platzierung aus. Die Rampe kann weiterhin manuell unter Anbaugeräte gespawnt werden.
5. Mit dem Lkw rückwärts entlang der Pfeile bis zum gelb-schwarzen Radanschlag fahren. Vor dem Kippen prüfen, dass die Mulde über den Bunkerrand reicht. Der Zulauf bleibt nach dem Aussteigen aktiv.
6. Zum Zwischenspeichern mit **O** den Zulauf pausieren. Das Material auf dem Band läuft noch ab. Mit **O** wieder starten.

## Bedienung

| Taste | Funktion |
|---|---|
| W / S, A / D | Fahren und lenken |
| Leertaste | Feststellbremse |
| J | Vier Stützen und automatische Förderung aktivieren. Zum Einziehen nach dem Bandnachlauf erneut drücken |
| Alt+R | Nach dem Abstützen zu Fuß die Rampe aufstellen (Solo/Host) |
| O | Zulauf an oder aus |
| I | Bandtempo im Kreis von 100 über 125, 150, 50 und 75 Prozent |
| ↑ / ↓ | Ausleger heben oder senken |
| K | Betriebszustand |
| L | Wechsel zwischen Arbeit und Transport. Vor dem Einklappen läuft das Band leer |

## Update von 0.1.4

Das Rampenmodul gehört in den `mods/starkins_bf150_depot`-Ordner neben der Spiel-EXE, nicht in das Spielerprofil. Version 0.1.5 installiert es dort. Das Modul verschiebt beim ersten Spielstart ausschließlich die beiden unveränderten Dateien des versehentlich im Profil installierten Pakets in den Profilordner `starkins_bf150_depot-v0.1.4-backup`. Falls die alte Ablehnung weiterhin in der bereits geladenen Liste steht, Dirt Town noch einmal neu starten. Abweichende Dateien und vorhandene Backups bleiben unberührt.

## Teststand

Der rechteckige Kern des Bunkers misst 5,70 × 10,00 × 3,06 m und fasst rechnerisch 174,42 m³ ohne die seitlichen Erweiterungen. Das Auslegungsziel von 150 t entspricht bei voller Nutzung dieses Kerns etwa 0,86 t/m³. Schüttwinkel, Materialdichte, Spiellimits und die tatsächliche Last auf dem Untergrund können das Ergebnis verändern. Für einen Kapazitätstest den Zulauf mit O pausieren und die Ladungen bis zur Füllgrenze addieren.

Modell, Steuerung und Paket wurden außerhalb des Spiels geprüft. Beladen, Entleeren, Lkw-Kollisionen und Multiplayer brauchen noch einen Spieltest. Vorschau und Aufstellbild sind aus den Modellen gerendert.

## Entwicklung

Python 3.11 oder neuer. Vom Repository-Stamm aus starten. Der Generator verwendet die Kabine, das Fahrwerk, das Band und den Ton aus dem Starkins-Sortierer 1.0.2. Ab 0.1.4 verwendet die Rampenplatzierung den gleichen Mod Loader wie der Sortierer. Das Paket enthält den Loader und die Platzierungs-DLL. Es benötigt keine anderen Starkins-Mods. Die native Platzierung ist auf den Spielbuild 27535554 / 8bc760ee0dcf und Solo/Host begrenzt. Sie nutzt die Spawn- und Platzierungsfunktionen des Spiels. Die Geometrie, Paketprüfungen und Steuerung wurden außerhalb des Spiels geprüft; die native Platzierung und Synchronisierung brauchen einen Ingame-Test.

    zig c++ -target x86_64-windows-gnu -std=c++20 -O2 -Wall -shared -s -o starkins_bf150_depot.dll mods/bf150/native/rampe.cpp -lbcrypt
    g++ -std=c++20 -O2 mods/bf150/native/test_layout.cpp -o test_layout
    ./test_layout


    python mods/bf150/build.py packages/ironworks-xl2/v1.0.2/Starkins_Ironworks_XL2_v1.0.2.zip
    python -m pip install lupa
    python mods/bf150/test.py

Die fertigen Spieldateien liegen unter mods/bf150/out/starkins_bf150. Für die Modellansichten Blender 4.3 verwenden.

    blender -b -P mods/bf150/studio.py
    blender -b -P mods/bf150/studio.py -- station
