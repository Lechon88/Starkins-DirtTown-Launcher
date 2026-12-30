# Starkins BF 150 · Testversion 0.1.3

Mobiles Vorratsförderband mit eigener Lkw-Rampe für Dirt Town. Die Rampe steht separat, damit der Lkw beim Kippen nicht auf den Stützen der Maschine steht. Das Band führt das Material ungetrennt nach vorne ab.

![BF 150 mit angelegter Lkw-Rampe, gerenderte Modellansicht](station.png)

## Aufstellen

1. Im Starkins Launcher unter Dirt Town die Updates prüfen und **Förderband BF 150** installieren. In Dirt Town unter MODS **STARKINS BF 150** aktivieren.
2. Im Spawn-Menü unter **Anbaugeräte** nach **STARKINS BF 150 - LKW RAMPE** suchen und auf ebenem Grund platzieren. Die Rampe ist 32 m lang und 7,6 m breit. Das Eigengewicht beträgt 100 t (Spielobergrenze). Die Kupplungsaufnahme dient der nativen Einordnung als Anbaugerät. Die Rampe ist für den stationären Einsatz vorgesehen. Die letzten 8,5 m sind eben.
3. **FOERDERBAND** separat spawnen und mit der Rückseite mittig ans hohe Rampenende fahren. Zwischen den Metallkanten etwa 20 cm Platz lassen. Der Ausleger zeigt von der Rampe weg.
4. Anhalten und bei Bedarf mit **L** ausklappen. **J** drücken und im Sitz warten, bis die Stützen Bodenkontakt melden. **K** zeigt den Status. Bei Hubgrenze mit **J** einziehen und auf ebenerem Boden neu ansetzen.
5. Mit dem Lkw rückwärts entlang der Pfeile bis zum gelb-schwarzen Radanschlag fahren. Vor dem Kippen prüfen, dass die Mulde über den Bunkerrand reicht. Der Zulauf bleibt nach dem Aussteigen aktiv.
6. Zum Zwischenspeichern mit **O** den Zulauf pausieren. Das Material auf dem Band läuft noch ab. Mit **O** wieder starten.

## Bedienung

| Taste | Funktion |
|---|---|
| W / S, A / D | Fahren und lenken |
| Leertaste | Feststellbremse |
| J | Vier Stützen und automatische Förderung aktivieren. Zum Einziehen nach dem Bandnachlauf erneut drücken |
| O | Zulauf an oder aus |
| I | Bandtempo im Kreis von 100 über 125, 150, 50 und 75 Prozent |
| ↑ / ↓ | Ausleger heben oder senken |
| K | Betriebszustand |
| L | Wechsel zwischen Arbeit und Transport. Vor dem Einklappen läuft das Band leer |

## Teststand

Der rechteckige Kern des Bunkers misst 5,70 × 10,00 × 3,06 m und fasst rechnerisch 174,42 m³ ohne die seitlichen Erweiterungen. Das Auslegungsziel von 150 t entspricht bei voller Nutzung dieses Kerns etwa 0,86 t/m³. Schüttwinkel, Materialdichte, Spiellimits und die tatsächliche Last auf dem Untergrund können das Ergebnis verändern. Für einen Kapazitätstest den Zulauf mit O pausieren und die Ladungen bis zur Füllgrenze addieren.

Modell, Steuerung und Paket wurden außerhalb des Spiels geprüft. Beladen, Entleeren, Lkw-Kollisionen und Multiplayer brauchen noch einen Spieltest. Vorschau und Aufstellbild sind aus den Modellen gerendert.

## Entwicklung

Python 3.11 oder neuer. Vom Repository-Stamm aus starten. Der Generator verwendet die Kabine, das Fahrwerk, das Band und den Ton aus dem Starkins-Sortierer 1.0.2. Das fertige Paket funktioniert als eigene Mod ohne mitgelieferte DLL.

    python mods/bf150/build.py packages/ironworks-xl2/v1.0.2/Starkins_Ironworks_XL2_v1.0.2.zip
    python -m pip install lupa
    python mods/bf150/test.py

Die fertigen Spieldateien liegen unter mods/bf150/out/starkins_bf150. Für die Modellansichten Blender 4.3 verwenden.

    blender -b -P mods/bf150/studio.py
    blender -b -P mods/bf150/studio.py -- station
