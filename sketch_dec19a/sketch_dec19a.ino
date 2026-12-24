#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <EEPROM.h>
#include <Servo.h>

#include "cos.h"

//////////////////////
// WiFi Definitions //
//////////////////////
const char WiFiAPPSK[] = "sparkfun";

/////////////////////
// Pin Definitions //
/////////////////////
const int LED_PIN = D0; // Thing's onboard, blue LED
const int SERVO_PIN = D2;

// Pulse range for 0-180 degrees. Set explicitly: ESP8266 core 3.x defaults to
// 1000-2000 us, which halves the swing and the bell does not ring
const int SERVO_MIN_US = 544;
const int SERVO_MAX_US = 2400;

ESP8266WebServer server(80);

bool restartReq = false;
uint32_t restartT;

Servo myservo;
int do_something = 0;
#define SPEED 6
int spd = SPEED;

#define PROG_LEN 4
uint32_t progT[PROG_LEN] = {77,99,11,0};
int progS[PROG_LEN] = {7,14,16,3};

// In ESP8266 core 3.x Servo::write() blocks until the previous value is taken
// over, i.e. up to one 20 ms servo period. The program moves every few ms, so
// only remember the position here and send the latest one once per period.
#define SERVO_PERIODA 21
int servoCil = 90;
bool servoZmena = false;

void servoNastav(int uhel)
{
  servoCil = uhel;
  servoZmena = true;
}

void servoObsluha()
{
  static uint32_t t = 0;

  if (servoZmena && myservo.attached() && ((millis()-t) >= SERVO_PERIODA)) {
    t = millis();
    servoZmena = false;
    myservo.write(servoCil);
  }
}

int SetZero()
{
  static int state = 0;
  static uint32_t t;

  switch (state) {
  case 0:
    digitalWrite(LED_PIN, 0);
    myservo.attach(SERVO_PIN, SERVO_MIN_US, SERVO_MAX_US);
    servoNastav(90);
    t = millis();
    state++;
    break;
  case 1:
    if ((millis()-t)>=4900) {
      myservo.detach();
      state++;
    }
    break;
  case 2:
    if ((millis()-t)>=5000) {
      digitalWrite(LED_PIN, 1);
      digitalWrite(SERVO_PIN, LOW);
      state=0;
    }
    break;
  default:
    state=0;
    break;
  }
  
  return state;
}

int JezisekPrichazi()
{
  static int state = 0;
  static uint32_t t;
  static int acnt,bcnt;
  static int progCnt = 0;
  

  switch (state) {
  case 0:
    digitalWrite(LED_PIN, 0);
    myservo.attach(SERVO_PIN, SERVO_MIN_US, SERVO_MAX_US);
    servoNastav(90);
    t = millis();
    progCnt = 0;
    state++;
    break;
  case 1:
    if ((millis()-t)>=500) {
      t = millis();
      acnt=0;
      bcnt=0;
      state++;
    }
    break;
  case 2:
    if ((millis()-t)>=spd) {
      t+=spd;
      servoNastav(90+(cosT[acnt++]/2));
      if (acnt>=TABLEN) {
        acnt=0;
        state++;    
      }
    }
    break;
  case 3:
    if ((millis()-t)>=spd) {
      t+=spd;
      servoNastav(90+(ampl/2)-cosT[acnt++]);
      if (acnt>=TABLEN) {
        acnt=0;
        state++;
        if (bcnt>=progS[progCnt]) {
          state++;
        }
      }
    }
    break;
  case 4:
    if ((millis()-t)>=spd) {
      t+=spd;
      servoNastav(90-(ampl/2)+cosT[acnt++]);
      if (acnt>=TABLEN) {
        acnt=0;
        bcnt++;
        state--;
      }
    }
    break;
  case 5:
    if ((millis()-t)>=spd) {
      t+=spd;
      servoNastav(90-(ampl/2)+(cosT[acnt++]/2));
      if (acnt>=TABLEN) {
        t=millis();
        state++;
      }
    }
    break;
  case 6:
    if (progCnt>=(PROG_LEN-1)) {
      state++;
    }
    else {
      if ((millis()-t)>=progT[progCnt]) {
        t = millis();
        progCnt++;
        acnt=0;
        bcnt=0;
        state=1;
      }
    }
    break;
  case 7:
    if ((millis()-t)>=500) {
      myservo.detach();
      state++;
    }
    break;
  case 8:
    if ((millis()-t)>=600) {
      digitalWrite(LED_PIN, 1);
      digitalWrite(SERVO_PIN, LOW);
      state=0;
    }
    break;
  default:
    state = 0;
    break;
  }

  return state;
}

