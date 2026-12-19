const selected = new Set();
const galleryBatch = 12;
let candidate = null,
  inTrash = false,
  favoritesOnly = false,
  replacing = false,
  trashRows = new Map();
let managing = false,
  previewId,
  ids = [],
  removing = [],
  galleryMatches = [],
  visibleCount = galleryBatch;
let details = new Map(),
  reading = 0,
  editing = false;

async function readPages(path, total, ticket) {
  const rows = new Map();
  let before = 0;
  while (rows.size < total) {
    const r = await fetch('/api/' + path + '?id=' + before, {
      cache: 'no-store',
      signal: AbortSignal.timeout(14000),
    });
    if (!r.ok) throw Error();
    const page = await r.json();
    if (ticket !== reading) return null;
    for (const row of page) rows.set(row.id, row);
    if (page.length < 12) break;
    if (before && before <= page.at(-1).id) throw Error();
    before = page.at(-1).id;
  }
  return rows;
}
const loadError = 'Fotoandmeid ei saanud laadida. Proovin uuesti.';
async function loadCatalog(status) {
  const ticket = ++reading;
  try {
    const active = await readPages('catalog', status.count, ticket);
    if (!active || ticket !== reading) return;
    details = active;
    ids = [...active.keys()];
    if (candidate && !active.has(candidate)) candidate = null;
    if (inTrash) {
      const removed = await readPages('trash', status.trashCount || 0, ticket);
      if (!removed || ticket !== reading) return;
      trashRows = removed;
    }
    if (warning === loadError) warn('');
    drawGallery();
    if ($('preview').open && !editing) {
      fillDetails(previewId, true);
      if (previewId !== 'room') updateOriginalInfo();
      locks();
    }
  } catch {
    if (ticket !== reading) return;
    key = '';
    if (!ids.length) ids = status.photos;
    drawGallery();
    warn(loadError);
  }
}
function matchingIds() {
  const terms = $('search').value.toLocaleLowerCase('et').trim().split(/\s+/).filter(Boolean);
  const current = latest?.id;
  const order = inTrash ? [...trashRows.keys()] : ids.slice();
  if (!inTrash && !latest.climate && order.includes(current)) {
    order.splice(order.indexOf(current), 1);
    order.unshift(current);
  }
  return order.filter((id) => {
    const row = (inTrash ? trashRows : details).get(id);
    if (favoritesOnly && !row?.favorite) return false;
    const text = [row?.title, row?.tags, 'Foto ' + id].join(' ').toLocaleLowerCase('et');
    return terms.every((t) => text.includes(t));
  });
}
function stageId() {
  return candidate || (latest?.climate ? 'room' : latest?.id);
}
// The same fixed long-axis crop as the six-colour renderer.
// Keep JPEG downloads and gallery thumbnails on the unmodified source.
const framePreviews = new Map();
const previewTargets = new WeakMap();
function autoStart(box) {
  return box.start + Math.floor((box.span - 288) / 2);
}
function drawSlice(ctx, image, wide, start) {
  const scale = (wide ? image.naturalHeight : image.naturalWidth) / 800;
  ctx.drawImage(
    image,
    wide ? 0 : start * scale,
    wide ? start * scale : 0,
    wide ? image.naturalWidth : 288 * scale,
    wide ? 288 * scale : image.naturalHeight,
    0,
    0,
    ctx.canvas.width,
    ctx.canvas.height,
  );
}

