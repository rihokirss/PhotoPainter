let picture, x, y, drag;
function draw() {
  const scale =
    Math.max(canvas.width / picture.width, canvas.height / picture.height) * Number($('zoom').value);
  const w = picture.width * scale,
    h = picture.height * scale,
    mx = Math.abs(w - canvas.width) / 2,
    my = Math.abs(h - canvas.height) / 2;
  x = Math.max(-mx, Math.min(mx, x));
  y = Math.max(-my, Math.min(my, y));
  ctx.fillStyle = '#fff';
  ctx.fillRect(0, 0, canvas.width, canvas.height);
  ctx.drawImage(picture, (canvas.width - w) / 2 + x, (canvas.height - h) / 2 + y, w, h);
}
async function importPhoto(file) {
  if (!file || document.querySelector('dialog[open]:not(#importer)')) return;
  $('importer').close();
  try {
    picture = await createImageBitmap(file);
    const original = findOriginal(picture);
    $('useOriginal').hidden = !original;
    $('send').textContent = original ? 'Lisa koopiana' : 'Lisa ja kuva';
    $('useOriginal').onclick = () => {
      if (!details.has(original)) return;
      editor.close();
      preview(original);
    };
    x = y = 0;
    canvas.width = latest?.wide ? 800 : 480;
    canvas.height = latest?.wide ? 480 : 800;
    const target = canvas.width / canvas.height;
    const ratio = picture.width / picture.height;
    $('zoom').min = Math.min(ratio / target, target / ratio);
    $('zoom').value = 1;
    draw();
    editor.showModal();
  } catch {
    warn('Seda fotot ei saanud avada. Proovi JPEG- või PNG-faili.');
  }
}
$('choose').onclick = () => $('importer').showModal();
$('browse').onclick = () => $('file').click();
$('file').onchange = (e) => {
  importPhoto(e.target.files[0]);
  e.target.value = '';
};
document.addEventListener('paste', (e) => {
  const file = [...e.clipboardData.files].find((f) => f.type.startsWith('image/'));
  if (file) {
    e.preventDefault();
    importPhoto(file);
  }
});
// A drag within the gallery must never open the new-photo workflow.
document.addEventListener('dragstart', (e) => {
  if (e.target.closest('.tile, #framePhoto, dialog img')) e.preventDefault();
});
document.ondragover = (e) => {
  e.preventDefault();
  $('drop').classList.add('over');
};
document.ondragleave = () => $('drop').classList.remove('over');
document.ondrop = (e) => {
  e.preventDefault();
  $('drop').classList.remove('over');
  importPhoto(e.dataTransfer.files[0]);
};
canvas.onpointerdown = (e) => {
  canvas.setPointerCapture(e.pointerId);
  drag = { x: e.clientX, y: e.clientY, dx: x, dy: y };
};
canvas.onpointermove = (e) => {
  if (!drag) return;
  x = drag.dx + ((e.clientX - drag.x) * canvas.width) / canvas.clientWidth;
  y = drag.dy + ((e.clientY - drag.y) * canvas.height) / canvas.clientHeight;
  draw();
};
canvas.onlostpointercapture = () => (drag = null);
$('zoom').oninput = draw;
$('fit').onclick = () => {
  x = y = 0;
  $('zoom').value = $('zoom').min;
  draw();
};
$('cancel').onclick = () => editor.close();
editor.onclose = () => {
  picture?.close();
  picture = null;
};
$('send').onclick = () =>
  canvas.toBlob(
    (blob) => {
      if (blob) {
        editor.close();
        post('/api/upload', blob);
      }
    },
    'image/jpeg',
    0.91,
  );
$('current').onerror = () => {
  if ($('current').hasAttribute('src')) $('current').removeAttribute('src');
};
