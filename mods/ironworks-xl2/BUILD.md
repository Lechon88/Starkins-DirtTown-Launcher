# Sortierer 1.0.2

Die vollständige Maschine mit Modell, Geräuschen, Rig und Loader liegt unter `packages/ironworks-xl2/v1.0.2`. Das Paket enthält die Anleitung und die Lizenz des Loaders. Das Verzeichnis `machine` hier enthält die bearbeiteten Skripte und Konfigurationen.

## Build der Sortier-DLL

Aus dem Verzeichnis `mods/ironworks-xl2` mit Zig 0.13.0 für Windows x64 ausführen.

```sh
zig c++ -target x86_64-windows-gnu -std=c++20 -O2 -Wall -shared -s -Isdk -Isrc -o starkins_sorter_probe.dll src/probe.cpp
```

Die DLL gehört im ZIP nach `plugin/starkins_sorter_probe.dll`. Das SDK liegt mit MIT-Lizenz in `sdk`. Nur für den im Plugin angegebenen Spielbuild verwenden.

## Tests

`python test/belts.py` benötigt Python ab 3.11 und Lupa mit Lua 5.1. Der Test simuliert die Fahrerkabine, Antriebe, den Bandnachlauf und das Klappen.

Für die Materialtests unter Windows mit MinGW x64 ausführen.

```sh
g++ -std=c++20 -O2 -Isdk test/routing.cpp -o routing.exe
./routing.exe
```

Die Tests verwenden simulierte Maschinen und eine eigene Materialtabelle. In Dirt Town anschließend die Cockpitanzeige, Materialausgabe, Fahrerwechsel und Geschwindigkeit mit realer Beladung prüfen.