// Only compare screen-sized copies with loaded gallery photos. No extra
// downloads, and a visual match is a suggestion, never a change to the files.
function findOriginal(image, id = Infinity) {
  const width = image.naturalWidth || image.width,
    height = image.naturalHeight || image.height;
  const wide = width > height;
  if (width !== (wide ? 800 : 480) || height !== (wide ? 480 : 800)) return;
  const sample = document.createElement('canvas');
  sample.width = wide ? 40 : 24;
  sample.height = wide ? 24 : 40;
  const ctx = sample.getContext('2d', { willReadFrequently: true });
  ctx.imageSmoothingQuality = 'high';
  const pixels = () => ctx.getImageData(0, 0, sample.width, sample.height).data;
  ctx.drawImage(image, 0, 0, sample.width, sample.height);
  const target = pixels();
  // Ignore featureless images. Their colour alone is not a useful match.
  let contrast = 0;
  for (let i = 4; i < target.length; i++) contrast += Math.abs(target[i] - target[i % 4]);
  if (contrast < 8 * sample.width * sample.height * 3) return;
  let best,
    error = 5;
  for (const tile of document.querySelectorAll('#gallery .tile')) {
    const other = Number(tile.dataset.id);
    const box = details.get(other)?.crop;
    const source = tile.querySelector('img');
    if (other >= id || !box || box.wide === wide || !source.complete || !source.naturalWidth) continue;
    const sourceWide = source.naturalWidth > source.naturalHeight;
    if (sourceWide !== box.wide) continue;
    drawSlice(ctx, source, wide, box.manual ?? autoStart(box));
    const data = pixels();
    let difference = 0;
    for (let i = 0; i < data.length; i++) difference += Math.abs(data[i] - target[i]);
    const mean = difference / (sample.width * sample.height * 3);
    if (mean < error) {
      best = other;
      error = mean;
    }
  }
  return best;
}
function framedPhoto(target, id, wide) {
  const box = details.get(id)?.crop;
  const source = id ? imgUrl(id) : '';
  const crop =
    box &&
    box.wide !== wide &&
    box.span >= 288 &&
    box.span <= 800 &&
    box.start >= 0 &&
    box.start + box.span <= 800;
  const start = crop ? (box.manual ?? autoStart(box)) : 0;
  const token = crop ? [id, wide, start].join('/') : source;
  if (previewTargets.get(target) === token && (target.tagName !== 'IMG' || target.hasAttribute('src')))
    return;
  previewTargets.set(target, token);
  const show = (url) => {
    if (previewTargets.get(target) !== token) return;
    if (target.tagName === 'IMG') target.src = url;
    else target.style.setProperty('--miniature', url ? 'url("' + url + '")' : 'none');
  };
  if (!crop) return show(source);
  if (!framePreviews.has(token)) {
    if (framePreviews.size >= 4) framePreviews.delete(framePreviews.keys().next().value);
    const image = new Image();
    image.src = source;
    framePreviews.set(
      token,
      image
        .decode()
        .then(() => {
          const canvas = document.createElement('canvas');
          canvas.width = wide ? 800 : 480;
          canvas.height = wide ? 480 : 800;
          const ctx = canvas.getContext('2d');
          drawSlice(ctx, image, wide, start);
          return canvas.toDataURL('image/jpeg', 0.94);
        })
        .catch(() => {
          framePreviews.delete(token);
          return source;
        }),
    );
  }
  framePreviews.get(token).then((url) => {
    show(url);
    if (url === source && previewTargets.get(target) === token) previewTargets.delete(target);
  });
}

