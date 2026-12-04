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

// The tracker's state for a page: asks /state every 'interval' ms, feeds the
// left half of the status bar (window.htTrackState, statusbar.html) and then
// calls onState(state) for the page's own display; state is null when there
// is no connection. Each page calls it once, with the rate it needs.
function htPollState(interval, onState) {
    async function poll() {
        let s = null;
        try {
            const r = await fetch("/state", { cache: "no-store" });
            if (r.ok) s = await r.json();
        } catch (e) { /* no connection: s stays null */ }
        if (typeof window.htTrackState === "function") window.htTrackState(s);
        if (onState) {
            try { onState(s); } catch (e) { console.error(e); }
        }
        setTimeout(poll, interval);
    }
    poll();
}

// Centre button (centre.html, on Status, Adjust and Config): the next head
// position becomes "straight ahead"
document.addEventListener("DOMContentLoaded", () => {
    const centre = document.getElementById("centre");
    if (centre) centre.addEventListener("click", () => fetch("/centre", { method: "POST" }));
});

// A duration in words: "2 d 3 h", "4 h 12 min", "7 min"
function htDuration(s) {
    const d = Math.floor(s / 86400), h = Math.floor(s % 86400 / 3600), m = Math.floor(s % 3600 / 60);
    if (d > 0) return d + " d " + h + " h";
    if (h > 0) return h + " h " + m + " min";
    return m + " min";
}

// .ht_field (from BeerCSS .field with a suffix icon): the eye icon shows and
// hides a password or PIN. Markup:
//   <div class="field border label suffix ht_field"><input type="password" …><label …>…</label>
//   <i role="button" tabindex="0" data-what="the PIN" title="Show the PIN" aria-label="Show the PIN">visibility</i></div>
// BeerCSS's own script also switches the input's type when such an icon is
// clicked: toggling here as well would switch it back. So the wanted state
// is set after all click handlers have run.
document.addEventListener("DOMContentLoaded", () => {
    for (const eye of document.querySelectorAll(".ht_field > i[role=button]")) {
        const input = eye.parentElement.querySelector("input");
        const what = eye.dataset.what || "the password";
        let shown = false;
        const toggle = () => {
            shown = !shown;
            setTimeout(() => {
                input.type = shown ? "text" : "password";
                eye.textContent = shown ? "visibility_off" : "visibility";
                eye.title = (shown ? "Hide " : "Show ") + what;
                eye.setAttribute("aria-label", eye.title);
            });
        };
        eye.addEventListener("click", toggle);
        eye.addEventListener("keydown", e => {
            if (e.key === "Enter" || e.key === " ") { e.preventDefault(); toggle(); }
        });
    }
});
