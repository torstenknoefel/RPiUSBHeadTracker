// The head tracker's shared page script (see docs/ui-refactoring-concept.md).
// Loaded in <head> on every page, before the pages' own scripts.

// Signed out (another device set a new PIN, or this one was signed out):
// data requests get 401, and the page goes to the login page
(function () {
    const plainFetch = window.fetch;
    window.fetch = async function (...args) {
        const r = await plainFetch.apply(this, args);
        if (r.status === 401 && location.pathname !== "/login")
            location.href = "/login?next=" + encodeURIComponent(location.pathname + location.search);
        return r;
    };
})();

// Material 3 navigation shows where you are: the link of this page gets
// BeerCSS's "active" marker (in all three menus: drawer, rail, bottom bar).
// Wi-Fi setup and Change PIN are opened from Config, so Config is marked there.
document.addEventListener("DOMContentLoaded", () => {
    const here = { "/setup": "/config", "/pin": "/config" }[location.pathname] || location.pathname;
    for (const a of document.querySelectorAll("nav.left a[href], nav.bottom a[href]")) {
        if (a.getAttribute("href") === here) {
            a.classList.add("active");
            a.setAttribute("aria-current", "page");
        }
    }
});

// BeerCSS sets up some components (the Material 3 slider's filled track) only
// when its ui() runs; it does not run by itself when the page has loaded.
// (Pages that change such values from a script call ui() again.)
// BeerCSS's script may not be ready when the page has loaded (on a first,
// uncached load it was not), so wait for it a little.
function beerUi(tries = 60) {
    if (typeof window.ui === "function") window.ui();
    else if (tries > 0) setTimeout(() => beerUi(tries - 1), 50);
}
window.addEventListener("load", () => beerUi());
