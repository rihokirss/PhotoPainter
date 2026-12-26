const $ = (id) => document.getElementById(id),
  promptBox = $('prompt'),
  editor = $('editor'),
  canvas = $('canvas'),
  ctx = canvas.getContext('2d');
const imgUrl = (id) => '/api/photo?id=' + id;
const tick = '<span class="check"><svg><use href="#check"/></svg></span>';
const styles = ['Foto', 'Akvarell', 'Õlimaal', 'Illustratsioon'];
const ideas = [
  'Kaks sookurge rabajärve ääres, madal hommikuudu ja kuldne päikesetõus',
  'Punane tuletorn Saaremaa kivisel rannikul, türkiissinine meri ja valged kajakad',
  'Lumekakk männipuul, taustal tähine taevas ja rohelised virmalised',
  'Õitsev õunapuu vana talumaja kõrval, päikeseline maikuu õhtu',
  'Terve uudishimulik rebane sammub üle suvise lilleaasa, pehme õhtuvalgus',
];
let style = 0,
  latest = null,
  pending = false,
  offline = true,
  poll,
  generation = 0,
  warning = '',
  key = '',
  lastIdea = -1;

for (const dialog of document.querySelectorAll('dialog')) {
  const title = dialog.querySelector('h2'),
    row = document.createElement('div'),
    b = document.createElement('button');
  row.className = 'row';
  b.className = 'icon';
  b.innerHTML = '<svg><use href="#close"/></svg>';
  b.setAttribute('aria-label', 'Sulge');
  b.onclick = () => dialog.close();
  dialog.prepend(row);
  row.append(title, b);
}
styles.forEach((text, i) => {
  const b = document.createElement('button');
  b.type = 'button';
  b.className = 'style';
  b.innerHTML = '<i>' + tick + '</i>';
  b.append(text);
  b.setAttribute('aria-pressed', i === 0);
  b.onclick = () => {
    style = i;
    document.querySelectorAll('.style').forEach((el, j) => el.setAttribute('aria-pressed', j === i));
  };
  document.querySelector('.styles').append(b);
});
function count() {
  $('counter').textContent = promptBox.value.length + ' / 800';
  promptBox.setCustomValidity('');
}
promptBox.oninput = count;
$('idea').onclick = () => {
  let n;
  do n = Math.floor(Math.random() * ideas.length);
  while (n === lastIdea);
  lastIdea = n;
  promptBox.value = ideas[n];
  count();
  promptBox.focus();
};
function locked() {
  return offline || pending || !latest || latest.busy;
}
function protect(id) {
  return !id || id === latest?.id;
}
const toneKeys = ['brightness', 'saturation', 'contrast'];
function locks() {
  const lock = locked();
  for (const id of ['rotate', 'climate', 'send', 'remove', 'erase', 'deleteOne']) $(id).disabled = lock;
  $('create').disabled = lock || !latest?.aiReady;
  $('erase').disabled = lock || !latest?.timeReady;
  $('autoDescribe').disabled = lock;
  lockSettings(lock);
  lockDetails(lock);
  $('manage').disabled = !latest?.count || pending;
  $('trash').disabled = !latest;
  const blank = !latest?.id && !latest?.climate;
  $('expand').disabled = $('framePhoto').disabled = $('details').disabled = blank && !candidate;
  $('sendPick').disabled = lock || !candidate;
  for (const b of document.querySelectorAll('.favorite,.restore')) b.disabled = lock;
  $('rotate').disabled = lock || blank;
  $('climate').disabled = lock || (!latest?.id && latest?.climate);
  $('light').disabled = lock || latest?.climate || blank;
  $('roomFocus').disabled = lock;
  $('restorePhoto').disabled = lock;
  const processing = $('processing').checked;
  const changed = processing !== latest?.processing || toneKeys.some((k) => Number($(k).value) !== latest?.[k]);
  $('compareHybrid').disabled = $('compareDither').disabled = lock || latest?.climate || blank || changed;
  // After an update the panel may still show the last processed image.
  // Reapplying the original skips the refresh if its packed pixels already match.
  $('applyLight').disabled = lock || latest?.climate || blank || (processing && !changed);
  $('show').disabled =
    lock || (previewId === latest?.id && !latest?.climate && !latest?.ditherTest) || previewId === 'room';
  const current = !!previewId && previewId === latest?.id;
  $('deleteOne').hidden =
    !previewId || previewId === 'room' || (current && (latest.climate || latest.count < 2));
  $('deleteOne').disabled = lock || !latest?.timeReady || !details.has(previewId);
  $('show').textContent =
    current && latest?.ditherTest
      ? 'Taasta foto'
      : previewId === 'room' || (current && !latest?.climate)
        ? 'Juba raamil'
        : 'Saada raamile';
  $('remove').disabled = lock || !latest?.timeReady || !selected.size;
  $('remove').querySelector('span').textContent =
    'Kustuta' + (selected.size ? ' (' + selected.size + ')' : '');
  $('createText').textContent =
    latest?.state === 'Loon pilti'
      ? 'Loon pilti…'
      : latest?.state === 'Ekraan uueneb'
        ? 'Ekraan uueneb…'
        : pending
          ? 'Saadan…'
          : 'Loo ja kuva raamil';
}
function message() {
  let text = warning || '';
  if (offline) text = 'Raam pole võrgus. Kui raam magab, vajuta korraks PWR või KEY.';
  else if (latest?.busy)
    text =
      latest.state === 'Loon pilti'
        ? 'Loon pilti. Valmis foto ilmub automaatselt raamile.'
        : latest.state === 'Ekraan uueneb'
          ? 'Ekraan uueneb. See võtab umbes 30 sekundit.'
          : latest.state;
  else if (!text && (latest?.error || latest?.state?.startsWith('Mikrofonid '))) text = latest.state;
  else if (!text && latest && !latest.keySet)
    text = 'OpenAI kasutamiseks lisa API-võti raami seadetes jaotises „Seade“.';
  else if (!text && latest && !latest.aiReady)
    text = latest.timeReady ? 'Kontrolli API võtit ja salvestusruumi.' : 'Ootan võrgukella…';
  $('message').textContent = text;
  $('message').classList.toggle('bad', !!(offline || warning || latest?.error));
}
function warn(msg) {
  warning = msg;
  message();
}
function display(s) {
  const old = latest;
  latest = s;
  offline = false;
  $('online').textContent = 'Ühendatud';
  $('online').classList.remove('off');
  if (!old || old.id !== s.id || old.climate !== s.climate) candidate = null;
  if (!old || toneKeys.some((k) => old[k] !== s[k])) curve('tone', s);
  document.body.classList.toggle('landscape', !!s.wide);
  displaySettings(s);
  if (s.climate && (old?.roomAt !== s.roomAt || old?.wide !== s.wide ||
      old?.roomPhoto !== s.roomPhoto || old?.roomRevision !== s.roomRevision))
    $('current').removeAttribute('src');
  renderStage();
  $('toggle').textContent = s.climate ? 'Taasta foto' : 'Kuva näidud';
  $('autoDescribe').checked = !!s.autoDescribe;
  $('uploadCost').hidden = !s.autoDescribe || !s.keySet;
  $('queue').textContent = s.queueMs == null ? '—' : s.queueMs + ' ms';
  $('gaps').textContent = s.audioGaps ?? '—';
  const mic = s.mic;
  $('micReport').hidden = mic?.p90?.length !== 3;
  if (!$('micReport').hidden) {
    $('micMode').textContent = mic.dsp ? 'Kajasummutus ja müravähendus' : 'Üks mikrofon';
    $('micLevels').textContent = mic.p90[0] + ' / ' + mic.p90[1] + ' dBFS';
    $('micOutput').textContent = mic.p90[2] + ' dBFS';
  }
  const nextKey = [s.revision, s.count, s.trashCount, ...s.photos].join('|');
  if (!old || key !== nextKey) {
    key = nextKey;
    selected.clear();
    loadCatalog(s);
  } else if (old.id !== s.id || old.climate !== s.climate) {
    selected.delete(s.id);
    drawGallery();
  }

  $('temp').textContent = s.temperature == null ? '—' : s.temperature.toFixed(1).replace('.', ',') + ' °C';
  $('humidity').textContent = s.humidity == null ? '—' : Math.round(s.humidity) + ' %';
  $('roomTemp').textContent = $('temp').textContent;
  $('roomHumidity').textContent = $('humidity').textContent;
  const percent = s.battery >= 0 ? s.battery + '%' : '';
  const nearFull = s.charge === 'charging' && s.nearFull;
  const charging = s.charge === 'charging' && !nearFull;
  const powerState = {
    charging: 'Aku laeb',
    full: 'Aku täis',
    idle: 'USB · aku ei lae',
    noBattery: 'USB · akut ei tuvastatud',
    battery: s.powerSaver ? 'Säästurežiim' : percent && s.battery <= 15 ? 'Aku hakkab tühjaks saama' : 'Akutoide',
  }[s.charge] || (s.usb ? 'USB · laadimisolek teadmata' : 'Toide teadmata');
  const power = nearFull ? percent + ' · Praktiliselt täis'
    : percent ? powerState + ' · ' + percent : powerState;
  $('actualCharge').textContent = powerState;
  $('battery').textContent = charging ? ('Laeb ' + percent).trim()
    : s.charge === 'full' ? 'Täis' : percent || (s.usb ? 'USB' : '—');
  $('powerSignal').title = power;
  $('powerSignal').classList.toggle('charging', charging);
  $('level').setAttribute('width', percent ? (12 * s.battery) / 100 : 0);
  $('power').textContent = $('chargeStatus').textContent = power;
  $('wifi').textContent = s.rssi ? s.rssi + ' dBm' : 'Ühendatud';
  $('ap').textContent = s.ap ? '…' + s.ap + ' · kanal ' + s.channel : '—';
  $('storage').textContent = s.sd ? 'microSD' : 'Sisemälu';
  $('duration').textContent = s.seconds
    ? Math.floor(s.seconds / 60) + ' min ' + (s.seconds % 60) + ' s'
    : '—';
  locks();
  message();
}
async function refresh() {
  clearTimeout(poll);
  const index = ++generation;
  try {
    const res = await fetch('/api/status', { cache: 'no-store', signal: AbortSignal.timeout(11000) });
    if (!res.ok) throw Error();
    const s = await res.json();
    if (index !== generation) return;
    display(s);
  } catch {
    if (index !== generation) return;
    offline = true;
    $('online').classList.add('off');
    $('online').textContent = 'Ühenduseta';
    locks();
    message();
  }
  poll = setTimeout(refresh, latest?.busy || pending ? 1600 : 5500);
}
async function request(path, body) {
  const res = await fetch(path, {
    method: 'POST',
    headers: { 'X-Painter': '1' },
    body,
    signal: AbortSignal.timeout(35000),
  });
  if (!res.ok) throw Error(await res.text());
}
async function submit(task) {
  if (locked()) return;
  ++generation;
  clearTimeout(poll);
  pending = true;
  warning = '';
  locks();
  message();
  try {
    await task();
    await new Promise((r) => setTimeout(r, 350));
  } catch (e) {
    warning =
      e.name === 'TypeError' || e.name === 'TimeoutError'
        ? 'Ühendus katkes. Kontrolli raami olekut enne uuesti saatmist.'
        : e.message;
  } finally {
    pending = false;
    await refresh();
  }
}
function post(path, body) {
  return submit(() => request(path, body));
}
$('composer').onsubmit = (e) => {
  e.preventDefault();
  const text = promptBox.value.trim();
  if (locked() || !latest.aiReady) return;
  if (!text || new TextEncoder().encode(text).length > 1990) {
    promptBox.setCustomValidity(text ? 'Pildisoov on liiga pikk. Lühenda seda veidi.' : 'Kirjuta pildisoov.');
    return promptBox.reportValidity();
  }
  post('/api/generate', text + '\nSoovitud stiil: ' + styles[style] + '.');
};
promptBox.onkeydown = (e) => {
  if (e.key === 'Enter' && (e.ctrlKey || e.metaKey)) $('composer').requestSubmit();
};
function curve(id, { brightness = 0, saturation = 0, contrast = 0 }) {
  const table = Array.from({ length: 33 }, (_, i) => {
    const x = i / 32,
      v = x + brightness * 0.04 * x * (1 - x);
    return Math.min(1, Math.max(0, 0.5 + (v - 0.5) * (1 + contrast / 100)));
  }).join(' ');
  $(id)
    .querySelectorAll('feComponentTransfer > *')
    .forEach((node) => node.setAttribute('tableValues', table));
  $(id)
    .querySelector('feColorMatrix')
    .setAttribute('values', 1 + saturation / 100);
}
function changeLight() {
  const tone = {};
  for (const k of toneKeys) {
    const v = (tone[k] = Number($(k).value));
    $(k + 'Value').textContent = (v > 0 ? '+' : '') + v + ' %';
  }
  const enabled = $('processing').checked;
  for (const k of toneKeys) $(k).disabled = !enabled;
  curve('draft', enabled ? tone : {});
  locks();
}
$('processing').onchange = changeLight;
function preset(values) {
  $('processing').checked = values.processing ?? true;
  for (const k of toneKeys) $(k).value = values[k] || 0;
  changeLight();
}
$('light').onclick = () => {
  framedPhoto($('sample'), latest.id, latest.wide);
  $('sample').style.transform = $('current').style.transform;
  preset(latest);
  $('toneDialog').showModal();
};
for (const k of toneKeys) $(k).oninput = changeLight;
$('compareDither').onclick = () => {
  $('toneDialog').close();
  post('/api/dither?id=' + latest.id);
};
$('compareHybrid').onclick = () => {
  $('toneDialog').close();
  post('/api/hybrid?id=' + latest.id);
};
$('restorePhoto').onclick = () => post('/api/show?id=' + latest.id);
$('resetLight').onclick = () => preset({ saturation: Number($('saturation').defaultValue) });
$('vivid').onclick = () => preset({ brightness: Number($('brightness').value), saturation: 32, contrast: 8 });
$('applyLight').onclick = () => {
  $('toneDialog').close();
  post(
    '/api/brightness?id=' +
      (Number($('brightness').value) + 20) +
      '&sat=' +
      $('saturation').value +
      '&contrast=' +
      $('contrast').value +
      '&on=' +
      Number($('processing').checked),
  );
};
for (const action of ['climate', 'rotate'])
  $(action).onclick = () => {
    $('info').close();
    post('/api/' + action);
  };

$('autoDescribe').onchange = () => post('/api/auto?id=' + Number($('autoDescribe').checked));
