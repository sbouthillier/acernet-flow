# acer-flow — Firmware (Zephyr)

Firmware Zephyr de **AcerFlow** (mesure de niveau d'eau par ultrason), carte porteuse
du module **AcerCore** (ESP32-S3-WROOM-1-N4 + Wio-SX1262).

## Dépendance : acernet-core

Le board `acer_core` (DTS, pinctrl, Kconfig du module) vient du dépôt
[acernet-core](https://github.com/sbouthillier/acernet-core), dossier `Firmware/`,
ajouté comme module Zephyr externe par `app/CMakeLists.txt`. Les deux dépôts doivent être
côte à côte :

```
Workspace/
├── acernet-core/Firmware/   # board acer_core
└── acernet-flow/firmware/   # ce dossier
```

Un autre emplacement est possible : `ACERNET_CORE_DIR=/chemin/acernet-core/Firmware`
(variable d'environnement ou `-- -DACERNET_CORE_DIR=...`).

La carte AcerFlow est décrite par un overlay du board AcerCore :
`app/boards/acer_core_esp32s3_procpu.overlay`.

## Environnement

Dev Container VSCode, image `ghcr.io/sbouthillier/embedded-zephyr:v1.0.0`
(Zephyr **v4.3.0**, SDK 0.17.4), comme pour acernet-core.

1. Ouvrir le dossier `firmware/` dans VSCode, puis *Dev Containers: Reopen in Container*.
   Le dépôt est monté dans `/home/developer/zephyr-workspace/acernet-flow`, et
   `acernet-core` dans `/home/developer/zephyr-workspace/acernet-core`.
2. À la création, le workspace west de l'image est redirigé vers `firmware/west.yml`
   (`west update` récupère `loramac-node`). **La révision de Zephyr dans `west.yml` doit
   rester celle de l'image.**
3. Compiler : tâche *Zephyr: Build*, ou dans le terminal du conteneur :

   ```sh
   west build -d build -b acer_core/esp32s3/procpu app
   ```

### Flash (depuis macOS)

```sh
pip install esptool                 # une seule fois
firmware/scripts/flash-host.sh      # détecte /dev/cu.usbmodem*, ou passer le port en argument
python3 -m serial.tools.miniterm /dev/cu.usbmodemXXXX 115200   # console
```

La console passe par l'USB Serial/JTAG de l'ESP32-S3, relié au connecteur USB-C J7.

## Fonctionnement

Toutes les `CONFIG_ACERFLOW_MEASURE_INTERVAL_SEC` secondes (60 par défaut) :

1. Vext ON (Q1) : alimente les capteurs J1 et J2
2. Température DS18B20 (1-Wire, ~750 ms en 12 bits), seulement si
   `CONFIG_ACERFLOW_TEMP_PROBE=y` (désactivée par défaut : pas de sonde pour l'instant)
3. Distance A02 (capteur monté : A0221AT, version UART contrôlée) : un octet 0x55
   déclenche chaque mesure (toutes les ~100 ms), médiane de
   `CONFIG_ACERFLOW_SONAR_SAMPLES` trames UART
4. Vext OFF
5. Tension batterie (ADC + pont diviseur)
6. Hauteur de liquide et volume, si le réservoir est configuré (voir *Paramètres*)
7. `report_send()` : journal console pour l'instant, LoRa à venir

Bouton USER du module : appui court = mesure immédiate. LED du module : fixe pendant la
mesure, double battement si tout est OK, clignotement rapide en cas d'échec.

Options (`app/Kconfig`, à régler dans `prj.conf` ou via menuconfig) :

| Option                              | Défaut | Rôle                                          |
|-------------------------------------|--------|-----------------------------------------------|
| `CONFIG_ACERFLOW_TEMP_PROBE`        | n      | Sonde DS18B20 branchée sur J1                 |
| `CONFIG_ACERFLOW_MEASURE_INTERVAL_SEC` | 60  | Période de mesure                             |
| `CONFIG_ACERFLOW_SONAR_SAMPLES`     | 5      | Trames par mesure (médiane)                   |
| `CONFIG_ACERFLOW_SONAR_TIMEOUT_MS`  | 2000   | Délai max, démarrage du capteur compris       |

## Paramètres

Réglés au shell avec `param`, conservés en flash (sous-système `settings` sur NVS,
partition `storage`) : ils survivent au redémarrage et au flash du firmware.

| Paramètre | Commande | Limites |
|---|---|---|
| Numéro de noeud LoRa | `param node <n>` | 1 à 65534 (0 = non configuré) |
| Réservoir, dimensions **intérieures** en mm | `param tank <hauteur> <largeur> <longueur>` | > 0 |
| Distance capteur -> sommet intérieur, en mm | `param offset <mm>` | 0 par défaut, négatif si le capteur dépasse à l'intérieur |

Hauteur + décalage doit rester entre 30 et 4500 mm (portée du A02). Pour trouver le
décalage réservoir vide : distance lue par `probe sonar` - hauteur intérieure. Le capteur a aussi une
zone morte de 30 mm : avec un décalage plus petit, un réservoir plein n'est pas mesurable.

Le réservoir est un cylindre horizontal à section **elliptique** : capacité =
π/4 × hauteur × largeur × longueur. Niveau = hauteur + décalage - distance ; le volume
vient de la fraction remplie de l'ellipse (table interpolée, `tank.c`). Sans réservoir
configuré, seule la distance est rapportée.

Exemple : `param tank 1200 1800 3000` donne 5089 L.

## Shell série

Le shell Zephyr est sur la console USB (même port que les logs, 115200 bauds).
`Tab` complète les commandes, `help` les liste.

| Commande                  | Effet                                                        |
|---------------------------|--------------------------------------------------------------|
| `vext on` / `vext off`    | Maintient / relâche l'alimentation des capteurs             |
| `vext status` (ou `vext`) | État de Vext                                                 |
| `probe temp`              | Lit le DS18B20 (J1)                                          |
| `probe sonar`             | Lit le A02 (J2), médiane de N trames                     |
| `probe battery`           | Lit la tension batterie                                      |
| `probe all`               | Lit les trois, sans publier                                  |
| `measure`                 | Cycle complet avec `report_send()`                           |
| `measure auto [on\|off]`  | Suspend / reprend la mesure périodique (état sans argument) |
| `param`                   | Affiche les paramètres (réglage : voir *Paramètres*)         |
| `param reset`             | Efface tous les paramètres                                   |

Les commandes `probe` allument Vext le temps de la lecture si besoin. Si Vext est
maintenu par `vext on`, il reste actif après la lecture. Il reste aussi actif pendant les
mesures automatiques, jusqu'à `vext off`.

## Arborescence

```
firmware/
├── west.yml                  # Manifeste west : Zephyr v4.3.0 + modules du projet
├── .devcontainer/            # Dev Container (monte aussi acernet-core)
├── .vscode/                  # Tâches build/menuconfig, IntelliSense
├── scripts/flash-host.sh     # Flash depuis macOS avec esptool
└── app/
    ├── CMakeLists.txt        # Ajoute acernet-core comme module Zephyr
    ├── Kconfig               # Options AcerFlow
    ├── prj.conf
    ├── boards/acer_core_esp32s3_procpu.overlay   # Carte porteuse AcerFlow
    └── src/
        ├── main.c            # Mesure périodique + bouton
        ├── measure.c         # Cycle de mesure (partagé avec le shell)
        ├── shell_cmds.c      # Commandes shell vext / probe / measure / param
        ├── params.c          # Paramètres en flash (réservoir, noeud LoRa)
        ├── tank.c            # Niveau et volume (cylindre elliptique horizontal)
        ├── vext.c            # Alimentation capteurs (regulator-fixed)
        ├── battery.c         # Vbatt (ADC, LiFePO4)
        ├── temperature.c     # DS18B20
        ├── sonar.c           # A02 (UART, trames 0xFF H L SUM)
        ├── report.c          # Publication des mesures (LoRa : TODO)
        └── led.c, button.c   # Repris de acernet-core
```

## Brochage AcerFlow (schéma v1.0)

| Fonction                                   | Pad U1 | GPIO ESP32-S3           |
|--------------------------------------------|--------|-------------------------|
| VEXT_EN : Q1 P-MOS, **actif bas** (R3 pull-up) | 14  | IO8                     |
| VBAT_SENSE : pont R7/R8 4.7M/4.7M, C4 100nF | 28    | IO3 (ADC1 canal 2)      |
| TEMP_DATA : DS18B20 sur J1, pull-up R1 4K7 vers Vext | 24 | IO38 (via R4 100R) |
| SNR_TX : vers RX du A02 (J2.3)          | 23     | IO39 (UART1 TX)         |
| SNR_RX : depuis TX du A02 (J2.4)        | 22     | IO40 (UART1 RX)         |
| USB D+ / D- (USB-C J7 via U2 USBLC6)        | 8 / 7  | IO20 / IO19 (USB Serial/JTAG) |

Le reste (LoRa, LED, bouton USER) est interne au module AcerCore ; voir le README
d'acernet-core.
