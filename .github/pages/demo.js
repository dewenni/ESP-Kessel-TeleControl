// Loaded only in the Pages artifact. EspWebUI reads config.json and skips WebSockets here.
document.addEventListener("DOMContentLoaded", async () => {
  // File transfers and device-only controls also use HTTP or dialogs outside sendData().
  document.querySelectorAll(
    "#tab11 button, #tab11 input, #p12_btn_restart, #p12_mqtt_test_btn, #p12_pushover_test_btn, " +
    "#p12_wifi_ssid_scan_btn, #p12_wifi_ap_scan_btn, #p12_ntp_open_dialog_btn, " +
    "#p12_crash_panel button, #p10_log_view button, #cfg_logger_level, input[type=password]"
  ).forEach(control => { control.disabled = true; });
  document.querySelectorAll("#tab11 form").forEach(form => {
    form.addEventListener("submit", event => {
      event.preventDefault();
      event.stopImmediatePropagation();
    }, true);
  });
  document.querySelector(".sidebar-logout").removeAttribute("href");

  const response = await fetch("sim.json");
  if (!response.ok) throw new Error("Cannot load the TeleControl demo");
  const demo = await response.json();
  const entries = demo.messages.map(entry => ({ ...entry, station: demo.station }));
  const alarms = [];
  for (const entry of entries) {
    entry.events?.forEach((event, index) => {
      if (event.alarm) alarms.push({ ...event, index, sequence: entry.sequence, time: entry.time });
    });
  }

  const publish = detail => window.dispatchEvent(new CustomEvent("webui:message", { detail }));
  function render() {
    const de = document.documentElement.lang === "de";
    document.getElementById("p12_crash_status").textContent = user_translations.crash_none[de ? "de" : "en"];
    const modem = de ? "Modem aktiv" : "Modem active";
    const connected = de ? "Verbunden" : "Connected";
    const estimate = demo.mainsEstimate.toFixed(1);
    updateJSON({
      ...demo.status,
      p01_rs232_status: modem, p09_rs232_status: modem,
      p01_mains_estimate: (de ? estimate.replace(".", ",") : estimate) + " h",
      p09_wifi_status: connected, p09_eth_status: de ? "Nicht verbunden" : "Not connected",
      p09_mqtt_status: de ? "Aktiv" : "Active", p09_mqtt_connection: connected,
      p12_mqtt_connection: connected, p12_pushover_status: de ? "Inaktiv" : "Inactive",
    });

    const last = entries[0];
    publish({
      type: "kesselMessages", available: true, comfortAck: "ready", canRequestAck: true,
      last: { ...last, text: last.events.map(event => event.text).join(" · ") },
      statistics: { ...demo.statistics, station: demo.station },
      alarms, unacknowledged: alarms.filter(alarm => !alarm.acknowledged).length,
    });
    publish({ type: "kesselHistory", available: true, latest: last.sequence, entries });
  }

  // EspWebUI may finish loading the language from config.json after the snapshot.
  new MutationObserver(render).observe(document.documentElement, { attributes: true, attributeFilter: ["lang"] });
  render();
  const order = document.getElementById("cfg_logger_order");
  const renderLog = () => logger({ cmd: "add_log", entry: order.value === "1" ? demo.log : [...demo.log].reverse() });
  order.addEventListener("change", renderLog);
  renderLog();
});