function renderStage() {
  if (!latest) return;
  const id = stageId(),
    room = id === 'room',
    img = $('current');
  $('state').textContent = candidate
    ? 'Eelvaade'
    : latest.live
      ? 'Häälvestlus'
      : room
        ? 'Sisekliima'
        : 'Praegu raamil';
  $('displayTitle').textContent = room
    ? 'Sisekliima'
    : id
      ? details.get(id)?.title || 'Foto ' + id
      : 'Vali või lisa foto';
  const testing = !candidate && latest.ditherTest;
  $('testActions').hidden = !testing;
  $('classicKey').hidden = !!latest.hybridTest;
  $('hybridKey').hidden = !latest.hybridTest;
  if (testing) $('state').textContent = 'Raamil on töötluste võrdlus';
  $('frameActions').hidden = !!candidate || !!testing;
  $('pickActions').hidden = $('delayHint').hidden = !candidate;
  $('details').hidden = $('light').hidden = room;
  $('roomFocus').hidden = !room || !usesRoomFocus(latest.id);
  img.style.visibility = id ? 'visible' : 'hidden';
  if (!id || room) previewTargets.delete(img);
  if (!id) img.removeAttribute('src');
  else if (room) {
    if (!img.getAttribute('src')?.startsWith('/room.bmp')) img.src = '/room.bmp?t=' + Date.now();
  } else framedPhoto(img, id, latest.wide);
  if ($('info').open) showFrameChoices();
  img.style.filter = room || !latest.processing || !toneKeys.some((k) => latest[k]) ? 'none' : 'url(#tone)';
  img.style.transform = latest.flip ? 'rotate(180deg)' : '';
}
function openComposer() {
  $('collection').hidden = true;
  $('composer').hidden = false;
  promptBox.focus();
}
$('compose').onclick = openComposer;
$('backGallery').onclick = () => {
  $('composer').hidden = true;
  $('collection').hidden = false;
};
function fillDetails(id, refreshing = false) {
  editing = false;
  $('photoDetails').hidden = id === 'room';
  $('preview').querySelector('h2').textContent = id === 'room' ? 'Sisekliima' : 'Foto andmed';
  const row = details.get(id);
  $('title').value = row?.title || '';
  $('tags').value = row?.tags || '';
  $('source').textContent = row?.ai ? 'OpenAI' : '';
  if (!refreshing) $('editStatus').textContent = '';
  $('describe').hidden = !!(row?.title || row?.tags);
}
function lockDetails(lock) {
  const have = details.has(previewId);
  const source = $('previewPhoto');
  const box = details.get(previewId)?.crop;
  const sourceWide = source.naturalWidth > source.naturalHeight;
  $('focusEdit').hidden = !box || !source.complete || !source.naturalWidth || box.wide !== sourceWide;
  $('openOriginal').disabled = lock || editing;
  $('focusEdit').disabled = lock || editing;
  if ($('focusDialog').open) lockFocus(lock || !details.has(focusId));
  $('editSave').disabled = lock || !have || !editing;
  $('hint').disabled = !$('title').value.trim() && !$('tags').value.trim();
  $('describe').disabled = lock || !have || editing || !latest?.aiReady;
}
for (const field of ['title', 'tags'])
  $(field).oninput = () => {
    editing = true;
    $('editStatus').textContent = '';
    locks();
  };
