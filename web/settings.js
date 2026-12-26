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
  $('slideFavorites').disabled = $('quietHours').disabled = lock;
  $('surprise').disabled = lock || !(latest?.count > (latest.id ? 1 : 0));
  wifiPanel.lock(lock);
  $('roomMode').disabled = $('measureRoom').disabled = lock;
}
function displaySettings(s) {
  displayKey(s);
  displayDevice(s);
  $('portrait').setAttribute('aria-pressed', !s.wide);
  $('landscape').setAttribute('aria-pressed', !!s.wide);
  $('slides').value = s.dailyPhoto ? 'daily' : String(s.slideMinutes || 0);
  $('slideFavorites').checked = !!s.slideFavorites && !s.dailyPhoto;
  $('slideFavorites').parentElement.hidden = !s.slideMinutes;
  $('quietHours').checked = !!s.quietHours;
  $('quietHours').parentElement.hidden = !(s.slideMinutes || s.roomMode);
  $('surprise').hidden = !(s.count > (s.id ? 1 : 0));
  $('formatHint').textContent = s.wide ? 'Rõhtfoto · 5:3' : 'Püstfoto · 3:5';
  const position = s.wide ? 'Rõhtne' : 'Püstine';
  const active = s.slideMinutes || s.dailyPhoto;
  const waiting = !s.timeReady && (s.dailyPhoto || s.quietHours);
  const paused = s.slidesPaused || waiting || s.powerSaver;
  const saverHint = 'Säästurežiim · automaatne värskendus on pausil. Jätkamiseks ühenda laadija.';
  $('formatLabel').textContent =
    position + ' · ' + (active ? (paused ? 'Pausil' : $('slides').selectedOptions[0].textContent) : 'Seaded');
  let hint = '';
  if (active && s.powerSaver) hint = saverHint;
  else if (active && s.climate) hint = 'Pildid vahetuvad taas, kui taastad foto.';
  else if (active && waiting) hint = 'Ootan võrgukella.';
  else if (s.slidesPaused)
    hint = s.slideFavorites ? 'Märgi galeriis südamega veel mõni foto.' : 'Lisa galeriisse vähemalt kaks fotot.';
  else if (s.dailyPhoto) hint = 'Igal hommikul kell 8 üks lemmik. Kordused algavad pärast täisringi.';
  else if (s.slideMinutes) hint = 'Akutoitel vahetuvad pildid alates 10% laetusest. Värskendus kestab umbes 30 sekundit.';
  else if (!$('surprise').hidden) hint = '„Üllata mind“ näitab raamil juhuslikku fotot galeriist.';
  $('slideHint').textContent = hint;
  $('roomMode').value = String(s.roomMode || 0);
  $('roomHint').textContent = s.powerSaver && s.roomMode === 1 ? saverHint
    : s.roomMode === 1
      ? s.quietHours
        ? 'Näidud uuenevad iga 10 minuti järel. Öörahu ajal jääb ekraan samaks.'
        : 'Näitude vaates vilgub kogu ekraan iga 10 minuti järel.'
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
function saveSlides() {
  const value = $('slides').value;
  const daily = value === 'daily';
  const favorites = daily || (value !== '0' && $('slideFavorites').checked);
  const flags = Number(favorites) + (daily ? 2 : 0) + ($('quietHours').checked ? 4 : 0);
  post('/api/slides?id=' + (daily ? 0 : value) + '&flags=' + flags);
}
$('slides').onchange = $('slideFavorites').onchange = $('quietHours').onchange = saveSlides;
$('surprise').onclick = () => {
  $('info').close();
  post('/api/surprise');
};
$('roomMode').onchange = () => post('/api/room-mode?id=' + $('roomMode').value);
$('measureRoom').onclick = () => {
  $('info').close();
  post('/api/measure');
};

let shownName;
$('lightMode').onchange = () => post('/api/lights?id=' + $('lightMode').value);
$('testLights').onclick = () => post('/api/test-lights');
function displayDevice(s) {
  $('batteryVoltage').textContent = s.batteryMv > 0
    ? (s.batteryMv / 1000).toFixed(3).replace('.', ',') + ' V' : '—';
  $('chargePhase').textContent = [
    'Väike algvool', 'Eellaadimine', 'Püsivool', 'Püsipinge', 'Lõpetatud', 'Peatatud',
  ][s.chargePhase] || '—';
  $('chargeLimit').textContent = s.terminationEnabled == null ? '—'
    : !s.terminationEnabled ? 'Väljas'
    : s.terminationMa >= 0 ? 'Sees · ' + s.terminationMa + '\u00a0mA' : 'Sees · piir teadmata';
  $('lastFull').textContent = s.lastFull
    ? new Date(s.lastFull * 1000).toLocaleString('et-EE', { dateStyle: 'short', timeStyle: 'short' })
    : 'Andmed puuduvad';
  $('lightMode').value = s.quietLights ? '1' : '0';
  $('redHint').textContent = s.quietLights
    ? 'Punane vilgub vea korral kiiresti 3 sekundit. Aku ja töö märguanded on väljas.'
    : 'Püsiv punane näitab laadimist. Sähvatus iga 3 s järel tähendab, et akut on kuni 15%. Vea korral vilgub punane kiiresti 10 sekundit.';
  $('greenHint').textContent = 'Püsiv roheline näitab aktiivset mikrofoni.' +
    (s.quietLights ? '' : ' Sähvatus iga 3 s järel tähendab täis või praktiliselt täis akut USB-toitel. Ühtlane vilkumine näitab pildi töötlemist või uuendust.');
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
