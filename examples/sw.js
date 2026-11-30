// sw.js
self.addEventListener("install", () => self.skipWaiting());
self.addEventListener("activate", e => e.waitUntil(self.clients.claim()));
self.addEventListener("fetch", e => {
  // Pages and worker scripts need the headers. Emscripten used to name its
  // pthread worker *.worker.js; since 3.1.58 the worker loads the example's
  // own .js, so go by what the request is for, not by its name.
  if (e.request.mode != 'navigate' &&
    e.request.destination != 'worker' &&
    !e.request.url.includes(".worker.js")) {
    return;
  }

  e.respondWith((async () => {
    const response = await fetch(e.request);

    const newHeaders = new Headers(response.headers);
    newHeaders.set("Cross-Origin-Embedder-Policy", "require-corp");
    newHeaders.set("Cross-Origin-Opener-Policy", "same-origin");

    const moddedResponse = new Response(response.body, {
      status: response.status,
      statusText: response.statusText,
      headers: newHeaders,
    });

    return moddedResponse;
  })());
});