void setup()
{
  initHardware();
  sitStart();

  server.on("/", HTTP_GET, strankaMenu);
  server.on("/index.html", HTTP_GET, strankaMenu);
  server.on("/led/0", HTTP_GET, []() { strankaLed(HIGH); });
  server.on("/led/1", HTTP_GET, []() { strankaLed(LOW); });
  server.on("/nuluj", HTTP_GET, []() { strankaSpust(1, F("Nastavuji nulovou polohu serva")); });
  server.on("/jezisek", HTTP_GET, []() { strankaSpust(2, F("Ježíšek přichází !!!")); });
  server.on("/wifi", HTTP_GET, strankaWifi);
  server.on("/wifi", HTTP_POST, ulozWifi);
  server.on("/wifi/zapomen", HTTP_POST, zapomenWifi);
  server.on("/api/status", HTTP_GET, apiStatus);
  server.on("/api/nuluj", HTTP_POST, []() { apiSpust(1); });
  server.on("/api/jezisek", HTTP_POST, []() { apiSpust(2); });
  server.onNotFound([]() { posliZpravu(404, F("Tady nic není"), "/"); });
  server.begin();
}

void loop()
{
  server.handleClient();
  sitObsluha(do_something == 0);

  switch (do_something) {

  case 1:
    if (SetZero()==0)
      do_something=0;
    break;

  case 2:
    if (JezisekPrichazi()==0)
      do_something=0;
    break;

  default:
    do_something=0;
    break;
  }

  servoObsluha();

  // Restart after a settings change: let the response get out first and
  // never cut the bell off in the middle of ringing
  if (restartReq && (do_something == 0) && ((millis()-restartT) >= 1000))
    ESP.restart();
}

// Start an action (1 .. zero the servo, 2 .. ring), false if busy
bool spust(int co)
{
  if (do_something != 0)
    return false;
  do_something = co;
  return true;
}

void naplanujRestart()
{
  restartReq = true;
  restartT = millis();
}

///////////////
// Web pages //
///////////////
const char CSS_ZAKLAD[] PROGMEM =
  "*, *:before, *:after {-webkit-box-sizing: border-box; -moz-box-sizing: border-box; box-sizing: border-box;}\r\n"
  "html, body {margin: 0; padding: 0; background-color: #eee; color: #333; font-family: Cambria, Arial, serif; font-size: 20px; line-height: 1.5;  text-align: center; min-height: 100%;}\r\n"
  ".main {width: 100%; max-width: 400px; margin: 0 auto; min-height: 100%; padding: 20px;}\r\n"
  "h1 {font-size: 30px; font-weight: 700; line-height: 1.2; color: #000; padding: 0; margin: 50px 0 0;}\r\n";

const char CSS_MENU[] PROGMEM =
  "h1 {margin: 0 0 20px;}\r\n"
  "ul {margin: 0; padding: 0; list-style: none;}\r\n"
  "li {margin: 0 0 20px; padding: 0; background: none; list-style: none; text-transform: uppercase; width: 100%; max-width: 400px;}\r\n"
  "li a, button {text-decoration: none; display: block; width: 100%; font: inherit; text-transform: uppercase; cursor: pointer; padding: 10px 30px; border: 1px solid #6b1511; text-align: center; color: #fff; border-radius: 10px; text-shadow: 0 1px 1px #000; box-shadow: 1px 1px 4px rgba(0, 0, 0, 0.5); background: #830e08; background: linear-gradient(to bottom, rgba(204,49,43,1) 0%, rgba(131,14,8,1) 100%);}\r\n"
  "li a:hover, button:hover {background: #830e08; box-shadow: none;}\r\n"
  "form {margin: 0 0 20px;}\r\n"
  "label {display: block; text-align: left; margin: 0 0 20px;}\r\n"
  "input {display: block; width: 100%; font: inherit; padding: 8px; border: 1px solid #999; border-radius: 10px;}\r\n";

String hlavicka(bool menu, const String &presmeruj)
{
  String s;
  s.reserve(3000);
  s += F("<!DOCTYPE HTML>\r\n<html>\r\n<head>\r\n<meta charset='UTF-8'>\r\n<meta name='rating' content='general'>\r\n"
         "<meta name='viewport' content='width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no'>\r\n"
         "<meta http-equiv='X-UA-Compatible' content='IE=edge'>\r\n<style>\r\n");
  s += FPSTR(CSS_ZAKLAD);
  if (menu)
    s += FPSTR(CSS_MENU);
  s += F("</style>\r\n");
  if (presmeruj.length()) {
    s += F("<meta http-equiv='refresh' content='2;url=");
    s += presmeruj;
    s += F("'>\r\n");
  }
  s += F("<title>Ježíšek</title>\r\n</head>\r\n<body>\r\n<div class='main'>\r\n");
  return s;
}

void posliStranku(int kod, String &s)
{
  s += F("</div>\r\n</body>\r\n</html>\r\n");
  server.send(kod, F("text/html; charset=utf-8"), s);
}

// Page with a single message, optionally redirecting elsewhere after 2 s
void posliZpravu(int kod, const String &zprava, const String &presmeruj)
{
  String s = hlavicka(false, presmeruj);
  s += "<h1>" + zprava + "</h1>\r\n";
  posliStranku(kod, s);
}

