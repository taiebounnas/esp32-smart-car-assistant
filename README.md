# Smart Car ESP32 : prototype d’aide à la conduite

Prototype sur table, à bas coût, programmé en **C** avec **ESP-IDF** (FreeRTOS). Il n’est pas destiné à un véhicule réel.

## Fonctionnalités

- Détection d’obstacles à l’avant et à l’arrière (HC-SR04)
- Bip de plus en plus rapide et LED verte, jaune, rouge selon la distance
- Bouton « mode stationnement » qui active la détection et les feux
- Feux automatiques : en mode stationnement, ils s’allument dans l’obscurité
- Température et humidité intérieures (DHT11)
- Température extérieure récupérée en Wi-Fi ([données Open-Meteo](https://open-meteo.com), CC BY 4.0)
- Écran OLED et page web mise à jour chaque seconde
- Musique en Bluetooth via un module amplificateur **indépendant** (aucun code)

## Matériel (environ 20 à 30 €)

- ESP32 DevKit (ESP32-WROOM-32), breadboard, fils, câble USB
- DHT11 (module), 2 HC-SR04, écran OLED 0,96" I2C SSD1306
- Buzzer actif (module), bouton poussoir
- LED : 1 verte, 1 jaune, 1 rouge, 2 blanches
- LDR (photorésistance)
- Résistances : 3 × 220 Ω, 2 × 100 Ω, 2 × 1 kΩ, 2 × 2 kΩ, 1 × 10 kΩ
- Module amplificateur Bluetooth 5 V et haut-parleur adapté

## Câblage

| Composant | ESP32 |
|---|---|
| DHT11 DATA | GPIO 4 |
| HC-SR04 avant : TRIG / ECHO | GPIO 13 / GPIO 34 |
| HC-SR04 arrière : TRIG / ECHO | GPIO 14 / GPIO 35 |
| Buzzer (signal) | GPIO 25 |
| LED verte / jaune / rouge (220 Ω) | GPIO 16 / 17 / 18 |
| LED blanches (100 Ω chacune) | GPIO 19 et 23 |
| Bouton (l’autre patte à GND) | GPIO 27 |
| OLED SDA / SCL | GPIO 21 / GPIO 22 |
| Point milieu LDR | GPIO 32 |

Alimentation : DHT11, OLED et buzzer en **3V3** ; HC-SR04 et amplificateur en **5V (VIN)** ; toutes les masses reliées.

**Important, broches ECHO** (signal 5 V, l’ESP32 accepte 3,3 V) :

```
ECHO ── 1 kΩ ──┬── GPIO 34 (ou 35)
               └── 2 kΩ ── GND
```

**LDR :** `3V3 ── LDR ──┬── 10 kΩ ── GND`, avec GPIO 32 au point milieu.

## Installation

1. Installer [ESP-IDF v5.3](https://docs.espressif.com/projects/esp-idf/en/v5.3.2/esp32/get-started/index.html).
2. `idf.py set-target esp32`
3. `idf.py menuconfig`, menu **Smart car** : nom et mot de passe du Wi-Fi (2,4 GHz), position, seuil d’obscurité.
4. `idf.py flash monitor`
5. Ouvrir sur le téléphone l’adresse affichée sur l’écran (même réseau Wi-Fi).

Le fichier `sdkconfig` contient votre mot de passe : il est exclu de Git par `.gitignore`.

## Architecture du code

| Fichier | Rôle |
|---|---|
| `main/main.c` | Tâches FreeRTOS : contrôle, capteurs, affichage |
| `main/sensors.c` | Pilotes HC-SR04, DHT11 et LDR |
| `main/oled.c` | Pilote texte pour l’écran SSD1306 |
| `main/net.c` | Wi-Fi, serveur web, météo |
| `main/logic.c` | Décisions (zones, bips, obscurité), testables sur PC |
| `main/index.html` | Page web |

## Comportement

| Distance la plus proche | LED | Buzzer |
|---|---|---|
| plus de 100 cm (ou aucun écho) | verte | silencieux |
| 31 à 100 cm | jaune | bips de plus en plus rapides |
| 11 à 30 cm | rouge | bips rapides |
| 10 cm ou moins | rouge | continu |

## Tests

```
cd test
gcc -I../main test_logic.c ../main/logic.c -o test_logic && ./test_logic
```

## Limites

- Les HC-SR04 détectent mal les surfaces souples ou inclinées. Un capteur débranché ne déclenche aucune alerte.
- La page web n’a pas de mot de passe : utiliser un réseau privé.
- Le DHT11 est peu précis (environ ± 2 °C).

## État du projet

Code compilé avec ESP-IDF v5.3.2. Tests sur le matériel : à faire.

## Schéma de câblage

![Schéma de câblage](schema.png)
