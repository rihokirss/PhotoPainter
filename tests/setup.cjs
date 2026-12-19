const nacl = require('../web/tweetnacl.min.js');
const { chromium } = require('playwright');
const assert = require('node:assert/strict');
const { execFileSync } = require('node:child_process');
const { gunzipSync } = require('node:zlib');
const html = gunzipSync(execFileSync('python3', ['tools/bundle.py', '--setup'])).toString();
assert(!html.includes('/api/openai-key') && !html.includes('/api/photo') && !html.includes('/api/ota'));
(async () => {
  const browser = await chromium.launch({ executablePath: process.env.CHROMIUM || undefined });
  try {
    const p = await browser.newPage({ viewport: { width: 390, height: 844 } });
    p.setDefaultTimeout(5000);
    const errors = [];
    p.on('pageerror', (e) => errors.push(e.message));
    let stage = 'scanning',
      revision = 1,
      scanFailed = true,
      pair;
    await p.route('**/*', async (r) => {
      const u = new URL(r.request().url());
      assert.equal(u.host, '192.168.4.1');
      assert.equal(u.search, '');
      if (u.pathname === '/') return r.fulfill({ contentType: 'text/html; charset=utf-8', body: html });
      if (u.pathname === '/api/setup') return r.fulfill({ body: stage });
      if (u.pathname === '/api/networks')
        return r.fulfill({
          json: {
            revision,
            saved: ['Private'],
            failed: scanFailed,
            aps: scanFailed
              ? []
              : [
                  { name: 'Suvila', rssi: -50, channel: 6, ap: '12:34', supported: true },
                  { name: 'Suvila', rssi: -65, channel: 1, ap: '12:35', supported: true },
                  { name: 'Külalised', rssi: -76, channel: 11, ap: '12:36', supported: true },
                ],
          },
        });
      if (u.pathname === '/api/wifi' && r.request().method() === 'GET') {
        pair = nacl.box.keyPair();
        return r.fulfill({ body: Buffer.from(pair.publicKey) });
      }
      assert.equal(r.request().headers()['x-painter'], '1');
      if (u.pathname === '/api/scan') revision++;
      else {
        assert.equal(u.pathname, '/api/wifi');
        const body = r.request().postDataBuffer();
        assert(!body.includes('example!'));
        assert.equal(
          Buffer.from(
            nacl.box.open(body.subarray(56), body.subarray(32, 56), body.subarray(0, 32), pair.secretKey),
          ).toString(),
          'Suvila\nexample!',
        );
        stage = 'confirm';
      }
      return r.fulfill({ status: 202, body: 'OK' });
    });
    await p.goto('http://192.168.4.1/');
    stage = 'idle';
    await p.getByText(/Otsing ebaõnnestus/).waitFor();
    await p.click('#manualWifi');
    assert(await p.locator('#ssid').isVisible());
    await p.click('#closeWifi');
    scanFailed = false;
    await p.click('#scanWifi');
    await p.waitForSelector('.netPick');
    assert.equal(await p.locator('.netPick').count(), 2);
    assert(await p.locator('#remembered').isHidden());
    assert(!(await p.locator('body').innerText()).includes('Private'));
    await p.click('#scanWifi');
    await p.waitForFunction(() => !document.getElementById('scanWifi').disabled);
    assert.equal(revision, 3);
    scanFailed = true;
    await p.click('#scanWifi');
    await p.getByText(/eelmise otsingu võrke/).waitFor();
    assert.equal(await p.locator('.netPick').count(), 2);
    assert(await p.locator('.netPick').first().isEnabled());
    scanFailed = false;
    await p.click('#scanWifi');
    await p.waitForFunction(() => !document.getElementById('scanWifi').disabled);
    assert.equal(await p.locator('#scanNote').textContent(), '');
    for (const width of [320, 390, 800]) {
      await p.setViewportSize({ width, height: 800 });
      assert(await p.evaluate(() => document.documentElement.scrollWidth <= window.innerWidth));
      if (process.env.PP_SCREENSHOTS) await p.screenshot({ path: '/tmp/pp-setup' + width + '.png' });
    }
    for (const outcome of ['failed', 'done']) {
      await p.locator('.netPick').first().click();
      await p.fill('#wifiPass', 'example!');
      await p.click('#joinWifi');
      await p.getByText(/Kinnita 30/).waitFor();
      assert.equal(await p.inputValue('#wifiPass'), '');
      assert(await p.locator('#scanWifi').isDisabled());
      stage = 'joining';
      await p.getByText('Kontrollin ühendust…').waitFor();
      stage = outcome;
      await p.getByText(outcome === 'done' ? /Ühendatud!/ : /Kontrolli parooli/).waitFor();
    }
    assert.deepEqual(errors, []);
    console.log(
      'Offline Wi-Fi setup, grouped stations, encrypted submission, KEY, retry and success passed.',
    );
  } finally {
    await browser.close();
  }
})().catch((e) => {
  console.error(e);
  process.exitCode = 1;
});
