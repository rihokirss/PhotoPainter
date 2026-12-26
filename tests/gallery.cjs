// Run from the repository root. No hardware, API key or paid calls required.
const nacl = require('../web/tweetnacl.min.js');
const { chromium } = require('playwright');
const assert = require('node:assert/strict');
const { execFileSync } = require('node:child_process');
const { gunzipSync } = require('node:zlib');
const html = gunzipSync(execFileSync('python3', ['tools/bundle.py'])).toString();
(async () => {
  const browser = await chromium.launch({ executablePath: process.env.CHROMIUM || undefined });
  try {
    const p = await browser.newPage({ viewport: { width: 1366, height: 935 } });
    const errors = [],
      posts = [];
    p.setDefaultTimeout(5000);
    p.on('pageerror', (e) => {
      errors.push(e.message);
      console.error(e.message);
    });
    const rows = Array.from({ length: 15 }, (_, i) => ({
      id: 15 - i,
      title: i === 14 ? 'Jõuluvana mäel' : 'Merevaade ' + (15 - i),
      tags: i === 14 ? 'märts, lumi' : 'meri, rand',
      ai: true,
    }));
    const trash = [];
    const status = {
      battery: 78,
      charge: 'charging',
      usb: true,
      localName: 'raam',
      mdns: true,
      firmware: 'PhotoPainter-S3/v1.0.0',
      wide: false,
      slideMinutes: 0,
      ssid: 'Testvõrk',
      roomMode: 0,
      trashCount: 0,
      id: 15,
      state: 'Valmis',
      photos: rows.slice(0, 12).map((r) => r.id),
      count: rows.length,
      revision: 0,
      brightness: 0,
      contrast: 0,
      saturation: 5,
      processing: true,
      busy: false,
      keySet: true,
      keyRevision: 0,
      aiReady: true,
      autoDescribe: true,
      timeReady: true,
      mic: { dsp: true, p90: [-41, -38, -23] },
      temperature: 23,
      humidity: 43,
    };
    let challenge, wifiKey;
    const networks = {
      revision: 0,
      saved: ['Testvõrk', 'Suvila'],
      aps: [
        { name: 'Testvõrk', rssi: -68, channel: 1, ap: '11:22', supported: true },
        { name: 'Testvõrk', rssi: -55, channel: 6, ap: '11:33', supported: true },
        { name: 'Uus võrk', rssi: -64, channel: 11, ap: '22:33', supported: true },
        { name: '<b>Võrk</b>', rssi: -78, channel: 1, ap: '11:44', supported: false },
      ],
    };
    const dummyKey = 'sk-' + 'x'.repeat(32);
    const rejectedKey = 'sk-' + 'y'.repeat(32);
    const keyActions = [];
    await p.route('**/*', async (r) => {
      const u = new URL(r.request().url()),
        id = Number(u.searchParams.get('id'));
      const path = u.pathname;
      if (path === '/api/networks') return r.fulfill({ json: networks });
      if (path === '/api/scan') {
        networks.revision++;
        return r.fulfill({ status: 202, body: 'OK' });
      }
      if (path === '/api/wifi' && r.request().method() === 'GET') {
        wifiKey = nacl.box.keyPair();
        return r.fulfill({ body: Buffer.from(wifiKey.publicKey), contentType: 'application/octet-stream' });
      }
      if (path === '/api/openai-key') {
        assert.equal(u.search, '');
        if (r.request().method() === 'GET') {
          challenge = nacl.box.keyPair();
          return r.fulfill({
            contentType: 'application/octet-stream',
            body: Buffer.from(challenge.publicKey),
          });
        }
        const body = r.request().postDataBuffer();
        assert.equal(r.request().headers()['x-painter'], '1');
        assert(!body.includes(dummyKey) && !body.includes(rejectedKey));
        const op = Buffer.from(
          nacl.box.open(body.subarray(56), body.subarray(32, 56), body.subarray(0, 32), challenge.secretKey),
        ).toString();
        challenge = null;
        assert([dummyKey, rejectedKey, 'check', 'remove'].includes(op));
        keyActions.push(op);
        status.keyError = op === rejectedKey;
        status.keyResult = status.keyError ? 'Vigane võti' : 'Valmis';
        if (op === 'remove' || op === dummyKey) status.keySet = status.aiReady = op === dummyKey;
        status.keyRevision++;
        return r.fulfill({ status: 202, body: 'OK' });
      }
      if (r.request().method() === 'POST') {
        if (path === '/api/lights' || path === '/api/test-lights') {
          posts.push(path);
          if (path === '/api/lights') status.quietLights = id === 1;
          return r.fulfill({ status: 202, body: 'OK' });
        }
        if (path === '/api/local-name') {
          status.localName = r.request().postData();
          return r.fulfill({ status: 202, body: 'OK' });
        }
        if (path === '/api/check-release') {
          status.updateResult = 'Uusim versioon on kasutusel';
          return r.fulfill({ status: 202, body: 'OK' });
        }
        posts.push(path);
        if (path === '/api/brightness') {
          status.brightness = id - 20;
          status.saturation = Number(u.searchParams.get('sat'));
          status.contrast = Number(u.searchParams.get('contrast'));
          assert(['0', '1'].includes(u.searchParams.get('on')));
          status.processing = u.searchParams.get('on') === '1';
          return r.fulfill({ status: 202, body: 'OK' });
        }
        if (path === '/api/dither' || path === '/api/hybrid' || path === '/api/show') {
          assert.equal(id, status.id);
          status.ditherTest = path !== '/api/show';
          status.hybridTest = path === '/api/hybrid';
          return r.fulfill({ status: 202, body: 'OK' });
        }
        if (path === '/api/forget') {
          assert.equal(r.request().postData(), 'Suvila');
          networks.saved = networks.saved.filter((name) => name !== 'Suvila');
          return r.fulfill({ status: 202, body: 'OK' });
        }
        if (path === '/api/rejoin') {
          assert.equal(r.request().postData(), 'Testvõrk');
          status.ssid = 'Testvõrk';
          return r.fulfill({ status: 202, body: 'OK' });
        }
        if (path === '/api/wifi') {
          assert.equal(u.search, '');
          const body = r.request().postDataBuffer();
          assert(!body.includes('Test 123!'));
          assert.equal(
            Buffer.from(
              nacl.box.open(
                body.subarray(56),
                body.subarray(32, 56),
                body.subarray(0, 32),
                wifiKey.secretKey,
              ),
            ).toString(),
            'Uus võrk\nTest 123!',
          );
          status.ssid = 'Uus võrk';
          return r.fulfill({ status: 202, body: 'OK' });
        }
        if (path === '/api/room-mode') {
          status.roomMode = id;
          return r.fulfill({ status: 202, body: 'OK' });
        }
        if (path === '/api/orientation' || path === '/api/slides') {
          if (path === '/api/orientation') status.wide = id === 1;
          if (path === '/api/slides') {
            const flags = Number(u.searchParams.get('flags'));
            assert(flags >= 0 && flags <= 7);
            status.slideMinutes = id;
            status.slideFavorites = !!(flags & 1);
            status.dailyPhoto = !!(flags & 2);
            status.quietHours = !!(flags & 4);
            if (status.dailyPhoto) assert(status.slideFavorites && !id);
            status.slidesPaused = status.slideFavorites && !rows.some((r) => r.favorite && r.id !== status.id);
          }
          return r.fulfill({ status: 202, body: 'OK' });
        }
        if (path === '/api/surprise') {
          assert.equal(u.search, '');
          status.id = rows.find((r) => r.id !== status.id).id;
          return r.fulfill({ status: 202, body: 'OK' });
        }
        if (path === '/api/auto') {
          status.autoDescribe = id === 1;
          return r.fulfill({ status: 202, body: 'OK' });
        }
        if (path === '/api/favorite' || path === '/api/unfavorite') {
          rows.find((v) => v.id === id).favorite = path === '/api/favorite';
        } else if (path === '/api/delete' || path === '/api/trash-current') {
          if (path === '/api/trash-current') {
            assert.equal(id, status.id);
            status.id = rows.find((v) => v.id !== id).id;
          } else assert.notEqual(id, status.id);
          trash.push({
            ...rows.splice(
              rows.findIndex((v) => v.id === id),
              1,
            )[0],
            expires: 2000000000,
          });
        } else if (path === '/api/restore') {
          rows.push(
            ...trash.splice(
              trash.findIndex((v) => v.id === id),
              1,
            ),
          );
          rows.sort((a, b) => b.id - a.id);
        } else if (path === '/api/focus') {
          const box = rows.find((v) => v.id === id).crop;
          const start = u.searchParams.get('start');
          if (start === 'auto') delete box.manual;
          else box.manual = Number(start);
          if (status.climate && status.id === id && status.wide === box.wide) status.roomRevision++;
        } else if (path === '/api/details') {
          const row = rows.find((v) => v.id === id);
          Object.assign(row, JSON.parse(r.request().postData()), { ai: false });
        } else return r.abort();
        status.count = rows.length;
        status.trashCount = trash.length;
        status.revision++;
        return r.fulfill({ body: 'OK' });
      }
      if (path === '/') return r.fulfill({ contentType: 'text/html', body: html });
      if (path === '/api/status') return r.fulfill({ json: status });
      if (path === '/api/trash')
        return r.fulfill({ json: trash.filter((v) => !id || v.id < id).slice(0, 12) });
      if (path === '/api/catalog')
        return r.fulfill({ json: rows.filter((v) => !id || v.id < id).slice(0, 12) });
      if (path === '/api/photo' && id === 16)
        return r.fulfill({
          contentType: 'image/svg+xml',
          body: '<svg xmlns="http://www.w3.org/2000/svg" width="800" height="480"><rect width="800" height="480" fill="#728790"/><rect x="200" width="400" height="480" fill="#37508f"/></svg>',
        });
      if (path === '/room.bmp' || path === '/api/photo' || path === '/styles.webp')
        return r.fulfill({
          contentType: 'image/svg+xml',
          body: '<svg xmlns="http://www.w3.org/2000/svg" width="480" height="800"><rect width="480" height="800" fill="#f33"/><rect y="283" width="480" height="288" fill="#728790"/><rect x="120" y="283" width="240" height="288" fill="#37508f"/></svg>',
        });
      return r.abort();
    });
    // Load multiple batches without replacing existing tiles or losing selections.
    const extra = Array.from({ length: 24 }, (_, i) => ({ id: 39 - i, title: 'Rand ' + (39 - i) }));
    rows.unshift(...extra);
    status.count = rows.length;
    status.photos = rows.slice(0, 12).map((r) => r.id);
    for (const width of [1366, 320]) {
      await p.setViewportSize({ width, height: 640 });
      await p.goto('http://frame.local/');
      await p.waitForSelector('.tile');
      assert.equal(await p.locator('.tile').count(), 12);
      assert.equal(await p.locator('#more').count(), 0);
      await p.fill('#search', 'MÄEL LUMI');
      assert.equal(await p.locator('.tile').getAttribute('data-id'), '1');
      await p.fill('#search', '');
      await p.click('#manage');
      assert(await p.locator('.tile').first().isDisabled());
      await p.locator('.tile').nth(1).click();
      const first = await p.locator('.tile').nth(1).elementHandle();
      for (const count of [24, 36, 39]) {
        await p.evaluate(() => window.scrollTo(0, document.documentElement.scrollHeight));
        await p.waitForFunction((n) => $('gallery').childElementCount === n, count);
        assert(await first.evaluate((b) => b.isConnected && b.getAttribute('aria-pressed') === 'true'));
      }
      await p.locator('.tile').last().click();
      assert.equal(await p.innerText('#remove'), 'Kustuta (2)');
      for (const id of ['manage', 'remove']) {
        assert(await p.locator('#' + id).evaluate((b) => {
          const r = b.getBoundingClientRect();
          return r.top >= 0 && r.bottom <= 80 && b.contains(document.elementFromPoint(r.x + 5, r.y + 5));
        }));
      }
      assert.equal(await p.evaluate(() => new Set([...document.querySelectorAll('.tile')].map(b => b.dataset.id)).size), 39);
      await p.click('#remove');
      assert.match(await p.innerText('#question'), /2 fotot/);
      await p.click('#keep');
      await p.click('#manage');
      assert.deepEqual(posts, []);
      await p.evaluate(() => window.scrollTo(0, 0));
    }
    rows.splice(0, extra.length);
    status.count = rows.length;
    status.photos = rows.slice(0, 12).map((r) => r.id);
    await p.setViewportSize({ width: 1366, height: 935 });
    await p.goto('http://frame.local/');
    await p.waitForSelector('.tile');
    await p.fill('#search', 'MÄEL LUMI');
    assert.equal(await p.locator('.tile').count(), 1);
    await p.click('.tile');
    assert.equal(await p.locator('#displayTitle').innerText(), 'Jõuluvana mäel');
    assert(await p.locator('#sendPick').isVisible());
    assert.deepEqual(posts, []);
    await p.click('#framePhoto');
    assert.equal(await p.inputValue('#title'), 'Jõuluvana mäel');
    await p.fill('#title', '<b>Talv</b>');
    await p.fill('#tags', 'lumi, jää');
    await p.click('#editSave');
    await p.waitForFunction(
      () =>
        document.getElementById('editStatus').textContent === 'Salvestatud' &&
        !document.getElementById('settings').disabled &&
        !pending,
    );
    assert.equal(await p.locator('#source').textContent(), '');
    await p.click('#hint');
    assert((await p.inputValue('#prompt')).includes('lumi, jää'));
    await p.click('#backGallery');
    await p.fill('#search', 'jää');
    assert.equal(await p.locator('.caption').innerText(), '<b>Talv</b>');
    assert.equal(await p.locator('.caption b').count(), 0);
    await p.fill('#search', '');
    await p.click('#manage');
    assert(await p.locator('.tile').first().isDisabled());
    await p.locator('.tile').nth(1).click();
    await p.click('#remove');
    await p.click('#keep');
    await p.click('#manage');
    for (const width of [1366, 390, 320]) {
      await p.setViewportSize({ width, height: 800 });
      await p.click('#light');
      await p.click('#vivid');
      assert.equal(await p.inputValue('#brightness'), '0');
      assert.equal(await p.inputValue('#saturation'), '32');
      await p.keyboard.press('Escape');
      await p.locator('.tile').first().click();
      assert(await p.locator('#preview').evaluate((d) => d.scrollWidth <= d.clientWidth));
      await p.click('#deleteOne');
      assert.match(await p.locator('#question').innerText(), /eelmise foto/);
      await p.click('#keep');
      assert(await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth));
    }
    await p.click('#settings');
    await p.click('[aria-controls=devicePrefs]');
    assert.equal(await p.locator('#micMode').innerText(), 'Kajasummutus ja müravähendus');
    assert.equal(await p.locator('#micLevels').innerText(), '-41 / -38 dBFS');
    assert.equal(await p.locator('#micOutput').innerText(), '-23 dBFS');
    assert(await p.locator('#autoDescribe').isChecked());
    await p.uncheck('#autoDescribe');
    await p.waitForFunction(() => !pending && !latest.autoDescribe);
    assert(await p.locator('#uploadCost').isHidden());
    await p.check('#autoDescribe');
    await p.waitForFunction(() => !pending && latest.autoDescribe);
    assert.equal(await p.locator('#uploadCost').getAttribute('hidden'), null);
    await p.keyboard.press('Escape');
    await p.locator('.tile').first().click();
    await p.fill('#title', 'Pooleli olev muudatus');
    status.revision++;
    await p.evaluate(() => refresh());
    await p.waitForFunction(() => latest.revision === 2);
    assert.equal(await p.inputValue('#title'), 'Pooleli olev muudatus');
    assert.deepEqual(posts, ['/api/details', '/api/auto', '/api/auto']);
    await p.keyboard.press('Escape');
    await p.locator('.favorite').nth(1).click();
    await p.waitForSelector('.favorite[aria-pressed=true]');
    await p.click('#favorites');
    assert.equal(await p.locator('.tile').count(), 1);
    await p.click('#manage');
    await p.click('.tile');
    await p.click('#remove');
    await p.click('#erase');
    await p.waitForFunction(() => !pending && latest.trashCount === 1 && !managing);
    await p.click('#trash');
    await p.waitForSelector('.restore');
    assert.equal(await p.locator('.caption').innerText(), 'Merevaade 14');
    await p.click('.restore');
    await p.waitForFunction(() => !pending && latest.trashCount === 0 && trashRows.size === 0);
    await p.click('#returnGallery');
    await p.waitForSelector('.favorite[aria-pressed=true]');
    await p.locator('.favorite[aria-pressed=true]').click();
    await p.waitForFunction(() => !pending && details.get(14)?.favorite === false);
    await p.click('#details');
    await p.click('#deleteOne');
    await p.click('#erase');
    await p.waitForFunction(() => !pending && latest.id === 14 && !details.has(15));
    assert.deepEqual(posts.slice(3), [
      '/api/favorite',
      '/api/delete',
      '/api/restore',
      '/api/unfavorite',
      '/api/trash-current',
    ]);
    await p.click('#frameOptions');
    assert(await p.locator('#trial').isHidden());
    assert(await p.locator('#info').evaluate((d) => d.scrollWidth <= d.clientWidth));
    assert(await p.locator('#slideFavorites').isHidden());
    assert(await p.locator('#quietHours').isHidden());
    const beforeSchedule = posts.length;
    await p.selectOption('#slides', '5');
    await p.waitForFunction(() => !pending && latest.slideMinutes === 5);
    await p.check('#slideFavorites');
    await p.waitForFunction(() => !pending && latest.slideFavorites);
    assert.match(await p.textContent('#slideHint'), /südamega/);
    await p.check('#quietHours');
    await p.waitForFunction(() => !pending && latest.quietHours);
    assert(await p.locator('.prefsBody').evaluate((d) => d.scrollWidth <= d.clientWidth));
    await p.selectOption('#slides', 'daily');
    await p.waitForFunction(() => !pending && latest.dailyPhoto);
    assert(await p.locator('#slideFavorites').isHidden());
    assert(await p.locator('#quietHours').isHidden());
    assert(await p.isChecked('#quietHours'));
    status.slidesPaused = false;
    await p.evaluate(() => refresh());
    assert.match(await p.textContent('#slideHint'), /kell 8/);
    Object.assign(status, { powerSaver: true, usb: false, charge: 'battery', battery: 9 });
    await p.evaluate(() => refresh());
    assert.match(await p.textContent('#slideHint'), /Säästurežiim/);
    assert.match(await p.textContent('#formatLabel'), /Pausil/);
    assert.equal(await p.textContent('#chargeStatus'), 'Säästurežiim · 9%');
    assert(await p.locator('#surprise').isEnabled());
    Object.assign(status, { powerSaver: false, usb: true, charge: 'charging' });
    await p.evaluate(() => refresh());
    assert.match(await p.textContent('#slideHint'), /kell 8/);
    assert.equal(await p.inputValue('#slides'), 'daily');
    assert.equal(status.id, 14);
    assert.deepEqual(posts.slice(beforeSchedule), Array(4).fill('/api/slides'));
    if (process.env.PP_SLIDES) {
      for (const width of [320, 390, 1080]) {
        await p.setViewportSize({ width, height: 800 });
        await p.click('[aria-controls=screenPrefs]');
        await p.locator('#info').screenshot({ path: '.pio/slides-' + width + '.png' });
      }
    }
    await p.selectOption('#slides', '15');
    await p.waitForFunction(() => !pending && latest.slideMinutes === 15);
    assert(!status.dailyPhoto && !status.slideFavorites && status.quietHours);
    const currentRow = rows.find((row) => row.id === status.id);
    currentRow.crop = { start: 106, span: 642, wide: false, ai: true };
    status.revision++;
    await p.evaluate(() => refresh());
    await p.waitForFunction(() =>
      document
        .querySelector('#landscape i')
        .style.getPropertyValue('--miniature')
        .includes('data:image/jpeg'),
    );
    await p.evaluate(async () => {
      const img = new Image();
      const url = document.querySelector('#landscape i').style.getPropertyValue('--miniature');
      img.src = url.slice(5, -2);
      await img.decode();
      const canvas = document.createElement('canvas');
      canvas.width = img.naturalWidth;
      canvas.height = img.naturalHeight;
      if (canvas.width !== 800 || canvas.height !== 480) throw Error('Wrong landscape size');
      const ctx = canvas.getContext('2d');
      ctx.drawImage(img, 0, 0);
      for (const x of [3, 796]) {
        for (const y of [3, 476]) {
          const [r, g, b] = ctx.getImageData(x, y, 1, 1).data;
          if (Math.abs(r - 114) + Math.abs(g - 135) + Math.abs(b - 144) > 24)
            throw Error('Landscape preview has margins or misses the focal area');
        }
      }
    });
    await p.click('#landscape');
    await p.waitForFunction(() => !pending && latest.wide);
    assert.match(await p.locator('#formatHint').innerText(), /Rõhtfoto/);
    await p.waitForFunction(
      () => $('current').src.startsWith('data:image/jpeg') && $('current').naturalWidth === 800,
    );
    const size = await p.locator('#current').boundingBox();
    assert(Math.abs(size.width / size.height - 5 / 3) < 0.02);
    const beforeFocus = posts.length;
    await p.waitForFunction(() => document.querySelector('.tile[data-id="14"] img')?.naturalWidth);
    await p.evaluate(async () => {
      const file = await (await fetch($('current').src)).blob();
      await importPhoto(file);
    });
    assert.equal(await p.innerText('#send'), 'Lisa koopiana');
    await p.click('#useOriginal');
    await p.waitForSelector('#focusEdit');
    assert.equal(await p.evaluate(() => previewId), 14);
    assert.equal(await p.innerText('#focusEdit'), 'Muuda rõhtvaate fookust');
    assert.equal(await p.getAttribute('#previewPhoto', 'src'), '/api/photo?id=14');
    const full = await p.locator('#previewPhoto').boundingBox();
    assert(Math.abs(full.width / full.height - 3 / 5) < 0.02);
    await p.evaluate(async () => {
      const data = new DataTransfer();
      data.items.add(new File(['test'], 'preview.png', { type: 'image/png' }));
      document.dispatchEvent(new DragEvent('drop', { dataTransfer: data, cancelable: true }));
      await importPhoto(await (await fetch($('current').src)).blob());
    });
    assert.equal(await p.locator('#editor').isVisible(), false);
    await p.keyboard.press('Escape');
    assert.equal(posts.length, beforeFocus);
    await p.click('#details');
    await p.click('#focusEdit');
    assert.equal(await p.inputValue('#focusOffset'), '283');
    const original = await p.locator('#focusImage').boundingBox();
    const x = original.x + original.width / 2;
    const y = original.y + original.height * 0.27;
    await p.mouse.click(x, y);
    assert(Math.abs(Number(await p.inputValue('#focusOffset')) - 72) <= 1);
    await p.mouse.move(x, y + 15);
    await p.mouse.down();
    await p.mouse.move(x, y + 15 + original.height * 0.1, { steps: 5 });
    await p.mouse.up();
    assert(Math.abs(Number(await p.inputValue('#focusOffset')) - 152) <= 2);
    await p.click('#focusCancel');
    assert.equal(posts.at(-1), '/api/orientation');
    await p.click('#focusEdit');
    assert.equal(await p.inputValue('#focusOffset'), '283');
    await p.mouse.click(x, y);
    if (process.env.PP_SCREENSHOTS) await p.locator('#focusDialog').screenshot({ path: '/tmp/pp-focus.png' });
    await p.click('#focusSave');
    await p.waitForFunction(() => !pending && details.get(latest.id).crop.manual != null);
    assert.equal(posts.at(-1), '/api/focus');
    assert(Math.abs(currentRow.crop.manual - 72) <= 1);
    await p.click('#details');
    await p.click('#focusEdit');
    await p.click('#focusAuto');
    assert.equal(await p.inputValue('#focusOffset'), '283');
    await p.click('#focusSave');
    await p.waitForFunction(() => !pending && details.get(latest.id).crop.manual == null);
    await p.evaluate(async () => {
      const c = document.createElement('canvas');
      const file = await new Promise((r) => c.toBlob(r));
      await importPhoto(file);
    });
    assert.deepEqual(await p.locator('#canvas').evaluate((c) => [c.width, c.height]), [800, 480]);
    await p.click('#cancel');
    await p.click('#frameOptions');
    await p.click('#portrait');
    await p.waitForFunction(() => !pending && !latest.wide);
    assert.deepEqual(posts.slice(-5), [
      '/api/slides',
      '/api/orientation',
      '/api/focus',
      '/api/focus',
      '/api/orientation',
    ]);
    rows.unshift({
      id: 16,
      title: 'Rõhtne koopia',
      tags: '',
      crop: { start: 210, span: 288, wide: true, ai: true },
    });
    status.count++;
    status.revision++;
    await p.evaluate(() => refresh());
    await p.waitForFunction(
      () => details.has(16) && document.querySelector('.tile[data-id="14"] img')?.naturalWidth,
    );
    const beforeCopy = posts.length;
    await p.evaluate(() => preview(16));
    await p.waitForSelector('#openOriginal');
    assert.equal(await p.innerText('#focusEdit'), 'Muuda püstvaate fookust');
    await p.click('#focusEdit');
    assert.equal(await p.innerText('#focusTitle'), 'Rõhtfoto püstvaates');
    const sourceBox = await p.locator('#focusImage').boundingBox();
    const cropBox = await p.locator('#focusWindow').boundingBox();
    assert(Math.abs(sourceBox.width / sourceBox.height - 5 / 3) < 0.02);
    assert(Math.abs(cropBox.width / cropBox.height - 3 / 5) < 0.02);
    await p.click('#focusCancel');
    await p.click('#openOriginal');
    await p.waitForFunction(() => previewId === 14 && !$('focusEdit').hidden);
    assert.equal(await p.innerText('#focusEdit'), 'Muuda rõhtvaate fookust');
    assert.equal(posts.length, beforeCopy);
    await p.keyboard.press('Escape');
    rows.shift();
    status.count--;
    status.revision++;
    const previousCount = rows.length;
    await p.click('#light');
    await p.uncheck('#processing');
    assert(await p.locator('#saturation').isDisabled());
    await p.click('#applyLight');
    await p.waitForFunction(() => !pending && latest.processing === false);
    assert.equal(await p.locator('#current').evaluate((img) => img.style.filter), 'none');
    await p.click('#light');
    assert(!(await p.isChecked('#processing')));
    assert.equal(await p.inputValue('#saturation'), '5');
    await p.click('#resetLight');
    assert(await p.isChecked('#processing'));
    assert(await p.locator('#saturation').isEnabled());
    await p.click('#applyLight');
    await p.waitForFunction(() => !pending && latest.processing && latest.saturation === 5);
    assert.equal(status.brightness, 0);
    assert.equal(status.contrast, 0);
    assert.deepEqual(posts.slice(-2), ['/api/brightness', '/api/brightness']);
    await p.click('#light');
    await p.click('#vivid');
    assert(await p.locator('#compareDither').isDisabled());
    assert(await p.locator('#compareHybrid').isDisabled());
    await p.click('#resetLight');
    assert.equal(await p.inputValue('#saturation'), '5');
    assert.equal(await p.inputValue('#brightness'), '0');
    assert.equal(await p.inputValue('#contrast'), '0');
    await p.click('#compareDither');
    await p.waitForFunction(() => !pending && latest.ditherTest);
    assert(await p.locator('#restorePhoto').isVisible());
    await p.click('#restorePhoto');
    await p.waitForFunction(() => !pending && !latest.ditherTest);
    await p.click('#light');
    await p.click('#compareHybrid');
    await p.waitForFunction(() => !pending && latest.hybridTest);
    assert(await p.locator('#classicKey').isHidden());
    assert.match(await p.innerText('#hybridKey'), /C · Hübriid \+5%/);
    await p.click('#restorePhoto');
    await p.waitForFunction(() => !pending && !latest.ditherTest);
    assert.deepEqual(posts.slice(-4), ['/api/dither', '/api/show', '/api/hybrid', '/api/show']);
    assert.equal(rows.length, previousCount);
    await p.click('#settings');
    const beforeSurprise = posts.length;
    const displayed = status.id;
    await p.click('#surprise');
    await p.waitForFunction((id) => !pending && latest.id !== id, displayed);
    assert.deepEqual(posts.slice(beforeSurprise), ['/api/surprise']);
    assert.equal(rows.length, previousCount);
    assert(await p.locator('#info').isHidden());
    status.id = displayed;
    status.timeReady = false;
    await p.evaluate(() => refresh());
    await p.click('#details');
    assert(await p.locator('#deleteOne').isDisabled());
    await p.keyboard.press('Escape');
    status.timeReady = true;
    rows.splice(1);
    status.photos = [status.id];
    status.count = rows.length;
    status.revision++;
    await p.evaluate(() => refresh());
    await p.waitForFunction(() => details.size === 1);
    await p.click('#details');
    assert(await p.locator('#deleteOne').isHidden());
    await p.keyboard.press('Escape');
    status.climate = true;
    status.roomPhoto = true;
    status.roomRevision = 0;
    status.roomAt = '19.12.2026 18:30';
    await p.evaluate(() => refresh());
    assert.equal(await p.locator('#displayTitle').innerText(), 'Sisekliima');
    const beforeStrip = posts.length;
    const firstBmp = await p.getAttribute('#current', 'src');
    await p.click('#roomFocus');
    assert.equal(await p.getAttribute('#focusOriginal', 'src'), '/api/photo?id=14');
    assert.equal(await p.inputValue('#focusOffset'), '283');
    const stripBox = await p.locator('#focusImage').boundingBox();
    const strip = await p.locator('#focusWindow').boundingBox();
    assert(Math.abs(strip.height / stripBox.height - 276 / 800) < 0.002);
    assert(Math.abs((strip.y - stripBox.y) / stripBox.height - 289 / 800) < 0.002);
    await p.focus('#focusOffset');
    await p.keyboard.press('End');
    await p.click('#focusSave');
    await p.waitForFunction(() => !pending && latest.climate && details.get(14)?.crop.manual === 512);
    assert.notEqual(await p.getAttribute('#current', 'src'), firstBmp);
    assert.equal(await p.evaluate(() => latest.roomAt), status.roomAt);
    await p.click('#roomFocus');
    await p.click('#focusAuto');
    await p.click('#focusSave');
    await p.waitForFunction(() => !pending && latest.climate && details.get(14)?.crop.manual == null);
    assert.deepEqual(posts.slice(beforeStrip), ['/api/focus', '/api/focus']);
    status.wide = true;
    await p.evaluate(() => refresh());
    assert(await p.locator('#roomFocus').isHidden());
    status.wide = false;
    await p.evaluate(() => refresh());
    await p.click('.tile');
    assert(await p.locator('#sendPick').isVisible());
    await p.click('#cancelPick');
    assert.equal(await p.locator('#displayTitle').innerText(), 'Sisekliima');
    await p.click('#settings');
    assert.equal(await p.locator('#roomTrial').count(), 0);
    assert(await p.locator('#surprise').isHidden());
    assert.deepEqual(
      await p.locator('#roomMode option').evaluateAll((options) => options.map((o) => o.value)),
      ['0', '1'],
    );
    for (const mode of [1, 0]) {
      await p.selectOption('#roomMode', String(mode));
      await p.waitForFunction((value) => !pending && latest.roomMode === value, mode);
      if (mode === 1) {
        Object.assign(status, { powerSaver: true, battery: 9, usb: false, charge: 'battery' });
        await p.evaluate(() => refresh());
        assert.match(await p.textContent('#roomHint'), /Säästurežiim/);
        assert.equal(await p.inputValue('#roomMode'), '1');
        Object.assign(status, { powerSaver: false, battery: 10 });
        await p.evaluate(() => refresh());
        assert.match(await p.textContent('#roomHint'), /10 minuti/);
      }
    }
    for (const width of [320, 390, 1100]) {
      await p.setViewportSize({ width, height: 800 });
      for (const id of ['screenPrefs', 'devicePrefs', 'helpPrefs', 'wifiPrefs']) {
        await p.click('[aria-controls=' + id + ']');
        if (id === 'wifiPrefs') await p.waitForSelector('.netPick');
        assert(await p.locator('.prefsBody').evaluate((d) => d.scrollWidth <= d.clientWidth));
        if (process.env.PP_SCREENSHOTS)
          await p.locator('#info').screenshot({ path: '/tmp/pp-' + id + width + '.png' });
      }
    }
    await p.click('[aria-controls=devicePrefs]');
    await p.setViewportSize({ width: 320, height: 800 });
    await p.click('#lightGuide summary');
    assert.match(await p.innerText('#greenHint'), /täis akut/);
    assert.match(await p.innerText('#redHint'), /laadimist/);
    assert(!await p.locator('#batteryInfo').evaluate((d) => d.open));
    await p.click('#batteryInfo summary');
    assert.equal(await p.textContent('#lastFull'), 'Andmed puuduvad');
    assert.equal(await p.textContent('#batteryVoltage'), '—');
    assert.equal(await p.textContent('#chargeLimit'), '—');
    Object.assign(status, { batteryMv: 4187, chargePhase: 3, terminationEnabled: true,
      terminationMa: 125, lastFull: 1750000000 });
    for (const [charge, usb, battery, badge, detail, nearFull = false] of [
      ['charging', true, 99, 'Laeb 99%', 'Aku laeb · 99%'],
      ['charging', true, 99, '99%', '99% · Praktiliselt täis', true],
      ['charging', true, 100, '100%', '100% · Praktiliselt täis', true],
      ['full', true, 100, 'Täis', 'Aku täis · 100%'],
      ['idle', true, 96, '96%', 'USB · aku ei lae · 96%'],
      ['noBattery', true, -1, 'USB', 'USB · akut ei tuvastatud'],
      ['unknown', true, -1, 'USB', 'USB · laadimisolek teadmata'],
      ['unknown', false, -1, '—', 'Toide teadmata'],
      ['battery', false, 15, '15%', 'Aku hakkab tühjaks saama · 15%'],
      ['battery', false, 16, '16%', 'Akutoide · 16%'],
    ]) {
      Object.assign(status, { charge, usb, battery, nearFull });
      await p.evaluate(() => refresh());
      assert.equal(await p.textContent('#battery'), badge);
      assert(await p.locator('#battery').evaluate((el) => el.offsetHeight < 24));
      assert.equal(await p.textContent('#chargeStatus'), detail);
      if (nearFull) {
        assert.equal(await p.textContent('#actualCharge'), 'Aku laeb');
        assert.equal(await p.textContent('#batteryVoltage'), '4,187 V');
        assert.equal(await p.textContent('#chargePhase'), 'Püsipinge');
        assert.equal(await p.textContent('#chargeLimit'), 'Sees · 125\u00a0mA');
        assert.match(await p.textContent('#lastFull'), /[0-9]/);
        if (process.env.PP_SCREENSHOTS && battery === 99)
          await p.locator('#info').screenshot({ path: '/tmp/pp-charge320.png' });
      }
      assert.equal(await p.textContent('#power'), detail);
      assert(await p.locator('header .shell, .prefsBody').evaluateAll((els) =>
        els.every((d) => d.scrollWidth <= d.clientWidth)));
    }
    await p.setViewportSize({ width: 1100, height: 800 });
    status.terminationEnabled = false;
    await p.evaluate(() => refresh());
    assert.equal(await p.textContent('#chargeLimit'), 'Väljas');
    await p.click('#batteryInfo summary');
    assert.equal(await p.inputValue('#lightMode'), '0');
    await p.selectOption('#lightMode', '1');
    await p.waitForFunction(() => !pending && latest.quietLights);
    assert.match(await p.textContent('#redHint'), /3 sekundit/);
    await p.click('#testLights');
    await p.waitForFunction(() => !pending);
    assert.equal(posts.at(-1), '/api/test-lights');
    assert.equal(await p.inputValue('#localName'), 'raam');
    assert.equal(await p.textContent('#version'), 'v1.0.0');
    await p.fill('#localName', 'halb nimi');
    await p.click('#saveName');
    assert(await p.locator('#localName:invalid').count());
    await p.fill('#localName', 'Elu-Tuba.local');
    await p.click('#saveName');
    await p.waitForSelector('#nameHint a[href="http://elu-tuba.local/"]');
    assert.equal(status.localName, 'elu-tuba');
    await p.click('#checkRelease');
    await p.getByText('Uusim versioon on kasutusel').waitFor();
    await p.click('[aria-controls=wifiPrefs]');
    assert.equal(await p.locator('.netPick').count(), 3);
    await p.click('.stations summary');
    assert.equal(await p.locator('.stations').first().locator('small').count(), 2);
    assert.equal(await p.locator('.netPick b').count(), 0);
    assert(await p.locator('.netPick').last().isDisabled());
    await p.click('#remembered summary');
    await p.locator('.savedRow').first().getByText('Muuda parooli').click();
    assert.equal(await p.inputValue('#ssid'), 'Testvõrk');
    assert.equal(await p.inputValue('#wifiPass'), '');
    await p.click('#closeWifi');
    p.once('dialog', (d) => d.accept());
    await p.locator('.savedRow').last().getByText('Unusta').click();
    await p.getByText('Võrk unustatud.').waitFor();
    assert.equal(await p.locator('.savedRow').count(), 1);
    await p.click('#manualWifi');
    assert.equal(await p.inputValue('#ssid'), '');
    await p.fill('#ssid', 'Peidetud');
    await p.fill('#wifiPass', 'test');
    await p.click('#closeWifi');
    await p.locator('.netPick').filter({ hasText: 'Uus võrk' }).click();
    assert.equal(await p.inputValue('#ssid'), 'Uus võrk');
    assert.equal(await p.inputValue('#wifiPass'), '');
    await p.fill('#wifiPass', 'Test 123!');
    await p.click('#joinWifi');
    await p.waitForFunction(() => !pending && latest.ssid === 'Uus võrk');
    assert.equal(await p.inputValue('#wifiPass'), '');
    assert.equal(posts.at(-1), '/api/wifi');
    await p.click('#scanWifi');
    await p.click('.quickJoin');
    await p.waitForFunction(() => latest.ssid === 'Testvõrk');
    assert.equal(posts.at(-1), '/api/rejoin');
    await p.click('[aria-controls=devicePrefs]');
    assert.equal(await p.inputValue('#newKey'), '');
    await p.click('#editKey');
    await p.fill('#newKey', 'vigane');
    await p.click('#saveKey');
    assert.deepEqual(keyActions, []);
    await p.fill('#newKey', rejectedKey);
    await p.click('#saveKey');
    await p.waitForFunction(() => !pending && latest.keyRevision === 1);
    assert(await p.locator('#keyResult.bad').isVisible());
    assert.equal(await p.inputValue('#newKey'), '');
    assert.equal(status.keySet, true);
    await p.click('#checkKey');
    await p.waitForFunction(() => !pending && latest.keyRevision === 2);
    await p.click('#removeKey');
    await p.click('#keepKey');
    assert.equal(keyActions.length, 2);
    await p.click('#removeKey');
    await p.click('#confirmKeyRemoval');
    await p.waitForFunction(() => !pending && !latest.keySet);
    assert(await p.locator('#create').isDisabled());
    assert(await p.locator('#uploadCost').isHidden());
    await p.click('#editKey');
    await p.fill('#newKey', dummyKey);
    await p.keyboard.press('Escape');
    await p.waitForFunction(() => $('newKey').value === '');
    await p.click('#settings');
    await p.click('[aria-controls=devicePrefs]');
    await p.click('#editKey');
    await p.fill('#newKey', dummyKey);
    await p.click('#saveKey');
    await p.waitForFunction(() => !pending && latest.keySet);
    assert.deepEqual(keyActions, [rejectedKey, 'check', 'remove', dummyKey]);
    assert(!(await p.content()).includes(dummyKey));
    assert.equal(await p.inputValue('#newKey'), '');
    assert.deepEqual(errors, []);
    console.log('Gallery, search, editing, hint, protected deletion, sizing and tone controls passed.');
  } finally {
    await browser.close();
  }
})().catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
