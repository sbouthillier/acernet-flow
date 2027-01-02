# AcerFlow

Capteur de niveau d'eau par ultrason, sur batterie (2 x 14500 LiFePO4 en parallèle,
3.2 V) avec recharge USB-C / solaire. La carte porte un module **AcerCore** (U1 :
ESP32-S3-WROOM-1-N4 + Wio-SX1262 LoRa), défini dans le dépôt voisin
`../acernet-core`.

L'utilisateur travaille en français : répondre, commenter le code et écrire les
messages de log en français. Pas d'accents dans les chaînes de log (console série).

## Dépôt

- `hardware/kicad/` : projet KiCad (`acer-flow.kicad_sch` pour MCU et capteurs,
  `power.kicad_sch` pour l'alimentation). Toute modification KiCad passe par les
  outils MCP Konnect, jamais en éditant les fichiers à la main.
- `firmware/` : firmware Zephyr. Le détail (arborescence, shell, brochage) est dans
  `firmware/README.md`, à tenir à jour avec le code.

## Matériel côté firmware

Brochage extrait du netlist (`kicad-cli sch export netlist`), schéma v1.0 :

| Fonction | GPIO | Notes |
|---|---|---|
| VEXT_EN | IO8 | Q1 P-MOS, **actif bas**, R3 100K de pull-up : Vext coupé par défaut |
| VBAT_SENSE | IO3 = ADC1 canal 2 (`&adc0 2`) | pont 4.7M/4.7M + C4 100nF, max 1.8 V : atténuation 12 dB (`ADC_GAIN_1_4`) |
| DS18B20 (J1) | IO38 = `&gpio1 6` | 1-Wire en GPIO, pull-up externe R1 4K7 vers Vext |
| A02 (J2) | IO39 TX / IO40 RX, UART1 9600 | trames `0xFF H L SUM`, distance en mm. Capteur monté : **A0221AT** = version UART contrôlée (muette sans déclenchement), `sonar.c` envoie 0x55 toutes les ~100 ms |
| USB-C | IO19 / IO20 | USB Serial/JTAG : console, shell, flash |

La LED, le bouton USER (IO0) et le LoRa sont internes au module AcerCore et sont
décrits par le board `acer_core`.

Sur J2, SNR_TX (IO39) = TX du MCU vers le RX du capteur (J2.3) : vérifié sur la carte.

## Architecture firmware

- **Pas de board AcerFlow dédié.** On compile pour `acer_core/esp32s3/procpu` (board du
  dépôt acernet-core) avec l'overlay `firmware/app/boards/acer_core_esp32s3_procpu.overlay`,
  qui décrit la carte porteuse.
- `app/CMakeLists.txt` ajoute `../acernet-core/Firmware` comme module Zephyr
  (`ZEPHYR_EXTRA_MODULES`). Le chemin se change avec `ACERNET_CORE_DIR` (env ou `-D`).
  acernet-core n'est volontairement **pas** un projet `west.yml` : `west update`
  détacherait le dépôt local qu'on modifie en parallèle.
- Même principe pour `../acernet-protocol` (protocole LoRa, `ACERNET_PROTOCOL_DIR`). Lire
  son `CLAUDE.md` avant de toucher à la radio. Le hub est `../acernet-bridge` : réseau et
  réglages `CONFIG_ACERNET_*` doivent être les mêmes des deux côtés.
- `led.c` et `button.c` sont copiés d'acernet-core. `button_wait_event()` a reçu un
  paramètre de timeout. À terme, les déplacer dans le `lib/` d'acernet-core.
- Modules : `vext`, `battery`, `temperature`, `sonar`, `params` (réglages en NVS), `tank`
  (niveau et volume), `measure` (cycle complet),
  `report` (publication : console puis LoRa), `uplink` (mesure -> protobuf, sans
  dépendance à Zephyr), `lora_node` (envoi et ACK), `shell_cmds`, `main`
  (mesure périodique et bouton).
- Concurrence : le shell et le thread main peuvent lire les capteurs en même temps.
  Chaque module de capteur a son mutex, et `measure_run()` en a un aussi. Vext est
  partagé via le compteur de références du régulateur ; `vext_hold()` est la demande
  unique du shell. `report_send()` bloque jusqu'à l'ACK (une dizaine de secondes sans
  hub), sous le mutex de `measure_run()`.
- Sonde de température **absente pour l'instant** : `CONFIG_ACERFLOW_TEMP_PROBE` est à `n`
  par défaut, donc pas de lecture dans le cycle et pas d'échec signalé. `probe temp`
  reste disponible dans le shell.
- Paramètres d'installation (numéro de noeud LoRa, réservoir, décalage du capteur) : réglés
  au shell, conservés en flash (`settings`/NVS, partition `storage`), pas en Kconfig. Le
  réservoir est un cylindre horizontal à section elliptique ; `tank.c` calcule en entiers.
- Shell Zephyr sur la console USB : `vext on|off|status`, `probe temp|sonar|battery|all`,
  `measure`, `measure auto on|off`, `param node|tank|offset|reset`.
  Les logs passent par le shell (pas de backend UART en double).

## Pièges connus

- **Ne jamais effacer la clé `acernet/counter`** (settings) : un compteur LoRa ne doit
  pas resservir. `params_reset()` n'efface que `acerflow/*`.
- **`regulator-boot-off` est obligatoire sur le nœud `vext`.** Sans lui, `regulator-fixed`
  met IO8 à 0 (= actif) à l'init, compte Vext comme allumé (refcnt = 1), et
  `regulator_disable()` ne le coupe plus jamais. C'est ce qui faisait échouer `vext off`.
- Vext coupé : IO39 (TX, `output-high`) et le pull-up de IO40 peuvent alimenter un peu
  le A02 par ses broches. Si une tension résiduelle apparaît sur Vext, passer ces
  broches au niveau bas ou en haute impédance quand Vext est coupé. Pas encore fait.
- `voltage-divider` sert seulement au calcul (`voltage_divider.h`) ;
  `CONFIG_VOLTAGE_DIVIDER=n` évite de compiler le pilote capteur associé.
- Pas de `#address-cells` / `#size-cells` sur le nœud `w1` (sinon avertissement dtc).
- La courbe batterie LiFePO4 (`battery_level_pct`) est approximative.

## Compiler et vérifier

Image : `ghcr.io/sbouthillier/embedded-zephyr:v1.0.0` (Zephyr v4.3.0, SDK 0.17.4,
amd64, émulé sur Mac). La révision Zephyr de `west.yml` doit rester celle de l'image.

Pour compiler hors Dev Container : `firmware/scripts/build.sh` (conteneur persistant
`acernet-flow-build` ; après un changement de `west.yml`, le supprimer pour qu'il soit
recréé). Résultat dans `firmware/build/`, partagé avec le Dev Container ; pour seulement
vérifier, mettre `BUILD_DIR` ailleurs.

- Viser zéro avertissement (compilateur et dtc).
- Pour vérifier une API Zephyr, lire les sources dans l'image
  (`/home/developer/zephyr-workspace/zephyr`) plutôt que de supposer.
- Le flash se fait depuis macOS : `firmware/scripts/flash-host.sh` (esptool).

## État et suites

- Testé sur la carte : Vext, batterie, sonar A0221AT (déclenchement 0x55). Le reste
  (température, mesure automatique, bouton) n'est validé qu'à la compilation.
  `params`, `tank` et les commandes `param` sont testés sur `native_sim`, pas encore sur la carte.
- Lien LoRa : compilé, et conversion vérifiée sur PC jusqu'au JSON du pont. Aucun essai
  radio réel pour l'instant.
- À faire : respecter `Ack.next_tx_delay_s` (le pont envoie toujours 0), AES-CCM dès
  qu'acernet-protocol l'offre,
  basse consommation (deep sleep, broches UART quand Vext est coupé), watchdog,
  compensation de température éventuelle pour le sonar.
