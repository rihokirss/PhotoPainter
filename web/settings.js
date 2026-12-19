const prefsTabs = document.querySelectorAll('.prefsNav button');
function showFrameChoices() {
  framedPhoto(document.querySelector('#portrait i'), latest.id, false);
  framedPhoto(document.querySelector('#landscape i'), latest.id, true);
}
function openSection(id) {
  if (id === 'screenPrefs' && latest) showFrameChoices();
  resetKeyForm();
  for (const tab of prefsTabs) {
    const target = tab.getAttribute('aria-controls');
    tab.setAttribute('aria-pressed', target === id);
    $(target).hidden = target !== id;
  }
  document.querySelector('.prefsBody').scrollTop = 0;
  if (id === 'wifiPrefs') wifiPanel.open();
  else wifiPanel.clear();
}
for (const tab of prefsTabs) tab.onclick = () => openSection(tab.getAttribute('aria-controls'));
$('frameOptions').onclick =
  $('sensors').onclick =
  $('settings').onclick =
    () => {
      openSection('screenPrefs');
      $('info').showModal();
    };
$('info').onclose = () => {
  resetKeyForm();
  wifiPanel.clear();
};

function lockSettings(lock) {
  lockKeyControls(lock);
  $('lightMode').disabled = $('testLights').disabled = lock;
  $('checkRelease').disabled = $('saveName').disabled = $('localName').disabled = lock;
  $('portrait').disabled = $('landscape').disabled = $('slides').disabled = lock;
  wifiPanel.lock(lock);
  $('roomMode').disabled = $('measureRoom').disabled = lock;
}
function displaySettings(s) {
  displayKey(s);
  displayDevice(s);
  $('portrait').setAttribute('aria-pressed', !s.wide);
  $('landscape').setAttribute('aria-pressed', !!s.wide);
  $('slides').value = String(s.slideMinutes || 0);
  $('formatHint').textContent = s.wide ? 'Rõhtfoto · 5:3' : 'Püstfoto · 3:5';
  const position = s.wide ? 'Rõhtne' : 'Püstine';
  $('formatLabel').textContent =
    position +
    ' · ' +
    (s.slideMinutes ? (s.slidesPaused ? 'Pausil' : $('slides').selectedOptions[0].textContent) : 'Seaded');
  $('slideHint').textContent = s.slidesPaused
    ? s.climate
      ? 'Piltide vahetus jätkub, kui taastad foto.'
      : 'Lisa galeriisse vähemalt kaks fotot.'
    : s.slideMinutes
      ? 'Raam vahetab fotosid ka akutoitel. Värskendus kestab umbes 30 sekundit.'
      : 'Vali, kui kaua iga galerii foto ekraanil püsib.';
  $('roomMode').value = String(s.roomMode || 0);
  $('roomHint').textContent =
    s.roomMode === 1
      ? 'Näitude vaates vilgub kogu ekraan iga 10 minuti järel.'
      : 'Näidud uuenevad veebis jooksvalt. Raamil jääb mõõtmise aeg nähtavale.';
  $('measureRoom').hidden = !(s.climate && s.roomPhoto === false && s.id);
  $('networkName').textContent = s.ssid || 'Ühendan…';
  wifiPanel.status(s);
}
for (const [id, value] of [
  ['portrait', 0],
  ['landscape', 1],
])
  $(id).onclick = () => {
    if (!!latest.wide === !!value) return;
    $('info').close();
    post('/api/orientation?id=' + value);
  };
$('slides').onchange = () => post('/api/slides?id=' + $('slides').value);
$('roomMode').onchange = () => post('/api/room-mode?id=' + $('roomMode').value);
$('measureRoom').onclick = () => {
  $('info').close();
  post('/api/measure');
};

let shownName;
$('lightMode').onchange = () => post('/api/lights?id=' + $('lightMode').value);
$('testLights').onclick = () => post('/api/test-lights');
function displayDevice(s) {
  $('lightMode').value = s.quietLights ? '1' : '0';
  $('redHint').textContent = s.quietLights
    ? 'Punane põleb vea korral 3 sekundit.'
    : 'Punane põleb vea korral järgmise toiminguni.';
  $('blinkHint').textContent =
    (s.quietLights
      ? 'Pildi loomisel ja käsitsi uuenduste kontrollimisel tuli ei vilgu.'
      : 'Pildi loomisel ja käsitsi uuenduste kontrollimisel roheline vilgub.') +
    ' Wi-Fi seadistamisel vilgub roheline aeglaselt, KEY kinnituse ootamisel kiiresti.';
  $('lightResult').textContent =
    s.busy && s.state.startsWith('Märgutulede test')
      ? s.state
      : 'Esmalt roheline, siis punane. Kumbki põleb 2 sekundit.';
  if (s.localName && s.localName !== shownName) {
    shownName = s.localName;
    $('localName').value = shownName;
  }
  if (shownName) {
    const link = document.createElement('a');
    link.textContent = shownName + '.local';
    link.href = 'http://' + link.textContent + '/';
    $('nameHint').replaceChildren(s.mdns ? 'Ava ' : 'Ootan mDNS-i · ', link);
  }
  $('version').textContent = (s.firmware || '').split('/').pop();
  const when = s.lastCheck ? new Date(s.lastCheck * 1000).toLocaleString('et-EE') : '';
  $('releaseState').textContent = [
    s.busy && /GitHubi|püsivara/.test(s.state) ? s.state : s.updateResult,
    when && 'Viimane kontroll ' + when,
  ]
    .filter(Boolean)
    .join(' · ');
}
$('localName').oninput = () => $('localName').setCustomValidity('');
$('localForm').onsubmit = (e) => {
  e.preventDefault();
  const field = $('localName');
  const name = field.value
    .trim()
    .toLowerCase()
    .replace(/\.local$/, '');
  if (!/^[a-z0-9]([a-z0-9-]{0,30}[a-z0-9])?$/.test(name) || name === 'photopainter') {
    field.setCustomValidity('Vali muu nimi. Kasuta tähti a–z, numbreid ja sõnade vahel sidekriipsu.');
    field.reportValidity();
    return;
  }
  field.value = name;
  if (name !== shownName) post('/api/local-name', name);
};
$('checkRelease').onclick = () => post('/api/check-release');
