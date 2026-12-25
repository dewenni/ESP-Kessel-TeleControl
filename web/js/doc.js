document.addEventListener("DOMContentLoaded", () => {
  initCrashDiagnostics();
  initPageHeader();
  initMobileNavigation();
  initInformationPages();
  initMqttConnectionStatus();
  initWiFiApDialog();
  initWiFiSsidDialog();

  const comfortButton = document.getElementById("p01_comfort_ack");
  comfortButton.addEventListener("click", () => {
    const sequence = Number(comfortButton.dataset.sequence);
    const station = document.getElementById("p01_comfort_station").textContent;
    const prompt = user_translations.comfort_confirm[document.documentElement.lang === "de" ? "de" : "en"];
    if (!sequence || !window.confirm(station + "\n\n" + prompt)) return;
    if (typeof ws === "undefined" || ws?.readyState !== WebSocket.OPEN) return;
    document.getElementById("p01_comfort_error").hidden = true;
    comfortButton.disabled = true;
    sendData("kessel_comfort_ack", JSON.stringify({sequence}));
  });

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
  if (detail.type === "comfortAckRejected") {
    document.getElementById("p01_comfort_error").hidden = false;
    document.getElementById("p01_comfort_ack").disabled = false;
    return;
  }
  if (detail.type === "kesselAckFailed") {
    document.getElementById("p01_ack_failed").hidden = false;
    return;
  }
  if (detail.type !== "kesselMessages") return;

  const last = detail.last;
  document.getElementById("p01_kessel_station").textContent = last?.station || "—";
  document.getElementById("p01_kessel_received").textContent = last?.time || "—";
  const sms = document.getElementById("p01_kessel_sms");
  if (last) {
    sms.removeAttribute("data-i18n");
    sms.textContent = last.text;
  }

  renderComfortAck(detail);
  renderDashboardAlarms(detail);
});

function setAlarmLabel(element, key) {
  element.dataset.i18n = key;
  element.textContent = user_translations[key][document.documentElement.lang === "de" ? "de" : "en"];
}

function renderComfortAck({comfortAck, comfortStation, canRequestAck, last, unacknowledged}) {
  const panel = document.getElementById("p01_comfort");
  const button = document.getElementById("p01_comfort_ack");
  const status = document.getElementById("p01_comfort_status");
  panel.hidden = !comfortStation && !unacknowledged;
  document.getElementById("p01_comfort_station").textContent = comfortStation || "";
  button.hidden = !canRequestAck || !last?.sequence;
  button.disabled = false;
  button.dataset.sequence = last?.sequence || "";
  status.className = comfortAck === "confirmed" ? "is-connected" :
    ["queued", "sent", "tone", "toneOnly"].includes(comfortAck) ? "is-active" :
    ["failed", "expired", "unconfirmed"].includes(comfortAck) ? "is-error" : "";
  switch (comfortAck) {
    case "ready": setAlarmLabel(status, "comfort_ready"); break;
    case "queued": setAlarmLabel(status, "comfort_queued"); break;
    case "sent": setAlarmLabel(status, "comfort_sent"); break;
    case "tone": setAlarmLabel(status, "comfort_tone"); break;
    case "toneOnly": setAlarmLabel(status, "comfort_tone_only"); break;
    case "confirmed": setAlarmLabel(status, "comfort_confirmed"); break;
    case "expired": setAlarmLabel(status, "comfort_expired"); break;
    case "unconfirmed": setAlarmLabel(status, "comfort_unconfirmed"); break;
    case "failed": setAlarmLabel(status, "comfort_failed"); break;
    default: setAlarmLabel(status, "comfort_unavailable");
  }
}

function alarmDate(key, timestamp) {
  const date = document.createElement("div");
  date.className = "alarm-date";
  const label = document.createElement("span");
  label.className = "alarm-date-label";
  setAlarmLabel(label, key);
  const value = document.createElement("span");
  value.className = "alarm-date-value";
  value.textContent = timestamp || "—";
  date.append(label, value);
  return date;
}

function alarmRow(alarm) {
  const row = document.createElement("article");
  row.className = "alarm-entry";
  const identity = document.createElement("div");
  identity.className = "alarm-identity";
  const title = document.createElement("h3");
  title.textContent = [alarm.text, alarm.id].filter(Boolean).join(" · ");
  identity.append(title);
  if (alarm.state === "pending") {
    const hint = document.createElement("span");
    hint.className = "alarm-badge";
    setAlarmLabel(hint, "kessel_alarm_pending");
    identity.append(hint);
  }
  row.append(identity, alarmDate("kessel_alarm_received", alarm.time));
  if (alarm.state === "cleared") row.append(alarmDate("kessel_alarm_cleared_at", alarm.clearedAt));
  if (!alarm.acknowledged) {
    const button = document.createElement("button");
    button.type = "button";
    button.dataset.uiLocal = "";
    button.className = "outline";
    setAlarmLabel(button, "kessel_ack");
    button.addEventListener("click", () => {
      document.getElementById("p01_ack_failed").hidden = true;
      sendData("kessel_ack", JSON.stringify({sequence: alarm.sequence, index: alarm.index}));
    });
    row.append(button);
  }
  return row;
}

function renderDashboardAlarms({alarms, unacknowledged, available}) {
  const summary = document.getElementById("p01_alarms_pending");
  const pending = summary.querySelector(".alarm-list");
  const history = document.getElementById("p01_alarms_history");
  const open = alarms.filter(alarm => !alarm.acknowledged);
  const acknowledged = alarms.filter(alarm => alarm.acknowledged);
  const active = available && unacknowledged > 0;
  summary.classList.toggle("is-alarm", active);
  document.getElementById("p01_alarm_total").textContent = available ? unacknowledged : "";
  setAlarmLabel(document.getElementById("p01_alarm_label"), !available ? "kessel_history_unavailable" :
    unacknowledged === 1 ? "kessel_alarm_one" : "kessel_alarm_many");
  document.getElementById("p01_alarm_note").hidden = !active;
  document.getElementById("p01_alarm_more").hidden = !available || unacknowledged <= open.length;
  pending.replaceChildren(...open.map(alarmRow));
  pending.hidden = !available || !open.length;
  history.querySelector(".alarm-list").replaceChildren(...acknowledged.map(alarmRow));
  history.querySelector(".alarm-count").textContent = acknowledged.length;
  history.hidden = !available || !acknowledged.length;
  document.querySelectorAll('a[data-tab="tab1"]').forEach(link => link.classList.toggle("has-active-alarm", active));
  document.getElementById("p01_recent_alarms").hidden = false;
}