$('editSave').onclick = async () => {
  const id = previewId;
  const row = { title: $('title').value.trim(), tags: $('tags').value.trim() };
  const previous = details.get(id);
  if (!previous || locked()) return;
  if (new TextEncoder().encode(row.title).length > 160 || new TextEncoder().encode(row.tags).length > 384) {
    $('editStatus').textContent = 'Lühenda pealkirja või märksõnu.';
    return;
  }
  await submit(async () => {
    await request('/api/details?id=' + id, JSON.stringify(row));
    details.set(id, { ...previous, ...row, id, ai: false });
    if (previewId === id && row.title === $('title').value.trim() && row.tags === $('tags').value.trim()) {
      fillDetails(id);
      $('editStatus').textContent = 'Salvestatud';
    }
    drawGallery();
  });
  if (warning && previewId === id) $('editStatus').textContent = warning;
};
$('hint').onclick = () => {
  const parts = [$('title').value.trim(), $('tags').value.trim()].filter(Boolean);
  if (!parts.length) return;
  const text = parts.join(' · ');
  if (promptBox.value.trim().length + text.length + 1 > 800) {
    $('editStatus').textContent = 'Pildisoov ei mahu tekstiväljale. Lühenda seda enne vihje lisamist.';
    return;
  }
  promptBox.value = [promptBox.value.trim(), text].filter(Boolean).join('\n');
  $('preview').close();
  count();
  openComposer();
  promptBox.scrollIntoView({ block: 'center' });
};
$('describe').onclick = () => {
  if (!details.has(previewId) || locked()) return;
  $('preview').close();
  post('/api/describe?id=' + previewId);
};
// A frame preview may already be cropped. Inspect and edit the stored JPEG.
function updateOriginalInfo() {
  const img = $('previewPhoto');
  if (previewId === 'room' || !img.naturalWidth || !img.complete) return;
  const wide = img.naturalWidth > img.naturalHeight;
  $('originalSize').textContent =
    (wide ? 'Rõhtfoto' : 'Püstfoto') + ' · ' + img.naturalWidth + ' × ' + img.naturalHeight;
  $('focusEdit').textContent = wide ? 'Muuda püstvaate fookust' : 'Muuda rõhtvaate fookust';
  const original = findOriginal(img, previewId);
  $('openOriginal').hidden = !original;
  $('openOriginal').onclick = () => {
    if (!details.has(original) || editing || locked()) return;
    $('preview').close();
    preview(original);
  };
  locks();
}
$('previewPhoto').onload = updateOriginalInfo;
function preview(id) {
  fillDetails(id);
  previewId = id;
  const room = id === 'room';
  const url = room ? $('current').src : imgUrl(id);
  const img = $('previewPhoto');
  $('originalSize').textContent = '';
  $('openOriginal').hidden = true;
  img.src = url;
  img.style.transform = room && latest.flip ? 'rotate(180deg)' : '';
  updateOriginalInfo();
  $('save').href = url;
  $('save').download = room ? 'Sisekliima.bmp' : 'PhotoPainter-' + id + '.jpg';
  locks();
  $('preview').showModal();
}
function pick(id) {
  if (stageId() === id) return preview(id);
  candidate = !latest.climate && latest.id === id ? null : id;
  renderStage();
  for (const button of document.querySelectorAll('.tile'))
    button.setAttribute('aria-pressed', Number(button.dataset.id) === stageId());
  locks();
  const left = document.querySelector('.left');
  if (left.getBoundingClientRect().top < 0) left.scrollIntoView({ block: 'start' });
}
function cell(id) {
  const row = (inTrash ? trashRows : details).get(id);
  const title = row?.title || 'Foto ' + id;
  const wrap = document.createElement('div'),
    cover = document.createElement('span'),
    im = new Image(),
    caption = document.createElement('span'),
    b = document.createElement(inTrash ? 'div' : 'button');
  wrap.className = 'cell';
  b.className = 'tile';
  b.title = title;
  b.dataset.id = id;
  cover.className = 'cover';
  im.loading = 'lazy';
  im.draggable = false;
  im.alt = '';
  im.src = imgUrl(id);
  cover.append(im);
  caption.className = 'caption';
  caption.textContent = title;
  b.append(cover, caption);
  wrap.append(b);
  if (inTrash) {
    const restore = document.createElement('button'),
      expiry = document.createElement('small');
    restore.className = 'restore';
    restore.textContent = 'Taasta';
    restore.setAttribute('aria-label', 'Taasta ' + title);
    restore.onclick = () => post('/api/restore?id=' + id);
    expiry.textContent = 'Kuni ' + new Date(row.expires * 1000).toLocaleDateString('et-EE');
    wrap.append(expiry, restore);
    return wrap;
  }
  b.disabled = managing && protect(id);
  b.setAttribute('aria-pressed', managing ? selected.has(id) : id === stageId());
  if (!latest.climate && id === latest.id)
    cover.insertAdjacentHTML('beforeend', '<span class="badge"><svg><use href="#check"/></svg>Raamil</span>');
  if (managing) cover.insertAdjacentHTML('beforeend', tick);
  else {
    const fav = document.createElement('button');
    fav.className = 'favorite';
    fav.innerHTML = '<svg><use href="#heart"/></svg>';
    fav.setAttribute('aria-pressed', !!row?.favorite);
    fav.setAttribute('aria-label', (row?.favorite ? 'Eemalda lemmikutest ' : 'Lisa lemmikutesse ') + title);
    fav.onclick = () => post('/api/' + (row?.favorite ? 'unfavorite' : 'favorite') + '?id=' + id);
    wrap.append(fav);
  }
  b.onclick = () => {
    if (!managing) return pick(id);
    if (protect(id)) return;
    if (selected.has(id)) selected.delete(id);
    else selected.add(id);
    b.setAttribute('aria-pressed', selected.has(id));
    locks();
  };
  return wrap;
}
// Search the whole catalogue, but only create photo elements near the viewport.
// Observing the new last cell also fills tall screens and ignores stale callbacks
// after switching lists. Never replace the earlier cells when appending.
const galleryObserver = 'IntersectionObserver' in window
  ? new IntersectionObserver((entries) => {
      const last = $('gallery').lastElementChild;
      if (!entries.some((entry) => entry.isIntersecting && entry.target === last)) return;
      visibleCount += galleryBatch;
      appendPhotos();
      locks();
    }, { rootMargin: '0px 0px 160px' })
  : null;
