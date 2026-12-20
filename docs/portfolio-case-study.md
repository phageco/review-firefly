# Review Firefly: ambient IoT signals from live data (built at PHAGE)

**Problem.** Indie app developers refresh their store consoles all day waiting for reviews. I wanted a calm signal in the room that a review had come in, one that didn't need a screen.

**Who it's for.** App developers and product teams. The first unit is in use with a solo Android developer.

**What it does.** An ESP32-S3 board in a frosted mason jar glows green for 4–5 star reviews and red for 1–3 stars, in slow firefly-style pulses. Setup happens on a phone through a captive Wi-Fi portal. A demo mode lets the builder test the whole loop before the owner connects a store account.

**How it's built.**
- **Device:** ESP32-S3 programmed in Arduino. It uses WiFiManager for setup, stores settings in flash, polls every 2 minutes, and uses a button for testing and factory reset.
- **Relay:** a Google Apps Script web app logs in to the Google Play Developer API with a service-account JWT, caches results and passes the jar a minimal text feed. The credentials stay in the owner's Google account and never touch the device.
- **Extensible:** it has an optional iOS path through Apple's public reviews feed.

**Design choices.**
- **Kind to founders.** Reviews get soft, brief pulses instead of an alarm, so a bad review lands gently.
- **Privacy by design.** The builder never needs the owner's Wi-Fi password, and the public endpoint only exposes timestamps and star counts.
- **Cheap proof of concept first.** The parts cost about $20, there's no soldering, and the design leaves room to add a sturdier version later.

**Built with:** ESP32-S3, Arduino, Google Apps Script, Google Play Developer API, OAuth service-account authentication.

**Beyond reviews.** The relay and device are separate, so the jar can show any feed that boils down to a time and a score, such as pipeline changes, monitoring thresholds or market signals.

**Status:** Prototype from October 2026, built at PHAGE with Claude as a coding partner. It was also my first hardware build.

Repo: public in the PHAGE org on GitHub (review-firefly).
