document.addEventListener("DOMContentLoaded", () => {
  initCrashDiagnostics();
  initPageHeader();
  initMobileNavigation();
  initInformationPages();
  initLogType();
  initMqttConnectionStatus();
  initWiFiApDialog();
  initWiFiSsidDialog();

  document.getElementById("p00_version").addEventListener("click", () => {
    document.querySelector('.sidebar a[data-tab="tab11"]').click();
  });

  for (const id of ["p12_eth_open_dialog_btn", "p12_eth_lvl_shift_info"]) {
    document.getElementById(id).addEventListener("click", () => {
      document.getElementById("p12_eth_dialog").showModal();
    });
  }
  document.getElementById("p12_eth_close_dialog_btn").addEventListener("click", () => {
    document.getElementById("p12_eth_dialog").close();
  });
  document.getElementById("p12_gpio_open").addEventListener("click", () => {
    const selector = document.querySelector("[data-settings-select]");
    selector.value = "device";
    selector.dispatchEvent(new Event("change"));
    const section = document.getElementById("p12_gpio_section");
    section.open = true;
    section.querySelector("summary").focus();
    section.scrollIntoView({ block: "start" });
  });
  document.getElementById("p12_pushover_test_btn").addEventListener("click", () => {
    const input = document.getElementById("p12_pushover_test_msg");
    const text = input.value.trim();
    if (text) sendData("p12_pushover_test_msg_cmd", text);
  });
});

window.addEventListener("webui:message", ({ detail }) => {
  if (detail.type !== "kesselMessages") return;

  const last = detail.last;
  document.getElementById("p01_kessel_station").textContent = last?.station || "—";
  document.getElementById("p01_kessel_received").textContent = last?.time || "—";
  const sms = document.getElementById("p01_kessel_sms");
  if (last) {
    sms.removeAttribute("data-i18n");
    sms.textContent = last.text;
  }

  const rows = detail.alarms.map(alarm => {
    const row = document.createElement("tr");
    for (const value of [alarm.time || "—", alarm.id, alarm.text]) {
      row.insertCell().textContent = value;
    }
    return row;
  });
  document.getElementById("p08_alarms").replaceChildren(...rows);
  document.getElementById("p08_alarm_table").hidden = rows.length === 0;
  document.getElementById("p08_alarm_empty").hidden = rows.length > 0;
});
