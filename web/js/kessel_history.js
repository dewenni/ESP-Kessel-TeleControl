document.addEventListener("DOMContentLoaded", () => {
  const page = document.getElementById("tab8");
  const history = document.getElementById("p08_history");
  const filter = document.getElementById("p08_history_filter");
  const table = document.getElementById("p08_history_table");
  const loading = document.getElementById("p08_history_loading");
  const unavailable = document.getElementById("p08_history_unavailable");
  const empty = document.getElementById("p08_history_empty");
  const noAlarms = document.getElementById("p08_history_no_alarms");
  const visible = () => page.classList.contains("active") && !document.hidden;
  const connected = () => typeof ws !== "undefined" && ws?.readyState === WebSocket.OPEN;

  let entries = [];
  let incoming = [];
  let snapshot;
  let revision;
  let observedRevision;
  let available = true;
  let requestId = 0;
  let pending = null;
  let timeout;

  function render() {
    const alarmsOnly = filter.value === "alarms";
    const rows = [];
    for (const entry of entries) {
      let incomplete = entry.incomplete;
      for (const event of entry.events || [entry]) {
        if (alarmsOnly && !event.alarm) continue;
        const row = document.createElement("tr");
        row.insertCell().textContent = entry.time || "—";
        row.insertCell().textContent = entry.sequence ? "#" + String(entry.sequence).padStart(4, "0") : "—";
        row.insertCell().textContent = entry.station || "—";
        row.insertCell().textContent = event.id ? "E:" + event.id : "—";
        const message = row.insertCell();
        message.className = "kessel-sms";
        if (entry.statistics) {
          setAlarmLabel(message.appendChild(document.createElement("span")), "kessel_statistics");
          message.appendChild(document.createElement("small")).textContent = entry.text;
        } else {
          message.textContent = event.text || "—";
        }
        if (event.unknown) setAlarmLabel(message.appendChild(document.createElement("small")), "kessel_unknown_code");
        if (incomplete) {
          setAlarmLabel(message.appendChild(document.createElement("small")), "kessel_incomplete");
          incomplete = false;
        }
        rows.push(row);
      }
    }
    table.tBodies[0].replaceChildren(...rows);
    table.hidden = rows.length === 0;
    empty.hidden = revision === undefined || !available || !table.hidden || alarmsOnly;
    noAlarms.hidden = revision === undefined || !available || !table.hidden || !alarmsOnly;
    unavailable.hidden = revision === undefined || available;
  }

  function cancel() {
    clearTimeout(timeout);
    pending = null;
    history.removeAttribute("aria-busy");
    loading.hidden = true;
  }

  function request(before) {
    if (!visible() || !connected()) return;
    pending = { request: ++requestId, before };
    history.setAttribute("aria-busy", "true");
    loading.hidden = revision !== undefined;
    sendData("kessel_history", JSON.stringify(pending));
    timeout = setTimeout(() => { cancel(); request(before); }, 4000);
  }

  function reload() {
    cancel();
    incoming = [];
    request(0);
  }

  new MutationObserver(reload).observe(page, {attributes: true, attributeFilter: ["class"]});
  document.addEventListener("visibilitychange", reload);
  window.addEventListener("webui:connected", () => { observedRevision = undefined; reload(); });
  window.addEventListener("webui:disconnected", cancel);
  filter.addEventListener("change", render);

  window.addEventListener("webui:message", ({detail}) => {
    if (detail.type === "kesselMessages") {
      observedRevision = detail.last?.sequence ?? 0;
      if (visible() && !pending && observedRevision !== revision) reload();
      return;
    }
    if (detail.type !== "kesselHistory") return;
    if (isGitHubPages()) {
      // The demo supplies the full history in one snapshot, even before the tab opens.
      entries = detail.entries;
      revision = detail.latest;
      available = detail.available;
      render();
      return;
    }
    if (!visible() || !pending || detail.request !== pending.request) return;

    const first = pending.before === 0;
    cancel();
    if (first) snapshot = detail.latest;
    // The oldest slot may have changed since the preceding batch.
    if (snapshot !== detail.latest || (observedRevision > snapshot)) {
      reload();
      return;
    }
    incoming.push(...detail.entries);
    if (detail.next) {
      request(detail.next);
    } else {
      entries = incoming;
      revision = snapshot;
      available = detail.available;
      render();
    }
  });
  reload();
});
