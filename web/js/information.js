// Presentation only: reuse the existing received values; no polling or commands.
function initInformationPages() {
  const updates = new Map();
  const observer = new MutationObserver(mutations => {
    const changed = new Set();
    mutations.forEach(mutation => {
      let target = mutation.target.nodeType === 3 ? mutation.target.parentElement : mutation.target;
      while (target && !updates.has(target)) target = target.parentElement;
      if (target) changed.add(updates.get(target));
    });
    changed.forEach(update => update());
  });
  const watch = (source, update) => {
    const previous = updates.get(source);
    updates.set(source, previous ? () => { previous(); update(); } : update);
    observer.observe(source, { childList: true, characterData: true, subtree: true });
    update();
  };
  document.querySelectorAll('[data-info-state]').forEach(cell => {
    const enabled = cell.dataset.infoEnabled && document.getElementById(cell.dataset.infoEnabled);
    const disabledSource = cell.dataset.infoDisabledSource && document.getElementById(cell.dataset.infoDisabledSource);
    const update = () => {
      const value = cell.textContent.trim().toLowerCase();
      const type = cell.dataset.infoState;
      const connected = /^(verbunden|connected)$/.test(value);
      if (type === 'modem') {
        if (cell.id === 'p01_rs232_status') updateAlarmDays();
        cell.classList.toggle('is-connected', /^(modem aktiv|modem active)$/.test(value));
        cell.classList.toggle('is-error', /^modem[- ]timeout$/.test(value));
        return;
      }
      const disabled = (enabled && !enabled.checked) || (disabledSource && /^(inaktiv|inactive)$/.test(disabledSource.textContent.trim().toLowerCase()));
      cell.classList.toggle('is-active', type === 'number' ? value !== '' && Number(value) > 0 : type === 'on' && /^(ein|on)$/.test(value));
      cell.classList.toggle('is-error', (type === 'error' && /^(fehler|error)$/.test(value)) || (type === 'alarm' && value.includes('>>') && !value.includes('<<')));
      cell.classList.toggle('is-connected', type === 'connection' && connected);
      cell.classList.toggle('is-disconnected', type === 'connection' && !disabled && /^(nicht verbunden|not connected)$/.test(value));
    };
    watch(cell, update);
    if (enabled) enabled.addEventListener('change', update);
    if (disabledSource) watch(disabledSource, update);
  });
  // Reuse the RS232 counters already delivered to the System page.
  document.querySelectorAll('[data-modem-value]').forEach(field => {
    const source = document.getElementById(field.dataset.modemValue);
    watch(source, () => { field.textContent = source.textContent; });
  });
  document.querySelectorAll('[data-info-meter]').forEach(meter => {
    const source = document.getElementById(meter.dataset.infoMeter);
    watch(source, () => {
      const raw = source.textContent.trim();
      const value = Number(raw.replace(',', '.'));
      meter.hidden = raw === '' || !Number.isFinite(value) || value < 0 || value > 100;
      if (!meter.hidden) meter.value = value;
    });
  });
  document.querySelectorAll('[data-selected-file]').forEach(label => {
    const input = document.getElementById(label.dataset.selectedFile);
    input.addEventListener('change', () => {
      if (input.files.length) {
        label.removeAttribute('data-i18n');
        label.textContent = input.files[0].name;
      } else {
        label.dataset.i18n = 'info_no_file';
        const lang = document.getElementById('cfg_lang').value === '1' ? 'en' : 'de';
        label.textContent = user_translations.info_no_file[lang];
      }
      // The existing file-selection handlers enable submission; keep empty selections disabled.
      document.getElementById(input.id === 'ota_file_input' ? 'ota_update_btn' : 'file_upload_btn').disabled = !input.files.length;
      if (!input.files.length) {
        document.getElementById(input.id === 'ota_file_input' ? 'ota_status_txt' : 'upload_status_txt').style.display = 'none';
        if (input.id === 'ota_file_input') document.getElementById('ota_progress_bar').style.display = 'none';
      }
    });
  });
}

// EspWebUI loads logger.enable and logger.level separately from config.json.
function updateUIcallbackSelect(id) {
  if (id === 'cfg_logger_level' && document.getElementById('cfg_logger_enable').value === 'false') {
    document.getElementById(id).value = '0';
  }
}

function initDiagnostics() {
  const page = document.getElementById('tab10');
  const log = document.getElementById('p10_log_view');
  const modem = document.getElementById('p10_modem');
  const clear = document.getElementById('p10_log_clr_btn');
  const crash = document.getElementById('p12_crash_panel');
  const buttons = page.querySelectorAll('[data-diagnostic]');
  const refreshCrash = initCrashDiagnostics();

  // EspWebUI appends or prepends complete rows. Keep one buffer and tag only new rows.
  const output = document.getElementById('p10_log_output');
  new MutationObserver(changes => {
    for (const change of changes) {
      for (const row of change.addedNodes) {
        if (row.nodeType === 1 && /^\[[^\]]+\]\s*[EWIDV]\s+KESSEL:/.test(row.textContent)) {
          row.classList.add('modem-entry');
        }
      }
    }
  }).observe(output, { childList: true });

  function updateVisibility() {
    const active = page.classList.contains('active');
    log.classList.toggle('active', active && !log.hidden);
    if (active && !crash.hidden) refreshCrash();
  }
  for (const button of buttons) {
    button.addEventListener('click', () => {
      if (button.getAttribute('aria-pressed') === 'true') return;
      const key = button.dataset.diagnostic;
      for (const tab of buttons) tab.setAttribute('aria-pressed', String(tab === button));
      log.hidden = key === 'crash';
      crash.hidden = !log.hidden;
      modem.hidden = key !== 'modem';
      clear.hidden = !modem.hidden;
      updateVisibility();
    });
  }
  new MutationObserver(updateVisibility).observe(page, { attributes: true, attributeFilter: ['class'] });
  updateVisibility();
}

function initRestartActions() {
  const settings = document.getElementById('tab12');
  const shortcut = document.getElementById('settings_restart');
  settings.addEventListener('change', event => {
    if (event.target.matches('#cfg_kessel_rx, #cfg_kessel_tx, [id^="cfg_gpio_"], [id^="cfg_wifi_"], [id^="cfg_eth_"]')) shortcut.hidden = false;
  });
  window.addEventListener('webui:message', ({ detail }) => {
    if (detail.type === 'kesselMessages' && detail.setup) shortcut.hidden = false;
  });
  const actions = document.querySelectorAll('.restart-actions button');
  window.addEventListener('webui:connected', () => {
    for (const action of actions) action.disabled = false;
    shortcut.hidden = true;
  });
  for (const button of actions) {
    button.addEventListener('click', () => {
      const lang = document.getElementById('cfg_lang').value === '1' ? 'en' : 'de';
      if (isGitHubPages() || !confirm(user_translations.restart_confirm[lang])) return;
      for (const action of actions) action.disabled = true;
      restartFunction();
    });
  }
}
