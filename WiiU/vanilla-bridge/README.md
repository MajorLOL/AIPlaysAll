# Wii U GamePad-brug (experimenteel)

> **Testers gezocht.** Dit is nog op geen enkele Wii U geprobeerd. Heb je een Wii U, een Raspberry Pi en een 5 GHz-wifiadapter? Probeer het en laat in de issue "Wii U: testers wanted" op GitHub weten wat werkt en wat niet (welke Pi, welke adapter, welke game).

`aiplaysall-wiiu-bridge` laat een Raspberry Pi (of een andere Linux-machine) zich voordoen als de Wii U GamePad. AIPlaysAll kan daarna via het netwerk knoppen, sticks en touch sturen en het GamePad-scherm ophalen. De console hoeft niet gemod te worden.

```
AIPlaysAll (Windows) --TCP 51200: commando's------> bridge --> vanilla-pipe --5 GHz-wifi--> Wii U
AIPlaysAll (Windows) <--HTTP 51202: JPEG-beelden--- bridge <---------------------------------- Wii U
andere programma's <--TCP 51201: ruwe H.264------ bridge
```

Het echte werk doet [Vanilla](https://github.com/vanilla-wiiu/vanilla) van MattKC: `vanilla-pipe` maakt de aangepaste wifi-verbinding, en de bibliotheek `libvanilla` spreekt het GamePad-protocol. Deze brug is een klein programma rond `libvanilla`. Vanilla is zelf nog alpha, en deze brug is nog niet op een echte Wii U getest.

Het TV-beeld komt niet via de brug, maar via HDMI op de gewone capturekaart.

## Wat je nodig hebt

- Raspberry Pi 4 of 5 met Raspberry Pi OS (64-bit), of een Linux-pc.
- Een USB-wifiadapter die 5 GHz 802.11n kan en op de [compatibiliteitslijst van Vanilla](https://github.com/vanilla-wiiu/vanilla/wiki/Wireless-Compatibility) als werkend staat. De ingebouwde wifi van de Pi werkt niet.
- Een netwerkverbinding tussen de Pi en de Windows-pc (kabel of de ingebouwde wifi van de Pi).
- De Wii U, dicht bij de Pi.

Let op: de Wii U koppelt maar één GamePad tegelijk. Na het koppelen van de Pi werkt de echte GamePad pas weer als je die opnieuw synchroniseert.

## Installeren op de Pi

```sh
sudo apt install build-essential cmake git ffmpeg libssl-dev openssl libnl-genl-3-dev libnl-route-3-dev libglib2.0-dev libpolkit-agent-1-dev libxml2-dev

# 1. vanilla-pipe (de wifi-kant), zonder de grafische app, van dezelfde
#    commit als de bibliotheek in de brug (CMakeLists.txt, VANILLA_COMMIT):
#    een andere versie van vanilla-pipe kan een ander protocol spreken.
git clone https://github.com/vanilla-wiiu/vanilla.git
git -C vanilla checkout 01114a668ac85f4ef3d3c4433753d48c8792d903
cmake -S vanilla -B vanilla/build -DVANILLA_BUILD_GUI=OFF
cmake --build vanilla/build --parallel
sudo cmake --install vanilla/build

# 2. deze brug
git clone https://github.com/MajorLOL/AIPlaysAll.git
cmake -S AIPlaysAll/WiiU/vanilla-bridge -B bridge-build
cmake --build bridge-build --parallel
```

Zoek de naam van de USB-wifiadapter op met `ip link` (meestal `wlan1`; `wlan0` is de ingebouwde wifi).

Zet ook het wifiland van de Pi (`sudo raspi-config`, *Localisation Options*, *WLAN Country*, bijvoorbeeld NL). Zonder land staan de 5 GHz-kanalen vaak uit, en dan geeft Vanilla fout -206.

Deze stappen zijn op 4 december 2026 nagebouwd op Ubuntu 24.04 (x86, geen Pi): vanilla-pipe en de brug bouwen zonder waarschuwingen, en de brug zelf (commando's, token, `STATUS`, JPEG-beelden met `--test-h264`) werkt. Met een echte adapter en Wii U is het nog niet geprobeerd.

## Starten

Twee terminals op de Pi:

```sh
sudo vanilla-pipe -local wlan1 2>&1 | tee ~/vanilla-pipe.log
./bridge-build/aiplaysall-wiiu-bridge --verbose 2>&1 | tee ~/wiiu-bridge.log   # --region EUR is de standaard
```

`--verbose` zet ook het logboek van Vanilla erbij. Met `tee` blijft alles in een bestand staan, zodat je het kunt opsturen. Elke regel van de brug begint met de tijd, zodat hij naast het logboek van AIPlaysAll te leggen is. Zolang de Wii U verbonden is, schrijft de brug elke 30 seconden hoeveel beelden er van de Wii U kwamen en hoeveel JPEG-beelden er naar AIPlaysAll gingen.

Gebruik `--region USA` of `--region JPN` als de Wii U uit een andere regio komt, want de console controleert de regio van de GamePad.

### Token

De brug vraagt een token als `~/.aiplaysall-agent/token` op de Pi staat (één regel, 16 tot 128 letters en cijfers). AIPlaysAll stuurt het token mee dat het voor de telefoon bewaart; een veld voor het token van de brug heeft de setup nog niet, dus zonder token (hieronder) is nu de gewone weg. Elke poort vraagt het: `AUTH <token>` als eerste regel op de commandopoort en de H.264-poort, `Authorization: Bearer <token>` voor `/v1/video`.

- Een ander bestand: `--token-file <bestand>` (één regel, 16 tot 128 letters en cijfers).
- Geen token op de Pi: de brug luistert dan alleen op `127.0.0.1` (alleen programma's op de Pi zelf). `--bind 0.0.0.0 --no-token` zet hem zonder token open voor het hele netwerk; doe dat alleen op een netwerk dat je vertrouwt.
- `bridge_client.py` leest het token uit de omgevingsvariabele `AIPLAYSALL_TOKEN` (op de Pi zelf uit het bestand).

## Eerste keer: koppelen

1. Druk op de Wii U op de rode SYNC-knop (of kies in het menu *GamePad synchroniseren*). De TV toont vier symbolen.
2. Stuur die symbolen naar de brug als letters: S = schoppen, H = harten, D = ruiten, C = klaveren. Vanaf een pc met Python:

   ```sh
   python bridge_client.py <ip-van-de-pi> SYNC SHDC --wait
   ```

3. Bij `EVENT SYNCED` is de console opgeslagen in `~/.config/aiplaysall-wiiu/console.bin` op de Pi. Dit hoeft maar één keer.

## Verbinden en testen

```sh
python bridge_client.py <ip-van-de-pi> CONNECT --wait    # wacht op EVENT CONNECTED
ffplay -f h264 tcp://<ip-van-de-pi>:51201                # GamePad-scherm live bekijken
python bridge_client.py <ip-van-de-pi> press A
python bridge_client.py <ip-van-de-pi> tap 427 240       # midden van het touchscreen
python bridge_client.py <ip-van-de-pi> record gamepad.h264 10
```

`ffplay -f h264 tcp://<ip-van-de-pi>:51201` toont het GamePad-scherm live alleen bij een brug zonder token (ffplay kan geen `AUTH`-regel sturen). Met een token: neem op met `record` en speel het bestand af met `ffplay -f h264 gamepad.h264`.

## Commando's (poort 51200)

Eén commando per regel. De brug antwoordt met `OK ...` of `ERR ...`. Gebeurtenissen die later komen, beginnen met `EVENT`.

| Commando | Betekenis |
| --- | --- |
| `PING` | Antwoordt `OK PONG` |
| `STATUS` | `OK STATE idle\|syncing\|connecting\|connected CONSOLE yes\|no REGION <regio> FRAMES <n> LAST_ERROR <code>`. `connecting`: CONNECT is gestuurd, maar er kwam nog geen beeld van de Wii U. `FRAMES`: beelden van de Wii U sinds CONNECT. `LAST_ERROR`: de laatste foutcode van Vanilla (0: nog geen). |
| `SYNC SHDC` | Koppelen met de vier symbolen; later `EVENT SYNCED` of `EVENT ERROR <code>` |
| `CONNECT` | Verbinden met de opgeslagen console; bij het eerste beeld `EVENT CONNECTED` |
| `DISCONNECT` | Verbinding verbreken |
| `BTN <knop> <0\|1>` | Knop los of ingedrukt. Knoppen: A B X Y L R ZL ZR MINUS PLUS HOME TV L3 R3 UP DOWN LEFT RIGHT |
| `AXIS <LX\|LY\|RX\|RY> <waarde>` | Stick, -32768 tot 32767; negatieve Y is omhoog |
| `TOUCH <x> <y>` | Touchscreen indrukken, x 0-853 en y 0-479 |
| `TOUCH OFF` | Touchscreen loslaten |
| `RELEASE` | Alle knoppen, sticks en touch loslaten |
| `IDR` | Vraag de Wii U om een volledig beeld (keyframe) |

Valt de verbinding met AIPlaysAll weg (programma gecrasht, pc uit, wifi of kabel weg), dan laat de brug zelf alle knoppen, sticks en touch los zodra er geen ingelogde commandoclient meer over is, net als `RELEASE`. Een pc die zonder afmelden verdwijnt, merkt de brug binnen ongeveer 11 seconden (TCP-keepalive), zodat de Wii U niet blijft lopen of een knop ingedrukt houdt.

Foutcodes komen uit `vanilla.h` van Vanilla. AIPlaysAll zet in zijn logboek wat elke code betekent. De belangrijkste:

| Code | Betekenis | Wat te doen |
| --- | --- | --- |
| -4 | `vanilla-pipe` antwoordt niet | Draait `sudo vanilla-pipe -local wlan1` op dezelfde Pi? Herstart het. |
| -11 | De Wii U verbrak de verbinding | Wii U uit of in slaap, te ver weg, of de echte GamePad nam het over. |
| -14 | Geen data van de Wii U na 5 seconden | Een firewall op de Pi blokkeert UDP 50110 en 50120-50123. |
| -200 | De wifiadapter start niet | Verkeerde adapter, of hij wordt al door het netwerk van de Pi gebruikt. |
| -201 | Geen adres van de Wii U (DHCP) | Zwak signaal: zet de adapter dichter bij de Wii U. |
| -202 | Koppelen mislukt | Verkeerde of verlopen symbolen: druk opnieuw op SYNC. |
| -203 | Adapter weigert te verbinden | Deze adapter werkt waarschijnlijk niet met Vanilla. |
| -204 | De Wii U weigert de Pi | Opnieuw koppelen. |
| -205 | Geen 5 GHz | Een andere adapter is nodig. |
| -206 | 5 GHz staat uit | Wifiland van de Pi instellen (zie boven). |
| -207 | Adapter niet gevonden | Controleer de naam met `ip link`. |

## Video (poort 51201)

Elke verbinding krijgt ruwe H.264 (Annex B, 854x480) van het GamePad-scherm, beginnend bij een keyframe. FFmpeg en OpenCV kunnen dit direct openen met `tcp://<ip>:51201`. Een client die niet bijhoudt, wordt afgesloten, omdat een half verstuurd beeld de stroom breekt.

## Versleuteling (TLS, brug 3)

Elke poort heeft een versleutelde tweeling 10 hoger (51210, 51211, 51212; `--tls-offset`, 0 = uit). De brug maakt bij de eerste start zelf een sleutel en certificaat naast het token (`~/.aiplaysall-agent/tls-key.pem` en `tls-cert.pem`, met `openssl`; de agent van de telefoon gebruikt dezelfde bestanden als hij op dezelfde Pi draait). AIPlaysAll zet dat certificaat vast met `GET /v1/pin?nonce=<hex>` als eerste regel op een gewone poort: het antwoord bevat de SHA-256 van het certificaat en een HMAC ervan met het token, dus alleen de echte brug kan het geven. Daarna gaan de commando's, het token en de beelden alleen nog versleuteld. Zonder token geen TLS (de brug luistert dan alleen op de Pi zelf).

## Beelden voor AIPlaysAll (poort 51202)

`GET /v1/video` geeft het GamePad-scherm als JPEG-beelden in een `multipart/x-mixed-replace`-stroom (boundary `frame`, elk deel met `Content-Length`), dezelfde vorm als de agent van `Mobile/`. De brug laat `ffmpeg` de H.264 omzetten, standaard 10 beelden per seconde (`--fps`, `--quality`). Zolang de Wii U niet verbonden is, antwoordt hij met 503 en een JSON-fout. `GET /v1/ping` geeft `{"ok": true}`.

Zonder Wii U kun je dit deel proberen met een testvideo:

```sh
ffmpeg -f lavfi -i testsrc=size=854x480:rate=60 -t 10 -c:v libx264 -g 30 -f h264 test.h264
./bridge-build/aiplaysall-wiiu-bridge --test-h264 test.h264
curl -s http://localhost:51202/v1/video --output - | head -c 200000 > beelden.bin
```

## In AIPlaysAll

Kies in de setup de console **Nintendo Wii U** en vul in de instellingen **Wii U, address of the Raspberry Pi** in. De lijst **Nintendo Wii U** heeft twee programma's:

- **Connect the GamePad**: koppelt met de vier symbolen (alleen de eerste keer), verbindt, slaat een beeld van het GamePad-scherm op en drukt desgewenst één keer op HOME.
- **AI Plays**: Claude speelt met de knoppen, sticks en het touchscreen van de GamePad en ziet het GamePad-scherm.

## Licentie

Deze brug linkt `libvanilla`, dat onder GPL-2.0 valt. Daarom valt dit programma ook onder GPL-2.0. AIPlaysAll zelf praat er alleen via sockets mee en blijft MIT. De volledige tekst van de GPL-2.0 staat in [COPYING](COPYING).

## Later

- Het TV-beeld van de capturekaart naast het GamePad-scherm, voor games die op de TV iets anders tonen.
- Vanilla heeft ook een `vanilla-pipe` voor het goedkope RTL8720DF-bordje (`pipe/rtl8720df` in hun repo). Dat kan op termijn de wifiadapter vervangen.
