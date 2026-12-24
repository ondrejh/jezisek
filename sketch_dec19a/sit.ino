// Network: saved settings, WiFi connection with AP fallback, mDNS

const char MDNS_JMENO[] = "jezisek"; // http://jezisek.local

const uint32_t PRIPOJENI_MS = 20000;     // how long to wait for one connection attempt
const uint32_t VYPADEK_MS = 60000;       // connection lost for this long -> start the AP
const uint32_t POKUS_MS = 60000;         // retry period while in fallback
const uint32_t POKUS_KLIENT_MS = 300000; // same, with someone connected to the AP

//////////////
// Settings //
//////////////
const uint32_t NASTAVENI_MAGIC = 0x4A455A31; // "JEZ1"

struct Nastaveni {
  uint32_t magic;
  char ssid[33];
  char heslo[65];
  uint16_t soucet;
};

Nastaveni nast;

uint16_t nastSoucet()
{
  const uint8_t *p = (const uint8_t *)&nast;
  uint16_t s = 0x55AA;
  for (size_t i=0; i<offsetof(Nastaveni, soucet); i++)
    s = s*31 + p[i];
  return s;
}

void nastNacti()
{
  EEPROM.begin(sizeof(Nastaveni));
  EEPROM.get(0, nast);
  if (nast.magic != NASTAVENI_MAGIC || nast.soucet != nastSoucet())
    memset(&nast, 0, sizeof(nast));
  nast.ssid[sizeof(nast.ssid)-1] = 0;
  nast.heslo[sizeof(nast.heslo)-1] = 0;
}

bool nastZapis()
{
  nast.magic = NASTAVENI_MAGIC;
  nast.soucet = nastSoucet();
  EEPROM.put(0, nast);
  return EEPROM.commit();
}

bool sitUloz(const String &ssid, const String &heslo, bool ponechHeslo)
{
  memset(nast.ssid, 0, sizeof(nast.ssid));
  strncpy(nast.ssid, ssid.c_str(), sizeof(nast.ssid)-1);
  if (!ponechHeslo) {
    memset(nast.heslo, 0, sizeof(nast.heslo));
    strncpy(nast.heslo, heslo.c_str(), sizeof(nast.heslo)-1);
  }
  return nastZapis();
}

bool sitZapomen()
{
  memset(&nast, 0, sizeof(nast));
  return nastZapis();
}

String sitSsid()
{
  return String(nast.ssid);
}

////////////////
// Connection //
////////////////
enum {
  SIT_JEN_AP,   // nothing saved, AP only
  SIT_PRIPOJUJI,// first attempt after boot, AP off
  SIT_PRIPOJENO,// connected, AP off
  SIT_VYPADEK,  // connection lost, core reconnects by itself, AP off
  SIT_NOUZE,    // AP on, waiting for the next attempt
  SIT_POKUS     // AP on, attempt in progress
};

int sitStav = SIT_JEN_AP;
uint32_t sitT;

bool sitPripojeno()
{
  return WiFi.status() == WL_CONNECTED;
}

String sitIP()
{
  return sitPripojeno() ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
}

void mdnsStart()
{
  MDNS.end();
  if (MDNS.begin(MDNS_JMENO))
    MDNS.addService("http", "tcp", 80);
  else
    Serial.println("mDNS failed");
}

void apStart()
{
  // Do a little work to get a unique-ish name. Append the
  // last two bytes of the MAC (HEX'd) to "Thing-":
  uint8_t mac[WL_MAC_ADDR_LENGTH];
  WiFi.softAPmacAddress(mac);
  String macID = String(mac[WL_MAC_ADDR_LENGTH - 2], HEX) +
                 String(mac[WL_MAC_ADDR_LENGTH - 1], HEX);
  macID.toUpperCase();
  String jmeno = "ESP8266 Thing " + macID;

  WiFi.softAP(jmeno.c_str(), WiFiAPPSK);
  Serial.println("AP: " + jmeno);
}

void staStart()
{
  WiFi.begin(nast.ssid, nast.heslo[0] ? nast.heslo : NULL);
  sitT = millis();
}

void nouzeStart()
{
  // The core must not keep reconnecting: scanning would disturb the AP
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();
  WiFi.mode(WIFI_AP_STA);
  apStart();
  mdnsStart();
  sitT = millis();
  sitStav = SIT_NOUZE;
}

void pripojenoStart()
{
  WiFi.mode(WIFI_STA); // AP off
  WiFi.setAutoReconnect(true);
  mdnsStart();
  sitStav = SIT_PRIPOJENO;
  Serial.println("WiFi: " + WiFi.localIP().toString());
}

void sitStart()
{
  nastNacti();
  WiFi.persistent(false);

  if (nast.ssid[0] == 0) {
    WiFi.mode(WIFI_AP);
    apStart();
    mdnsStart();
    sitStav = SIT_JEN_AP;
    return;
  }

  WiFi.mode(WIFI_STA);
  WiFi.hostname(MDNS_JMENO);
  WiFi.setAutoReconnect(true);
  staStart();
  sitStav = SIT_PRIPOJUJI;
}

// Call from loop(), never blocks. klid .. the bell is not ringing
void sitObsluha(bool klid)
{
  MDNS.update();

  switch (sitStav) {
  case SIT_PRIPOJUJI:
    if (sitPripojeno())
      pripojenoStart();
    else if ((millis()-sitT) >= PRIPOJENI_MS)
      nouzeStart();
    break;

  case SIT_PRIPOJENO:
    if (!sitPripojeno()) {
      sitT = millis();
      sitStav = SIT_VYPADEK;
    }
    break;

  case SIT_VYPADEK:
    if (sitPripojeno())
      pripojenoStart();
    else if ((millis()-sitT) >= VYPADEK_MS)
      nouzeStart();
    break;

  case SIT_NOUZE:
    if (klid && (millis()-sitT) >= (WiFi.softAPgetStationNum() ? POKUS_KLIENT_MS : POKUS_MS)) {
      staStart();
      sitStav = SIT_POKUS;
    }
    break;

  case SIT_POKUS:
    if (sitPripojeno())
      pripojenoStart();
    else if ((millis()-sitT) >= PRIPOJENI_MS) {
      WiFi.disconnect();
      sitT = millis();
      sitStav = SIT_NOUZE;
    }
    break;

  default: // SIT_JEN_AP
    break;
  }
}
