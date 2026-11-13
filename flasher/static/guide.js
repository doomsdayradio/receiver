const docEl = document.querySelector("#doc");
const toolEl = document.querySelector("#tool");
const osNav = document.querySelector("#os-nav");
const MANUAL = new Set(["windows", "linux", "macos"]);

function currentRoute() {
  const raw = (location.hash || "#/web").replace(/^#\/?/, "");
  const [id, anchor] = raw.split("/");
  if (MANUAL.has(id) || id === "script" || id === "web") return { id, anchor: anchor || "" };
  return { id: "web", anchor: "" };
}

function markCurrent(id) {
  document.querySelectorAll("[data-route]").forEach((link) => {
    const active = link.dataset.route === id || (link.dataset.route === "manual" && MANUAL.has(id));
    if (active) link.setAttribute("aria-current", "page");
    else link.removeAttribute("aria-current");
  });
  document.querySelectorAll("[data-os]").forEach((link) => {
    if (link.dataset.os === id) link.setAttribute("aria-current", "page");
    else link.removeAttribute("aria-current");
  });
}

async function loadHtml(id) {
  const api = await fetch("/api/guide?id=" + encodeURIComponent(id));
  const raw = await api.text();
  if (raw.trim()) {
    try {
      const data = JSON.parse(raw);
      if (api.ok && data.html) return data.html;
      if (!api.ok) throw new Error(data.error || "Anleitung nicht gefunden");
    } catch (err) {
      if (!(err instanceof SyntaxError)) throw err;
    }
  }
  const file = await fetch("guides/" + encodeURIComponent(id) + ".html", { cache: "no-store" });
  if (!file.ok) throw new Error("Anleitung nicht gefunden");
  const html = await file.text();
  if (!html.trim()) throw new Error("Anleitung ist leer");
  return html;
}

async function showGuide() {
  const route = currentRoute();
  markCurrent(route.id);
  osNav.hidden = !MANUAL.has(route.id);
  toolEl.hidden = route.id !== "web";
  docEl.textContent = "Lade Anleitung …";
  docEl.innerHTML = await loadHtml(route.id);
  if (route.anchor) {
    const target = document.getElementById(route.anchor);
    if (target) target.scrollIntoView();
  }
}

function showGuideError(err) {
  docEl.textContent = err instanceof Error ? err.message : String(err);
}

window.addEventListener("hashchange", () => {
  showGuide().catch(showGuideError);
});

showGuide().catch(showGuideError);
