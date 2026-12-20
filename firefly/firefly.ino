/*
  Review Firefly: the jar half (ESP32-S3 with a built-in RGB LED).

  - Asks the Apps Script URL for recent reviews every 2 minutes.
  - For each new review: glows like a firefly. Green = great (4-5 stars),
    red = meh (1-3 stars).
  - First boot: opens a Wi-Fi hotspot called "Firefly-Setup" (LED dim blue).
    Join it on a phone, pick the home Wi-Fi, paste the script URL.
  - Short press BOOT button: test glow (green, then red).
  - Hold BOOT button 5 s: forget Wi-Fi + URL and go back to setup.

  Needs: Arduino IDE, "esp32 by Espressif" board package (v3.x),
         "WiFiManager" library by tzapu.
*/

#include <WiFi.h>
#include <WiFiManager.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Preferences.h>

// ---------------- settings ----------------
#ifdef RGB_BUILTIN
  #define LED_PIN RGB_BUILTIN   // if the LED stays dark, try 38 instead
#else
  #define LED_PIN 48
#endif
const bool HAS_RGB       = true;   // false = plain one-color LED: it just pulses
const bool SWAP_RED_GREEN = false; // set true if green and red come out swapped
const int  BUTTON_PIN    = 0;      // BOOT button on most ESP32-S3 dev boards
const int  GREAT_STARS   = 4;      // this many stars or more = green
const int  MAX_BRIGHT    = 170;    // 0-255
const unsigned long POLL_MS = 2UL * 60 * 1000;
// -------------------------------------------

Preferences prefs;
String scriptUrl;
uint32_t lastTs = 0;
unsigned long lastPoll = 0;
bool polledOnce = false;

void setColor(uint8_t r, uint8_t g, uint8_t b) {
  if (SWAP_RED_GREEN) { uint8_t t = r; r = g; g = t; }
  if (HAS_RGB) {
    rgbLedWrite(LED_PIN, r, g, b);
  } else {
    analogWrite(LED_PIN, max(r, max(g, b)));
  }
}

// Slow ease-in / ease-out pulses, like a firefly blinking.
void glow(uint8_t r, uint8_t g, uint8_t b, int pulses = 3) {
  for (int p = 0; p < pulses; p++) {
    for (int i = 0; i <= 100; i++) {
      float k = (i / 100.0f) * (i / 100.0f) * MAX_BRIGHT / 255.0f;
      setColor(r * k, g * k, b * k);
      delay(12);
    }
    delay(300);
    for (int i = 100; i >= 0; i--) {
      float k = (i / 100.0f) * (i / 100.0f) * MAX_BRIGHT / 255.0f;
      setColor(r * k, g * k, b * k);
      delay(18);
    }
    delay(450);
  }
  setColor(0, 0, 0);
}

void glowForStars(int stars) {
  if (stars >= GREAT_STARS) glow(40, 255, 20);  // green
  else                      glow(255, 0, 0);    // red
}

void factoryReset() {
  setColor(0, 0, 80);
  prefs.clear();
  WiFiManager wm;
  wm.resetSettings();
  delay(800);
  ESP.restart();
}

void handleButton() {
  if (digitalRead(BUTTON_PIN) != LOW) return;
  unsigned long t = millis();
  while (digitalRead(BUTTON_PIN) == LOW) {
    if (millis() - t > 5000) factoryReset();
    delay(10);
  }
  if (millis() - t > 40) {      // ignore bounces
    glow(40, 255, 20, 1);
    delay(300);
    glow(255, 0, 0, 1);
  }
}

void saveUrlFrom(WiFiManagerParameter &param) {
  String entered = param.getValue();
  entered.trim();
  if (entered.length() && entered != scriptUrl) {
    scriptUrl = entered;
    prefs.putString("url", scriptUrl);
    prefs.putUInt("lastTs", 0);  // new source: start fresh
    lastTs = 0;
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  if (!HAS_RGB) pinMode(LED_PIN, OUTPUT);
  setColor(0, 0, 0);

  prefs.begin("firefly", false);
  scriptUrl = prefs.getString("url", "");
  lastTs = prefs.getUInt("lastTs", 0);

  WiFiManager wm;
  WiFiManagerParameter urlParam("url", "Firefly script URL (ends in /exec)", scriptUrl.c_str(), 220);
  wm.addParameter(&urlParam);
  wm.setAPCallback([](WiFiManager *) { setColor(0, 0, 40); });  // dim blue = setup mode
  wm.setConnectTimeout(30);

  if (!wm.autoConnect("Firefly-Setup")) ESP.restart();
  saveUrlFrom(urlParam);

  if (!scriptUrl.startsWith("https://")) {  // Wi-Fi known but no URL yet
    wm.startConfigPortal("Firefly-Setup");
    saveUrlFrom(urlParam);
    if (!scriptUrl.startsWith("https://")) ESP.restart();
  }

  setColor(0, 0, 0);
  glow(255, 140, 0, 1);  // amber hello: connected and listening
  Serial.println("Firefly ready. URL: " + scriptUrl);
}

void poll() {
  if (WiFi.status() != WL_CONNECTED) { WiFi.reconnect(); return; }

  WiFiClientSecure client;
  client.setInsecure();  // proof of concept: no certificate pinning
  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);  // Apps Script redirects
  http.setTimeout(15000);
  if (!http.begin(client, scriptUrl)) return;
  int code = http.GET();
  if (code != 200) { Serial.printf("HTTP %d\n", code); http.end(); return; }
  String body = http.getString();
  http.end();
  if (body.startsWith("ERR")) { Serial.println(body); return; }

  // Lines arrive newest first: "<unixSeconds> <stars>"
  struct Review { uint32_t ts; int stars; };
  Review fresh[20];
  int n = 0;
  uint32_t newest = lastTs;
  int start = 0;
  while (start < (int)body.length() && n < 20) {
    int end = body.indexOf('\n', start);
    if (end < 0) end = body.length();
    String line = body.substring(start, end);
    line.trim();
    start = end + 1;
    int sp = line.indexOf(' ');
    if (line.startsWith("#") || sp < 0) continue;
    uint32_t ts = (uint32_t)line.substring(0, sp).toInt();
    int stars = line.substring(sp + 1).toInt();
    if (stars < 1 || stars > 5) continue;
    if (ts > lastTs) fresh[n++] = { ts, stars };
    if (ts > newest) newest = ts;
  }

  bool firstEver = (lastTs == 0);  // don't replay the whole backlog on day one
  if (!firstEver) {
    for (int i = n - 1; i >= 0; i--) {  // oldest new review first
      Serial.printf("New review: %d stars\n", fresh[i].stars);
      glowForStars(fresh[i].stars);
      delay(700);
    }
  }
  if (newest != lastTs) {
    lastTs = newest;
    prefs.putUInt("lastTs", lastTs);
  }
}

void loop() {
  handleButton();
  if (!polledOnce || millis() - lastPoll >= POLL_MS) {
    polledOnce = true;
    lastPoll = millis();
    poll();
  }
  delay(20);
}
