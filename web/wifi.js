// Shared by the settings panel and the isolated, offline setup page.
const wifiPanel = (() => {
  const el = (id) => document.getElementById(id);
  const setup = !!el('wifiSetup');
  const panel = document.querySelector('.wireless');
  const result = el('networkResult');
  const note = el('scanNote');
  const form = el('networkForm');
  const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
  let revision = 0,
    scanning = false,
    sending = false,
    blocked = false;
  let connecting = '',
    current = '',
    checked = 0,
    stage = '',
    remembered = [];
  const node = (tag, text, cls = '') => {
    const n = document.createElement(tag);
    n.className = cls;
    n.textContent = text;
    return n;
  };
  function action(text, fn, cls = 'netLink') {
    const b = node('button', text, cls);
    b.type = 'button';
    b.onclick = fn;
    return b;
  }
  function lock(value) {
    blocked = value;
    for (const b of panel.querySelectorAll('button'))
      b.disabled = blocked || sending || scanning || b.dataset.unsupported === 'yes';
  }
  function clear() {
    form.reset();
    form.hidden = true;
  }
  function choose(name = '') {
    clear();
    result.textContent = '';
    el('ssid').value = name;
    el('ssid').hidden = el('ssidLabel').hidden = !!name;
    el('chosenWifi').textContent = name || 'Peidetud võrk';
    form.hidden = false;
    el(name ? 'wifiPass' : 'ssid').focus();
    form.scrollIntoView({ block: 'nearest' });
  }
  async function getList() {
    const r = await fetch('/api/networks', { cache: 'no-store' });
    if (!r.ok) throw Error();
    return r.json();
  }
  function render(data) {
    revision = data.revision || 0;
    const list = el('wifiList');
    if (setup && data.failed && list.childElementCount) {
      note.textContent = 'Uus otsing ebaõnnestus. Näitan eelmise otsingu võrke.';
      return;
    }
    const saved = setup ? [] : data.saved || [];
    remembered = saved;
    list.replaceChildren();
    const groups = new Map();
    for (const ap of (data.aps || []).sort((a, b) => b.rssi - a.rssi)) {
      if (!groups.has(ap.name)) groups.set(ap.name, []);
      groups.get(ap.name).push(ap);
    }
    for (const [name, aps] of groups) {
      const best = aps.find((a) => a.supported) || aps[0];
      const known = saved.includes(name);
      const row = node('div', '', 'wifiRow');
      const pick = action('', () => choose(name), 'netPick');
      const bars = node('span', '', 'netBars');
      const count = best.rssi >= -55 ? 4 : best.rssi >= -67 ? 3 : best.rssi >= -75 ? 2 : 1;
      for (let i = 0; i < 4; i++) bars.append(node('i', '', i < count ? 'on' : ''));
      const label = node('span', '', 'netName');
      label.append(node('strong', name));
      const info = !best.supported
        ? 'Ei toeta seda turvarežiimi'
        : name === current
          ? 'Ühendatud'
          : known
            ? 'Salvestatud'
            : 'Parooliga';
      label.append(node('small', info));
      pick.append(bars, label, node('span', best.rssi + ' dBm', 'netPower'));
      if (!best.supported) pick.dataset.unsupported = 'yes';
      row.append(pick);
      const details = node('details', '', 'stations');
      details.append(node('summary', aps.length === 1 ? '1 tugijaam' : aps.length + ' tugijaama'));
      for (const a of aps) {
        const used = !setup && current === name && latest?.ap === a.ap;
        details.append(
          node('small', (used ? '✓ ' : '') + 'Kanal ' + a.channel + ' · …' + a.ap + ' · ' + a.rssi + ' dBm'),
        );
      }
      row.append(details);
      if (known && name !== current && best.supported)
        row.append(action('Ühenda', () => joinSaved(name), 'netLink quickJoin'));
      list.append(row);
    }
    note.textContent = data.failed
      ? 'Otsing ebaõnnestus. Proovi uuesti või sisesta nimi valikust „Peidetud võrk“.'
      : groups.size
        ? ''
        : 'Nähtavaid võrke ei leitud.';
    el('remembered').hidden = !saved.length;
    el('savedNumber').textContent = '(' + saved.length + '/10)';
    el('savedList').replaceChildren();
    for (const name of saved) {
      const row = node('div', '', 'savedRow');
      row.append(
        node('strong', name),
        action('Muuda parooli', () => choose(name)),
        action('Unusta', () => forget(name), 'netLink removeNet'),
      );
      el('savedList').append(row);
    }
    lock(blocked);
  }
  async function send(path, body) {
    const r = await fetch(path, { method: 'POST', headers: { 'X-Painter': '1' }, body });
    if (!r.ok) throw Error(r.status === 409 ? 'Raam on hõivatud.' : 'Raam ei kinnitanud toimingut.');
  }
  async function scan() {
    if (blocked || scanning || sending) return;
    scanning = true;
    lock(blocked);
    note.textContent = 'Otsin võrke…';
    try {
      const old = await getList();
      await send('/api/scan');
      for (let i = 0; i < 26; i++) {
        await sleep(500);
        const data = await getList();
        if (data.revision && data.revision !== old.revision) {
          render(data);
          checked = Date.now();
          return;
        }
      }
      throw Error();
    } catch {
      note.textContent = 'Otsing jäi pooleli. Proovi hetke pärast uuesti.';
    } finally {
      scanning = false;
      lock(blocked);
    }
  }
  async function operate(fn) {
    if (blocked || sending || scanning) return;
    sending = true;
    lock(blocked);
    try {
      await fn();
    } catch (e) {
      result.textContent = 'Raam ei kinnitanud toimingut. Kontrolli ühendust ja proovi uuesti.';
    } finally {
      sending = false;
      lock(blocked);
      if (!setup) refresh();
    }
  }
  function joinSaved(name) {
    operate(async () => {
      await send('/api/rejoin', name);
      connecting = name;
      result.textContent = 'Ühendan… Ava uues võrgus photopainter.local.';
    });
  }
  function forget(name) {
    const extra = name === current ? ' Praegune ühendus jääb alles kuni katkestuse või taaskäivituseni.' : '';
    if (!confirm('Kas unustada „' + name + '“?' + extra)) return;
    operate(async () => {
      await send('/api/forget', name);
      await sleep(400);
      result.textContent = 'Kontrollin salvestatud võrke…';
      checked = 0;
    }).then(async () => {
      if (!checked) {
        await scan();
        result.textContent =
          checked && !remembered.includes(name) ? 'Võrk unustatud.' : 'Kontrolli salvestatud võrke uuesti.';
      }
    });
  }
  form.onsubmit = (event) => {
    event.preventDefault();
    const name = el('ssid').value;
    const password = el('wifiPass').value;
    const encoder = new TextEncoder();
    if (!name || encoder.encode(name).length > 32 || encoder.encode(password).length > 63) {
      result.textContent = 'Võrgu nimi võib olla kuni 32 ja parool kuni 63 baiti.';
      return;
    }
    operate(async () => {
      const bytes = encoder.encode(name + '\n' + password);
      el('wifiPass').value = '';
      result.textContent = 'Saadan seaded raamile…';
      try {
        await send('/api/wifi', await sealSecret('/api/wifi', bytes));
      } finally {
        bytes.fill(0);
      }
      clear();
      if (setup) {
        stage = 'confirm';
        lock(true);
        result.textContent = messages.confirm;
        result.scrollIntoView({ block: 'nearest' });
      } else {
        checked = 0;
        connecting = name;
        result.textContent = 'Raam proovib uut võrku. Ühendu sama võrguga ja ava photopainter.local.';
      }
    });
  };
  el('manualWifi').onclick = () => choose();
  el('scanWifi').onclick = scan;
  el('closeWifi').onclick = clear;
  const messages = {
    scanning: 'Otsin võrke…',
    confirm: 'Kinnita 30 sekundi jooksul lühikese KEY-vajutusega raamil.',
    joining: 'Kontrollin ühendust…',
    failed: 'Ühendust ei saanud. Kontrolli parooli ja proovi uuesti.',
    full: 'Kümme võrku on juba salvestatud. Eemalda mõni võrk raami tavaseadetes.',
    expired: 'Kinnituse aeg lõppes. Vajadusel ava seadistus uuesti.',
    done: 'Ühendatud! Seadistusvõrk sulgub.',
  };
  async function monitor() {
    try {
      const r = await fetch('/api/setup', { cache: 'no-store' });
      if (!r.ok) throw Error();
      const next = await r.text();
      if (next !== stage && !sending) {
        stage = next;
        lock(['scanning', 'confirm', 'joining', 'done', 'closed'].includes(stage));
        result.textContent = messages[stage] || '';
        if (!blocked && !revision && !scanning) render(await getList());
      }
    } catch {
      if (stage === 'done') return;
      result.textContent = 'Ühendus seadistusvõrguga katkes. Kontrolli, kas raam on uues võrgus.';
      stage = '';
    }
    setTimeout(monitor, 900);
  }
  if (setup) {
    lock(true);
    monitor();
  }
  return {
    lock,
    clear,
    open() {
      if (!checked || Date.now() - checked > 30000) scan();
    },
    status(s) {
      current = s.ssid || '';
      if (!connecting || s.busy) return;
      if (s.error || current === connecting) {
        result.textContent = s.error ? s.state : 'Ühendatud võrguga ' + current + '.';
        connecting = '';
        checked = 0;
      }
    },
  };
})();
