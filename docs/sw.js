// 通信できないときも開けるように画面とプログラムを保存する。つながるときは常に新しいものを使う
const C = 'puzzle-v7', F = ['./', 'config.js', 'core.js', 'worker.js', 'engine.js', 'manifest.webmanifest', 'icon-192.png', 'icon-180.png', 'ui/logo.svg', ...['01-start-with-camera', '02-choose-reference', '03-capture-piece', '04-retry', '05-choose-photo', '06-copy-link', '07-found-piece'].map(n => `ui/${n}.png`)];
self.addEventListener('install', e => e.waitUntil(caches.open(C).then(c => c.addAll(F)).then(() => self.skipWaiting())));
self.addEventListener('activate', e => e.waitUntil(caches.keys().then(k => Promise.all(k.filter(n => n.startsWith('puzzle-') && n !== C).map(n => caches.delete(n)))).then(() => self.clients.claim())));
self.addEventListener('fetch', e => { const u = new URL(e.request.url); if (e.request.method !== 'GET' || u.origin !== location.origin) return;
  e.respondWith(fetch(e.request, { cache: 'no-cache' }).then(r => { if (r.ok) { const k = r.clone(); caches.open(C).then(c => c.put(e.request, k)); } return r; }).catch(() => caches.match(e.request, { ignoreSearch: true }).then(r => r || Response.error()))); });
