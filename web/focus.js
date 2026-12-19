// The frame always keeps the short axis. Only the long-axis start is editable.
let focusBox, manualStart;
function lockFocus(lock) {
  $('focusSave').disabled = lock || manualStart === focusBox.manual;
  $('focusAuto').disabled = lock || manualStart === undefined;
  $('focusOffset').disabled = lock;
}
function moveFocus(start) {
  manualStart = start;
  const offset = start ?? autoStart(focusBox);
  $('focusOffset').value = offset;
  $('focusImage').style.setProperty('--offset', offset / 8 + '%');
  lockFocus(locked());
}
$('focusEdit').onclick = () => {
  const source = $('previewPhoto');
  const box = details.get(previewId)?.crop;
  if (!source.complete || !source.naturalWidth || !box || locked()) return;
  const wide = source.naturalWidth > source.naturalHeight;
  if (wide !== box.wide) return;
  focusBox = box;
  $('focusOriginal').src = source.src;
  $('focusTitle').textContent = wide ? 'Rõhtfoto püstvaates' : 'Püstfoto rõhtvaates';
  $('focusImage').classList.toggle('wideSource', focusBox.wide);
  $('focusFormat').textContent = focusBox.wide ? 'Püstine lõige' : 'Rõhtne lõige';
  const redraw = latest.id === previewId && !latest.climate && latest.wide !== focusBox.wide;
  $('focusNote').textContent = redraw
    ? 'Salvestamisel uueneb ka raami ekraan.'
    : 'Lõige salvestub sellele fotole. Originaal jääb alles.';
  moveFocus(focusBox.manual);
  $('focusDialog').showModal();
};
$('focusOffset').oninput = (e) => moveFocus(Number(e.target.value));
$('focusAuto').onclick = () => moveFocus(undefined);
$('focusCancel').onclick = () => $('focusDialog').close();
function focusPosition(event) {
  const box = $('focusImage').getBoundingClientRect();
  return (
    800 * (focusBox.wide ? (event.clientX - box.left) / box.width : (event.clientY - box.top) / box.height)
  );
}
let press, initialStart;
$('focusImage').onpointerdown = (event) => {
  if (locked() || !event.isPrimary || event.button !== 0) return;
  event.currentTarget.setPointerCapture(event.pointerId);
  press = focusPosition(event);
  initialStart = Number($('focusOffset').value);
};
function dragFocus(event) {
  if (!event.currentTarget.hasPointerCapture(event.pointerId) || locked()) return;
  const pos = focusPosition(event);
  const delta = pos - press;
  if (event.type === 'pointermove' && Math.abs(delta) < 4) return;
  const start = Math.abs(delta) < 4 ? pos - 144 : initialStart + delta;
  moveFocus(Math.max(0, Math.min(512, Math.round(start))));
}
$('focusImage').onpointermove = $('focusImage').onpointerup = dragFocus;
$('focusSave').onclick = async () => {
  if (locked() || !details.has(previewId)) return;
  const id = previewId,
    start = manualStart ?? 'auto';
  await submit(async () => {
    await request('/api/focus?id=' + id + '&start=' + start);
    $('focusDialog').close();
    if (previewId === id) $('preview').close();
  });
  if (warning) $('focusNote').textContent = warning;
};
