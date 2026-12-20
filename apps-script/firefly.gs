/**
 * Review Firefly: the cloud half (Google Apps Script).
 *
 * Checks for new app reviews and hands them to the firefly jar as plain text,
 * one line per review, newest first:   "<unixSeconds> <stars>"
 *
 * Settings live in Project Settings → Script Properties (no code edits needed):
 *   PACKAGE_NAME          Android package name, e.g. com.example.app
 *   SERVICE_ACCOUNT_JSON  full contents of the service-account JSON key file
 *   IOS_APP_ID            optional, numeric App Store ID
 *
 * With none of these set, it runs in DEMO mode: a fake review "arrives" every
 * 3 minutes with a varying star rating, so the jar can be tested end to end.
 *
 * Deploy: Deploy → New deployment → Web app → Execute as: Me,
 *         Who has access: Anyone → copy the URL ending in /exec.
 */

const CACHE_SECONDS = 60;

function doGet() {
  const cache = CacheService.getScriptCache();
  let body = cache.get('body');
  if (!body) {
    try {
      body = buildBody_();
    } catch (err) {
      return text_('ERR ' + err.message);
    }
    cache.put('body', body, CACHE_SECONDS);
  }
  return text_(body);
}

/** Run this from the editor to see what the jar will receive. */
function testOnce() {
  Logger.log(buildBody_());
}

function buildBody_() {
  const p = PropertiesService.getScriptProperties();
  const pkg = p.getProperty('PACKAGE_NAME');
  const key = p.getProperty('SERVICE_ACCOUNT_JSON');
  const iosId = p.getProperty('IOS_APP_ID');

  let reviews = [];
  if (pkg && key) reviews = reviews.concat(androidReviews_(pkg, JSON.parse(key)));
  if (iosId) reviews = reviews.concat(iosReviews_(iosId));
  if (!(pkg && key) && !iosId) reviews = demoReviews_();

  reviews.sort((a, b) => b.ts - a.ts);
  const lines = reviews.slice(0, 20).map(r => r.ts + ' ' + r.stars);
  return lines.length ? lines.join('\n') : '# no recent reviews';
}

// ---------- Android (Google Play Developer API) ----------
// Note: the API only returns reviews that include written text, from roughly
// the last week. Star-only ratings won't light the firefly.

function androidReviews_(pkg, sa) {
  const url = 'https://androidpublisher.googleapis.com/androidpublisher/v3/applications/' +
    encodeURIComponent(pkg) + '/reviews?maxResults=20';
  const res = UrlFetchApp.fetch(url, {
    headers: { Authorization: 'Bearer ' + accessToken_(sa) },
    muteHttpExceptions: true,
  });
  if (res.getResponseCode() !== 200) {
    throw new Error('Play API ' + res.getResponseCode() + ': ' + res.getContentText().slice(0, 200));
  }
  const data = JSON.parse(res.getContentText());
  return (data.reviews || []).map(rv => {
    const c = (rv.comments || []).find(x => x.userComment);
    if (!c) return null;
    const u = c.userComment;
    return { ts: Number(u.lastModified.seconds), stars: Number(u.starRating) };
  }).filter(Boolean);
}

/** Service-account login (signed JWT → access token), cached ~50 min. */
function accessToken_(sa) {
  const cache = CacheService.getScriptCache();
  const cached = cache.get('token');
  if (cached) return cached;

  const now = Math.floor(Date.now() / 1000);
  const enc = obj => Utilities.base64EncodeWebSafe(JSON.stringify(obj)).replace(/=+$/, '');
  const unsigned = enc({ alg: 'RS256', typ: 'JWT' }) + '.' + enc({
    iss: sa.client_email,
    scope: 'https://www.googleapis.com/auth/androidpublisher',
    aud: 'https://oauth2.googleapis.com/token',
    iat: now,
    exp: now + 3600,
  });
  const sig = Utilities.base64EncodeWebSafe(
    Utilities.computeRsaSha256Signature(unsigned, sa.private_key)
  ).replace(/=+$/, '');

  const res = UrlFetchApp.fetch('https://oauth2.googleapis.com/token', {
    method: 'post',
    payload: {
      grant_type: 'urn:ietf:params:oauth:grant-type:jwt-bearer',
      assertion: unsigned + '.' + sig,
    },
    muteHttpExceptions: true,
  });
  const json = JSON.parse(res.getContentText());
  if (!json.access_token) throw new Error('Login failed: ' + res.getContentText().slice(0, 200));
  cache.put('token', json.access_token, 3000);
  return json.access_token;
}

// ---------- iOS (Apple's public reviews feed, no login) ----------
// Untested: Apple's feed has changed over the years.

function iosReviews_(appId) {
  const url = 'https://itunes.apple.com/us/rss/customerreviews/id=' +
    encodeURIComponent(appId) + '/sortBy=mostRecent/json';
  const res = UrlFetchApp.fetch(url, { muteHttpExceptions: true });
  if (res.getResponseCode() !== 200) return [];
  const feed = JSON.parse(res.getContentText()).feed || {};
  return [].concat(feed.entry || [])
    .filter(e => e['im:rating'] && e.updated)
    .map(e => ({
      ts: Math.floor(new Date(e.updated.label).getTime() / 1000),
      stars: Number(e['im:rating'].label),
    }));
}

// ---------- Demo mode ----------

function demoReviews_() {
  const slot = Math.floor(Date.now() / 1000 / 180); // a new "review" every 3 min
  const out = [];
  for (let k = 0; k < 5; k++) {
    const s = slot - k;
    out.push({ ts: s * 180, stars: (Math.imul(s, 2654435761) >>> 0) % 5 + 1 });
  }
  return out;
}

function text_(s) {
  return ContentService.createTextOutput(s).setMimeType(ContentService.MimeType.TEXT);
}
