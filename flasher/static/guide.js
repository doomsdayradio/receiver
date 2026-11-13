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

async function showGuide() {
  const route = currentRoute();
  markCurrent(route.id);
  osNav.hidden = !MANUAL.has(route.id);
  toolEl.hidden = route.id !== "web";
  docEl.textContent = "Lade Anleitung …";
  const response = await fetch("/api/guide?id=" + encodeURIComponent(route.id));
  const data = await response.json();
  if (!response.ok) {
    docEl.textContent = data.error || "Anleitung nicht gefunden";
    return;
  }
  docEl.innerHTML = data.html;
  if (route.anchor) {
    const target = document.getElementById(route.anchor);
    if (target) target.scrollIntoView();
  }
}

window.addEventListener("hashchange", () => {
  showGuide().catch((err) => {
    docEl.textContent = String(err);
  });
});

showGuide().catch((err) => {
  docEl.textContent = String(err);
});
