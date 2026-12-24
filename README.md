# Ježíšek

Dálkově ovládané zvonění ke stromečku. Zvoneček, servo, esp-12e (nodeMcu) ...
Založeno na https://learn.sparkfun.com/tutorials/esp8266-thing-hookup-guide/example-sketch-ap-web-server .. dík www.sparkfun.com za skvělý example ;-)

## Prototyp:

![Prototyp zepredu](/schema/prototyp_zepredu.jpg)

a zezadu: [Prototyp zezadu](/schema/prototyp_zezadu.jpg)

## Interface:

![Vzhled webového rozhraní](/schema/interface.jpg)

## Schéma (zhruba):

![Schéma](/schema/schema.png)

## Co už to umí:

NodeMcu se tváří jako web server. Bez nastavené WiFi běží jako AP,
jméno sítě je "ESP8266 Thing XXXX" a heslo "sparkfun" ...

* http://192.168.4.1 ... vypíše menu
* http://192.168.4.1/led/0 resp led/1 ... nastaví onboard ledku (test spojení)
* http://192.168.4.1/nuluj ... nastaví nulovou polohu serva
* http://192.168.4.1/jezisek ... zavrtí servem podle přednastaveného programu
* http://192.168.4.1/wifi ... nastavení domácí WiFi

## Připojení do domácí sítě:

1. připojit se k AP a otevřít http://192.168.4.1/wifi
2. vyplnit jméno sítě a heslo, uložit ... Ježíšek se restartuje a připojí
3. dál je k dispozici na http://jezisek.local (AP se vypne)

Po nahrání programu přes USB desku jednou resetuj tlačítkem, jinak se první restart po uložení může zaseknout.

Když se do 20 s nepřipojí, nebo spojení na minutu vypadne, spustí se zase AP.
Uloženou síť pak zkouší dál každou minutu (každých 5 minut, pokud je někdo připojený k AP)
a po připojení AP vypne. Síť jde smazat tlačítkem "Zapomenout síť" na stránce /wifi.

**Pozor:** není tu žádné přihlašování. Kdokoliv v domácí síti nebo na AP (jeho heslo je veřejně známé)
může zvonit i měnit nastavení WiFi.

## API:

* `GET /api/status` ... `{"state":"idle","wifi":"sta","ip":"192.168.1.50","rssi":-60}`, state je `idle`, `ringing` nebo `zeroing`
* `POST /api/jezisek` ... zazvoní
* `POST /api/nuluj` ... nastaví nulovou polohu serva

POST vrací 202, když se akce spustila, nebo 409, když ještě běží předchozí.

```
curl -X POST http://jezisek.local/api/jezisek
```

### Home Assistant

Tlačítko na dashboard, stav (Připraven / Zvoní / Nuluje servo) a síla signálu WiFi.

1. v routeru rezervovat zvonku pevnou IP a zapsat ji do [jezisek.yaml](/homeassistant/jezisek.yaml) (je tam dvakrát)
2. zkopírovat `jezisek.yaml` do `/config/jezisek.yaml` (třeba přes doplněk File editor)
3. do `configuration.yaml` přidat (pokud tam `homeassistant:` už je, jen doplnit `packages:`):

```yaml
homeassistant:
  packages:
    jezisek: !include jezisek.yaml
```

4. Nástroje pro vývojáře -> YAML -> Zkontrolovat konfiguraci, pak restartovat Home Assistant
5. na dashboard přidat ruční kartu s obsahem [karta.yaml](/homeassistant/karta.yaml)

## ToDo:

- [x] nastavovací stránka pro wifi, úložiště nastavení (ssid, heslo)
- [x] pokud je uložená wifi k dipozici, nedělat AP ale připojit
- [x] mDNS jezisek.local
- [x] integrace do Home Assistant