function appendPhotos() {
  const grid = $('gallery');
  galleryObserver?.disconnect();
  const end = galleryObserver ? visibleCount : galleryMatches.length;
  const batch = galleryMatches.slice(grid.childElementCount, end);
  for (const id of batch) grid.append(cell(id));
  if (grid.childElementCount < galleryMatches.length) galleryObserver.observe(grid.lastElementChild);
}
function drawGallery() {
  if (!latest) return;
  renderStage();
  galleryMatches = matchingIds();
  const total = inTrash ? latest.trashCount || 0 : latest.count;
  $('heading').textContent = inTrash ? 'Prügikast' : 'Galerii';
  $('count').textContent = total + (total === 1 ? ' foto' : ' fotot');
  $('results').textContent =
    $('search').value || favoritesOnly
      ? galleryMatches.length + (galleryMatches.length === 1 ? ' vaste' : ' vastet')
      : '';
  $('empty').hidden = !!galleryMatches.length;
  $('empty').textContent = total
    ? 'Ühtegi vastet ei leitud.'
    : inTrash
      ? 'Prügikast on tühi.'
      : 'Lisa esimene foto või loo see pildisoovist.';
  $('gallery').replaceChildren();
  appendPhotos();
  $('manage').setAttribute('aria-pressed', managing);
  $('manage').querySelector('span').textContent = managing ? 'Valmis' : 'Halda';
  $('trash').querySelector('span').textContent =
    'Prügikast' + (latest.trashCount ? ' (' + latest.trashCount + ')' : '');
  $('remove').hidden = $('selection').hidden = !managing;
  $('choose').hidden = $('compose').hidden = $('trash').hidden = managing || inTrash;
  $('manage').hidden = $('favorites').hidden = inTrash;
  $('favorites').setAttribute('aria-pressed', favoritesOnly);
  $('returnGallery').hidden = $('retention').hidden = !inTrash;
  $('search').placeholder = inTrash ? 'Otsi prügikastist' : 'Otsi galeriist';
  $('search').setAttribute('aria-label', $('search').placeholder);
  locks();
}
$('expand').onclick = $('details').onclick = $('framePhoto').onclick = () => preview(stageId());
$('sendPick').onclick = () => {
  if (candidate) post('/api/show?id=' + candidate);
};
$('cancelPick').onclick = () => {
  candidate = null;
  drawGallery();
};
$('show').onclick = () => {
  $('preview').close();
  if (typeof previewId === 'number') post('/api/show?id=' + previewId);
};
function resetFilter() {
  visibleCount = galleryBatch;
  selected.clear();
  drawGallery();
}
$('manage').onclick = () => {
  managing = !managing;
  candidate = null;
  selected.clear();
  drawGallery();
};
$('trash').onclick = $('returnGallery').onclick = () => {
  if (!latest) return;
  inTrash = !inTrash;
  favoritesOnly = managing = false;
  candidate = null;
  trashRows.clear();
  $('search').value = '';
  resetFilter();
  if (inTrash && latest.trashCount) $('empty').textContent = 'Laadin fotosid…';
  loadCatalog(latest);
};
$('favorites').onclick = () => {
  favoritesOnly = !favoritesOnly;
  resetFilter();
};
$('search').oninput = resetFilter;
function confirmDelete(list, current = false) {
  replacing = current;
  removing = current ? list : list.filter((id) => !protect(id));
  if (!removing.length) return;
  const name = details.get(removing[0])?.title || 'Foto ' + removing[0];
  const target = removing.length === 1 ? 'foto „' + name + '“' : removing.length + ' fotot';
  $('question').textContent =
    (current ? 'Kuvan esmalt raamil eelmise foto ja tõstan siis ' : 'Tõstan ') +
    target +
    ' prügikasti. Taastada saab 30 päeva jooksul.';
  $('confirm').showModal();
}
$('deleteOne').onclick = () => {
  $('preview').close();
  confirmDelete([previewId], previewId === latest.id);
};
$('remove').onclick = () => confirmDelete([...selected]);
$('keep').onclick = () => $('confirm').close();
$('erase').onclick = () => {
  $('confirm').close();
  const list = removing.slice(),
    path = replacing ? '/api/trash-current?id=' : '/api/delete?id=';
  submit(async () => {
    for (const id of list) await request(path + id);
    managing = false;
    selected.clear();
    key = '';
  });
};
