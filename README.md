# Review Firefly

*A PHAGE prototype: ambient IoT signals from live data feeds.*

A mason jar that glows like a firefly each time an app gets a new store review. An ESP32-S3 board sits in the jar, and a free Google Apps Script relay checks the Google Play Developer API for it.

| | |
|---|---|
| **Name** | Review Firefly |
| **Link** | This repo |
| **Problem** | Indie app developers check the Play Console over and over for new reviews. A small light on the desk tells them without opening a screen. |
| **For** | App developers and product teams who want live feedback in the room without another dashboard. The same pattern works for any feed a team watches. |
| **What it does** | Pulses green for 4–5 star reviews and red for 1–3 stars, using slow ease-in/ease-out "firefly" blinks. Wi-Fi setup happens on a phone through a captive portal, so the builder never needs the owner's Wi-Fi password. A demo mode lets you test it end to end before a store account is connected. |
| **Built with** | ESP32-S3 (Arduino, WiFiManager, NVS preferences), Google Apps Script (service-account JWT auth, Google Play Developer API v3, script cache), Apple's public reviews RSS feed (optional, untested) |
| **Status** | Prototype from October 2026, with one unit in use by a solo Android developer. |
| **Shareable publicly** | Yes, approved by Karlo. The app name, package ID and owner details were removed, and no keys or deployment URLs are in the repo. MIT licensed. |

## How it works

```
 Google Play Developer API ──► Apps Script web app ──► plain text ──► ESP32-S3 in a jar
   (service-account key)       (caches 60 s; demo       "<unix> <stars>"   (polls every 2 min,
                                mode if no key)          newest first)      glows per new review)
```

The board never holds the Play credentials. It only knows one `/exec` URL, and the key stays in the script's properties in the owner's Google account.

## Parts (about $20–25)

- ESP32-S3-DevKitC-1 N16R8 board with an on-board RGB LED (clones often come in 3-packs for about $19)
- A USB **data** cable (charge-only cables won't upload code) and any phone charger
- A small mason jar, plus tissue paper, frosted spray or cotton to soften the light

No soldering is needed. The loose header pins in the bag can be left out.

## Setup

1. **Cloud script.** At script.google.com, create a project and paste in `apps-script/firefly.gs`. Then go to Deploy → New deployment → Web app, set Execute as: **Me** and Who has access: **Anyone**, and copy the URL that ends in `/exec`.
2. **Board.** In the Arduino IDE, add the *esp32 by Espressif* board package (v3.x) and the *WiFiManager* library by tzapu. Choose **ESP32S3 Dev Module**, open `firefly/firefly.ino` and upload over the **UART/COM** USB port.
3. **Wi-Fi.** The LED glows dim blue. On a phone, join **Firefly-Setup**, pick the home Wi-Fi and paste in the `/exec` URL. One amber glow means it's connected and listening.
4. **Test.** A short press on **BOOT** plays green then red. Demo reviews arrive every 3 minutes.
5. **Real reviews.** In the script, go to Project Settings → Script Properties and add `PACKAGE_NAME` and `SERVICE_ACCOUNT_JSON`. The service account needs access to the app in Play Console. Review tools usually ask for *View app information* and *Reply to reviews*. New access can take a few hours to start working.

Holding **BOOT** for 5 seconds clears the Wi-Fi and URL, which is how you hand the jar to someone else.

## Troubleshooting

- **The LED stays dark.** On some clones the LED is on pin 38. Set `LED_PIN` to 38 and upload again.
- **Red and green are swapped.** Set `SWAP_RED_GREEN = true`.
- **Nothing happens for real reviews.** The Play API only returns reviews with written text from about the last week, so star-only ratings don't trigger it.

## Known limits

- TLS on the board uses `setInsecure()`, with no certificate pinning. That's fine for a desk toy but not hardened.
- The iOS path uses Apple's public RSS feed and hasn't been tested.
- The Apps Script URL is public but only returns timestamps and star counts, never review text or user data.

## Why this matters beyond app reviews

The relay and device are separate, so the jar can show any feed that boils down to a time and a score. Examples include new reviews, a pipeline stage change, a monitoring threshold or a market signal. This is a cheap pattern for ambient, physical alerts from data systems.

## Credits

Built at PHAGE, with Claude (Anthropic) as a coding partner. MIT licensed, see `LICENSE`.
