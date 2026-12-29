document.addEventListener("DOMContentLoaded", () => {
  const page = document.getElementById("tab8");
  const history = document.getElementById("p08_history");
  const download = document.getElementById("p08_export");
  const clear = document.getElementById("p08_clear");
  const result = document.getElementById("p08_clear_result");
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
  let clearing = false;
  let clearTimeoutId;
  let canClear = false;

  function updateButtons() {
    const busy = pending || clearing || !available || revision === undefined;
    download.disabled = Boolean(busy || table.hidden);
    clear.disabled = Boolean(busy || !entries.length || !canClear || isGitHubPages() ||
      !connected() || observedRevision !== revision);
  }

  function showResult(key) {
    clearing = false;
    clearTimeout(clearTimeoutId);
    setAlarmLabel(result, key);
    result.hidden = false;
    result.classList.toggle("is-error", key !== "kessel_clear_ok");
    updateButtons();
  }

  clear.addEventListener("click", () => {
    const language = document.documentElement.lang === "de" ? "de" : "en";
    const historyId = revision;
    if (clear.disabled || !window.confirm(user_translations.kessel_clear_confirm[language])) return;
    if (clear.disabled || !connected() || !historyId || historyId !== revision || isGitHubPages()) return;
    clearing = true;
    result.hidden = true;
    updateButtons();
    clearTimeoutId = setTimeout(() => { showResult("kessel_clear_unknown"); reload(); }, 8000);
    sendData("kessel_history_clear", JSON.stringify({confirm: true, historyId}));
  });

  // Export only the visible rows. Quote separators, line breaks and quotes,
  // and treat spreadsheet formulas in incoming station names or SMS as text.
  function csvField(cell) {
    let value = Array.from(cell.childNodes, node => node.textContent).join(" ").trim();
    if (/^[=+@-]/.test(value)) value = "'" + value;
    return '"' + value.replace(/"/g, '""') + '"';
  }

  download.addEventListener("click", () => {
    if (download.disabled) return;
    const separator = document.documentElement.lang === "de" ? ";" : ",";
    const lines = Array.from(table.rows, row => Array.from(row.cells, csvField).join(separator));
    const blob = new Blob(["\uFEFF", lines.join("\r\n"), "\r\n"], {type: "text/csv;charset=utf-8"});
    const link = document.createElement("a");
    link.href = URL.createObjectURL(blob);
    link.download = "kessel-" + filter.value + "-" + revision + ".csv";
    document.body.appendChild(link);
    link.click();
    link.remove();
    setTimeout(() => URL.revokeObjectURL(link.href), 1000);
  });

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
        message.textContent = event.text;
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
    updateButtons();
  }

  function cancel() {
    clearTimeout(timeout);
    pending = null;
    history.removeAttribute("aria-busy");
    loading.hidden = true;
    updateButtons();
  }

  function request(before) {
    if (!visible() || !connected()) return;
    pending = { request: ++requestId, before };
    history.setAttribute("aria-busy", "true");
    loading.hidden = revision !== undefined;
    updateButtons();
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
  window.addEventListener("webui:disconnected", () => {
    canClear = false;
    cancel();
    if (clearing) showResult("kessel_clear_unknown");
  });
  filter.addEventListener("change", render);

  window.addEventListener("webui:message", ({detail}) => {
    if (detail.type === "kesselHistoryCleared") {
      showResult(detail.success ? "kessel_clear_ok" : "kessel_clear_failed");
      if (detail.success) {
        cancel();
        entries = [];
        revision = 0;
        render();
      } else reload();
      return;
    }
    if (detail.type === "kesselMessages") {
      const current = detail.historyId ?? detail.last?.sequence ?? 0;
      const changed = observedRevision !== undefined && current !== observedRevision;
      if (changed && current) result.hidden = true;
      observedRevision = current;
      canClear = detail.canClear === true;
      updateButtons();
      if (visible() && current !== revision && (!pending || changed)) reload();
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
    if (snapshot !== detail.latest) {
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
