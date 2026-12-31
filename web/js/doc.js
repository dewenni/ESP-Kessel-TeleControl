document.addEventListener("DOMContentLoaded", () => {
  initDiagnostics();
  initRestartActions();
  initPageHeader();
  initMobileNavigation();
  initInformationPages();
  initMqttConnectionStatus();
  initHomeAssistantSettings();
  initWiFiApDialog();
  initWiFiSsidDialog();

  document.querySelectorAll(".alarm-filters button").forEach(button => {
    button.addEventListener("click", () => {
      dashboardFilter = button.dataset.filter;
      renderDashboardAlarms();
    });
  });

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
  document.getElementById("p01_kessel_station").textContent = last?.station || "";
  document.getElementById("p01_kessel_received").textContent = last?.time || "";
  const sms = document.getElementById("p01_kessel_sms");
  if (last && last.sequence === detail.statistics?.sequence) {
    setAlarmLabel(sms, "kessel_statistics");
  } else if (last) {
    sms.removeAttribute("data-i18n");
    sms.textContent = last.text;
  } else {
    setAlarmLabel(sms, detail.available ? "kessel_no_sms" : "kessel_history_unavailable");
  }

  renderOperatingData(detail.statistics);
  renderComfortAck(detail);
  dashboardMessages = detail;
  renderDashboardAlarms();
});

function renderOperatingData(data) {
  document.getElementById("p01_report").hidden = !data;
  document.getElementById("p01_counters").hidden = !data;
  if (!data) return;
  document.getElementById("p01_report_station").textContent = data.station;
  const time = document.getElementById("p01_report_time");
  if (data.time) {
    time.removeAttribute("data-i18n");
    time.textContent = data.time;
  } else {
    setAlarmLabel(time, "kessel_unknown_date");
  }
  document.getElementById("p01_report_id").textContent = "#" + String(data.sequence).padStart(4, "0");
  const german = document.documentElement.lang === "de";
  for (const key of ["mains_hours", "outage_hours", "backwater_hours"]) {
    const value = data[key].toFixed(1);
    document.getElementById("p01_" + key).textContent = (german ? value.replace(".", ",") : value) + " h";
  }
  document.getElementById("p01_backwater_count").textContent = data.backwater_count;
  document.getElementById("p01_flap_count").textContent = data.flap_count;
}

function setAlarmLabel(element, key) {
  element.dataset.i18n = key;
  element.textContent = user_translations[key][document.documentElement.lang === "de" ? "de" : "en"];
}

function renderComfortAck({comfortAck, comfortStation, canRequestAck, last, unacknowledged, available}) {
  const button = document.getElementById("p01_comfort_ack");
  const status = document.getElementById("p01_comfort_status");
  const note = document.getElementById("p01_comfort_detail");
  document.getElementById("p01_comfort_station").textContent = comfortStation || last?.station || "";
  button.hidden = !available || !canRequestAck || !last?.sequence;
  button.disabled = isGitHubPages();
  button.dataset.sequence = last?.sequence || "";
  status.className = comfortAck === "confirmed" ? "is-connected" :
    ["queued", "sent", "tone", "toneOnly"].includes(comfortAck) ? "is-active" :
    ["failed", "expired", "unconfirmed"].includes(comfortAck) ? "is-error" : "";
  status.classList.toggle("alarm-muted", comfortAck === "tone" || comfortAck === "toneOnly");
  note.hidden = false;
  switch (comfortAck) {
    case "ready":
      setAlarmLabel(status, "comfort_ready");
      setAlarmLabel(note, "comfort_scope");
      break;
    case "queued":
      setAlarmLabel(status, "comfort_queued");
      setAlarmLabel(note, "comfort_wait_poll");
      break;
    case "sent":
      setAlarmLabel(status, "comfort_sent");
      setAlarmLabel(note, "comfort_wait_reply");
      break;
    case "tone":
    case "toneOnly":
      setAlarmLabel(status, "comfort_tone");
      setAlarmLabel(note, comfortAck === "tone" ? "comfort_wait_fault" : "comfort_tone_only");
      break;
    case "confirmed":
      setAlarmLabel(status, "comfort_confirmed");
      setAlarmLabel(note, "comfort_cause");
      break;
    case "expired":
      setAlarmLabel(status, "comfort_expired");
      setAlarmLabel(note, "comfort_not_sent");
      break;
    case "unconfirmed":
      setAlarmLabel(status, "comfort_unconfirmed");
      setAlarmLabel(note, "comfort_check");
      break;
    case "failed":
      setAlarmLabel(status, "comfort_failed");
      setAlarmLabel(note, "comfort_check_modem");
      break;
    default:
      setAlarmLabel(status, "comfort_unavailable");
      note.hidden = !unacknowledged;
      if (!note.hidden) setAlarmLabel(note, "comfort_missing_sms");
  }
}

let dashboardMessages;
let dashboardFilter = "open";
let dashboardDay;