String htmlEscape(const String &in)
{
  String s = in;
  s.replace("&", "&amp;");
  s.replace("<", "&lt;");
  s.replace(">", "&gt;");
  s.replace("'", "&#39;");
  s.replace("\"", "&quot;");
  return s;
}

void strankaMenu()
{
  String s = hlavicka(true, "");
  s += F("<ul><li><a href='/led/1'>Rozsviť LEDku</a>\r\n<li><a href='/led/0'>Zhasni LEDku</a>\r\n"
         "<li><a href='/nuluj'>Nuluj servo</a>\r\n<li><a href='/jezisek'>JEŽÍŠEK</a>\r\n"
         "<li><a href='/wifi'>Nastavení WiFi</a></ul>\r\n");
  posliStranku(200, s);
}

void strankaLed(int uroven)
{
  digitalWrite(LED_PIN, uroven);
  posliZpravu(200, (uroven == HIGH) ? F("Přepínám LEDku na OFF") : F("Přepínám LEDku na ON"), "/");
}

void strankaSpust(int co, const String &zprava)
{
  if (spust(co))
    posliZpravu(200, zprava, "/");
  else
    posliZpravu(200, F("Hele, počkej chvilku ..."), "/");
}

void strankaWifi()
{
  String ssid = htmlEscape(sitSsid());
  String s = hlavicka(true, "");
  s += F("<h1>Nastavení WiFi</h1>\r\n<p>");
  if (sitPripojeno())
    s += "Připojeno k " + ssid + "<br>IP " + sitIP();
  else if (ssid.length())
    s += "K síti " + ssid + " se nedaří připojit";
  else
    s += F("WiFi není nastavená");
  s += F("</p>\r\n<form method='post' action='/wifi'>\r\n"
         "<label>Jméno sítě (SSID)<input name='ssid' maxlength='32' required autocapitalize='none' value='");
  s += ssid;
  s += F("'></label>\r\n<label>Heslo<input name='heslo' type='password' maxlength='64' autocomplete='off'");
  if (ssid.length())
    s += F(" placeholder='prázdné = beze změny'");
  s += F("></label>\r\n<button>Uložit</button>\r\n</form>\r\n");
  if (ssid.length())
    s += F("<form method='post' action='/wifi/zapomen'><button>Zapomenout síť</button></form>\r\n");
  s += F("<ul><li><a href='/'>Zpět</a></ul>\r\n");
  posliStranku(200, s);
}

void ulozWifi()
{
  String ssid = server.arg("ssid");
  String heslo = server.arg("heslo");

  if (ssid.length() < 1 || ssid.length() > 32) {
    posliZpravu(400, F("Jméno sítě musí mít 1 až 32 bajtů"), "/wifi");
    return;
  }
  // Blank password: same network keeps the saved one, a new one is open
  bool ponechHeslo = (heslo.length() == 0) && (ssid == sitSsid());
  if (heslo.length() != 0 && (heslo.length() < 8 || heslo.length() > 64)) {
    posliZpravu(400, F("Heslo musí mít 8 až 64 znaků"), "/wifi");
    return;
  }
  if (!sitUloz(ssid, heslo, ponechHeslo)) {
    posliZpravu(500, F("Nastavení se nepodařilo uložit"), "/wifi");
    return;
  }
  posliZpravu(200, F("Uloženo, restartuji a připojuji se. Pak mě najdeš na http://jezisek.local"), "");
  naplanujRestart();
}

void zapomenWifi()
{
  if (!sitZapomen()) {
    posliZpravu(500, F("Nastavení se nepodařilo smazat"), "/wifi");
    return;
  }
  posliZpravu(200, F("Síť zapomenuta, restartuji jako AP"), "");
  naplanujRestart();
}

//////////////
// JSON API //
//////////////
void apiStatus()
{
  String s = F("{\"state\":\"");
  s += (do_something == 2) ? F("ringing") : (do_something == 1) ? F("zeroing") : F("idle");
  s += F("\",\"wifi\":\"");
  s += sitPripojeno() ? F("sta") : F("ap");
  s += F("\",\"ip\":\"");
  s += sitIP();
  s += F("\",\"rssi\":");
  s += sitPripojeno() ? String(WiFi.RSSI()) : String(F("null"));
  s += "}";
  server.send(200, F("application/json"), s);
}

void apiSpust(int co)
{
  if (spust(co))
    server.send(202, F("application/json"), F("{\"result\":\"started\"}"));
  else
    server.send(409, F("application/json"), F("{\"result\":\"busy\"}"));
}

void initHardware()
{
  Serial.begin(115200);
  //pinMode(DIGITAL_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);
  // Don't need to set ANALOG_PIN as input, 
  // that's all it can be.
  pinMode(SERVO_PIN, OUTPUT);
  digitalWrite(SERVO_PIN, LOW);
}

