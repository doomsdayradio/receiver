const statusEl = document.querySelector("#status");
const detailEl = document.querySelector("#detail");
const versionEl = document.querySelector("#version");
const hintEl = document.querySelector("#hint");
const dotEl = document.querySelector("#dot");
const flashBtn = document.querySelector("#flash");
const portLabel = document.querySelector("#port-label");
const portSelect = document.querySelector("#port");
const logEl = document.querySelector("#log");
const clearBtn = document.querySelector("#clear");

let logCursor = 0;
let pollPromise = null;
let lastPorts = "";
let resultHint = "";

function sleep(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

function setDot(kind) {
  dotEl.className = "dot" + (kind ? " " + kind : "");
}

function targets(devices) {
  return devices.filter((d) => d.target);
}

function render(data) {
  versionEl.textContent = data.version ? "Firmware " + data.version : "";
  const boards = targets(data.devices || []);
  const key = boards.map((d) => d.port).join("|");
  if (key !== lastPorts) {
    lastPorts = key;
    portSelect.replaceChildren();
    for (const device of boards) {
      const option = document.createElement("option");
      option.value = device.port;
      option.textContent = device.port;
      portSelect.appendChild(option);
    }
  }
  portLabel.hidden = boards.length < 2;

  if (data.flashing) {
    setDot("busy");
    statusEl.textContent = "Flasht auf " + (data.port || "dem Board") + " …";
    detailEl.textContent = "Der erste Build lädt die Toolchain und kann mehrere Minuten dauern.";
    flashBtn.disabled = true;
    hintEl.textContent = "Erster Build kann mehrere Minuten dauern.";
    return;
  }

  if (data.exitCode === 0) {
    resultHint = "Zuletzt erfolgreich auf " + data.port + ". Hotspot DoomsdayRadio-Setup-<Nummer>, sonst http://192.168.4.1.";
  } else if (data.exitCode) {
    resultHint = "Flashen fehlgeschlagen. Ausgabe prüfen. Danach B halten, R tippen, B loslassen.";
  }

  if (data.error) {
    setDot("bad");
    statusEl.textContent = "PlatformIO nicht erreichbar";
    detailEl.textContent = data.error;
  } else if (boards.length === 1) {
    setDot("ok");
    const board = boards[0];
    statusEl.textContent = "Board bereit an " + board.port;
    const id = board.vid ? board.vid + ":" + board.pid : "";
    detailEl.textContent = [id, board.serial, board.description].filter(Boolean).join(" · ");
  } else if (boards.length > 1) {
    setDot("wait");
    statusEl.textContent = boards.length + " Boards erkannt";
    detailEl.textContent = "Port auswählen, dann flashen.";
  } else {
    setDot("wait");
    statusEl.textContent = "Kein Board erkannt";
    const others = (data.devices || []).map((d) => d.port).join(", ");
    detailEl.textContent = others
      ? "USB hängt, aber nicht der ESP32-S3 (303A). Sichtbar: " + others
      : "USB-C prüfen. Der Upload-Port hat die Kennung 303A.";
  }

  flashBtn.disabled = boards.length === 0;
  flashBtn.textContent = boards.length === 1
    ? "Firmware auf " + boards[0].port + " flashen"
    : "Firmware flashen";
  if (data.exitCode && data.exitCode !== 0) setDot("bad");
  hintEl.textContent = resultHint;
}

async function refresh() {
  const response = await fetch("/api/status");
  if (!response.ok) throw new Error("Status " + response.status);
  const data = await response.json();
  render(data);
  if (data.flashing) ensurePoll();
}

function appendLog(lines) {
  if (!lines.length) return;
  if (logEl.dataset.empty !== "no") {
    logEl.textContent = "";
    logEl.dataset.empty = "no";
  }
  logEl.textContent += (logEl.textContent ? "\n" : "") + lines.join("\n");
  logEl.scrollTop = logEl.scrollHeight;
}

function ensurePoll() {
  if (pollPromise) return pollPromise;
  pollPromise = pollLog().finally(() => {
    pollPromise = null;
  });
  return pollPromise;
}

async function pollLog() {
  try {
    for (;;) {
      const response = await fetch("/api/log?from=" + logCursor);
      const data = await response.json();
      appendLog(data.lines || []);
      logCursor = data.next || logCursor;
      if (!data.flashing) {
        await refresh();
        break;
      }
      await sleep(400);
    }
  } catch (err) {
    hintEl.textContent = String(err);
  }
}

flashBtn.addEventListener("click", async () => {
  flashBtn.disabled = true;
  resultHint = "";
  hintEl.textContent = "";
  logEl.textContent = "";
  logEl.dataset.empty = "no";
  logCursor = 0;
  const port = portSelect.value;
  try {
    const response = await fetch("/api/flash", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(port ? { port } : {}),
    });
    const data = await response.json();
    if (!response.ok) {
      resultHint = data.error || "Flashen nicht gestartet";
      await refresh();
      return;
    }
    await ensurePoll();
  } catch (err) {
    hintEl.textContent = String(err);
    flashBtn.disabled = false;
  }
});

clearBtn.addEventListener("click", () => {
  logEl.textContent = "Noch nichts geflasht.";
  logEl.dataset.empty = "yes";
});

refresh().catch((err) => {
  setDot("bad");
  statusEl.textContent = "Seite ohne Server";
  detailEl.textContent = String(err);
});

setInterval(() => {
  refresh().catch(() => {});
}, 2500);