// Use the controller's local date, including when the browser is in a different time zone.
function updateAlarmDays() {
  const today = document.getElementById("p12_ntp_date").value;
  if (dashboardDay === today) return;
  dashboardDay = today;
  document.querySelectorAll("#p01_alarm_list .alarm-day").forEach(heading => {
    const day = heading.dataset.day;
    if (!day) setAlarmLabel(heading, "kessel_unknown_date");
    else if (day === today) setAlarmLabel(heading, "kessel_today");
    else if (Date.parse(today) - Date.parse(day) === 86400000) setAlarmLabel(heading, "kessel_yesterday");
    else {
      heading.removeAttribute("data-i18n");
      heading.textContent = day;
    }
  });
}

function alarmRow(alarm) {
  const row = document.getElementById("p01_alarm_row").content.firstElementChild.cloneNode(true);
  const local = row.querySelector(".alarm-local");
  const clearance = row.querySelector(".alarm-clearance");
  row.classList.toggle("acknowledged", alarm.acknowledged);
  row.querySelector("time").textContent = alarm.time?.slice(11) || "—";
  row.querySelector(".alarm-code").textContent = alarm.id;
  row.querySelector(".alarm-name").textContent = alarm.text || "—";
  if (alarm.state === "pending") {
    clearance.hidden = false;
    clearance.classList.add("is-active");
    setAlarmLabel(clearance, "kessel_alarm_pending");
  } else if (alarm.state === "cleared") {
    clearance.hidden = false;
    clearance.classList.add("cleared");
    const label = document.createElement("span");
    setAlarmLabel(label, "kessel_alarm_cleared_at");
    clearance.append(label);
    if (alarm.clearedAt) {
      const sameDay = alarm.time?.slice(0, 10) === alarm.clearedAt.slice(0, 10);
      clearance.append(" " + (sameDay ? alarm.clearedAt.slice(11, 16) : alarm.clearedAt));
    }
  }
  if (alarm.acknowledged) {
    const done = document.createElement("span");
    done.className = "alarm-done";
    setAlarmLabel(done, "kessel_locally_acknowledged");
    local.replaceWith(done);
  } else {
    setAlarmLabel(local, "kessel_ack");
    if (isGitHubPages()) local.disabled = true;
    local.addEventListener("click", () => {
      if (typeof ws === "undefined" || ws?.readyState !== WebSocket.OPEN) return;
      document.getElementById("p01_ack_failed").hidden = true;
      sendData("kessel_ack", JSON.stringify({sequence: alarm.sequence, index: alarm.index}));
    });
  }
  return row;
}

function renderDashboardAlarms() {
  if (!dashboardMessages) return;
  const {alarms, available, unacknowledged, acknowledged} = dashboardMessages;
  const done = acknowledged ?? alarms.filter(alarm => alarm.acknowledged).length;
  const counts = {open: unacknowledged, done, all: unacknowledged + done};
  const active = available && unacknowledged > 0;
  const total = document.getElementById("p01_alarm_total");
  total.classList.toggle("is-error", active);
  total.textContent = available ? counts.open : "—";
  document.getElementById("p01_alarm_done").textContent = available ? done : "—";
  document.querySelectorAll('a[data-tab="tab1"]').forEach(link => link.classList.toggle("has-active-alarm", active));
  document.querySelectorAll(".alarm-filters button").forEach(button => {
    const key = button.dataset.filter;
    button.setAttribute("aria-pressed", String(key === dashboardFilter));
    button.disabled = !available;
    const count = button.querySelector("b");
    count.textContent = available ? counts[key] : "—";
    count.classList.toggle("is-error", key === "open" && active);
  });

  const list = document.getElementById("p01_alarm_list");
  const visible = available ? alarms.filter(alarm => dashboardFilter === "all" ||
    alarm.acknowledged === (dashboardFilter === "done")) : [];
  // The ESP sends two groups. Merge by arrival order even for identical or missing times.
  visible.sort((a, b) => b.sequence - a.sequence || a.index - b.index);
  const rows = [];
  let previousDay;
  for (const alarm of visible) {
    const day = alarm.time?.slice(0, 10) || "";
    if (day !== previousDay) {
      const heading = document.createElement("h3");
      heading.className = "alarm-day";
      heading.dataset.day = day;
      rows.push(heading);
      previousDay = day;
    }
    rows.push(alarmRow(alarm));
  }
  if (!rows.length) {
    const empty = document.createElement("p");
    empty.className = "alarm-empty";
    setAlarmLabel(empty, !available ? "kessel_history_unavailable" : !counts.all ? "kessel_no_alarms" :
      dashboardFilter === "open" ? "kessel_all_done" : "kessel_no_done");
    rows.push(empty);
  }
  list.replaceChildren(...rows);
  dashboardDay = undefined;
  updateAlarmDays();
  document.getElementById("p01_alarm_more").hidden = !available || visible.length >= counts[dashboardFilter];
  document.getElementById("p01_recent_alarms").hidden = false;
}
