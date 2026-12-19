// The HTTP page must come from a trusted LAN. Protect the submitted value
// from passive observers with a fresh NaCl box for each operation.
const keyField = $('newKey');
let keyPending = null;
function resetKeyForm() {
  keyField.value = '';
  keyField.setCustomValidity('');
  $('keyActions').hidden = false;
  $('keyForm').hidden = true;
  $('keyConfirm').hidden = true;
}
function lockKeyControls(lock) {
  const wait = lock || keyPending !== null;
  $('editKey').disabled = $('removeKey').disabled = $('confirmKeyRemoval').disabled = wait;
  $('checkKey').disabled = $('saveKey').disabled = wait || !latest?.timeReady;
}
function keyMessage(text, error = false) {
  $('keyResult').textContent = text;
  $('keyResult').classList.toggle('bad', error);
}
function displayKey(s) {
  $('keyState').textContent = s.keySet ? 'Salvestatud' : 'Puudub';
  $('keyState').classList.toggle('configured', !!s.keySet);
  $('editKey').textContent = s.keySet ? 'Asenda võti' : 'Lisa võti';
  $('checkKey').hidden = $('removeKey').hidden = !s.keySet;
  if (keyPending !== null && keyPending !== s.keyRevision) {
    keyPending = null;
    keyMessage(s.keyResult || 'Kontrolli võtme olekut uuesti.', s.keyError);
  }
  if (!s.timeReady && keyPending === null) keyMessage('Ootan võrgukella…');
  else if ($('keyResult').textContent === 'Ootan võrgukella…') keyMessage('');
}
function sendKey(value) {
  if (locked() || keyPending !== null) return;
  const bytes = new TextEncoder().encode(value);
  keyPending = latest.keyRevision;
  keyMessage(value === 'remove' ? 'Eemaldan võtit…' : 'Kontrollin võtit…');
  resetKeyForm();
  submit(async () => {
    try {
      await request('/api/openai-key', await sealSecret('/api/openai-key', bytes));
    } catch {
      keyPending = null;
      keyMessage('Raam ei kinnitanud toimingut. Kontrolli ühendust ja võtme olekut.', true);
    } finally {
      bytes.fill(0);
    }
  });
}
$('editKey').onclick = () => {
  keyMessage('');
  $('keyActions').hidden = true;
  $('keyForm').hidden = false;
  keyField.focus();
};
keyField.oninput = () => keyField.setCustomValidity('');
$('keyForm').onsubmit = (e) => {
  e.preventDefault();
  const key = keyField.value.trim();
  if (!/^sk-[!-~]{17,297}$/.test(key)) {
    keyField.setCustomValidity('Sisesta terve OpenAI API-võti, mis algab tähtedega sk-.');
    return keyField.reportValidity();
  }
  sendKey(key);
};
$('checkKey').onclick = () => sendKey('check');
$('removeKey').onclick = () => {
  keyMessage('');
  $('keyActions').hidden = true;
  $('keyConfirm').hidden = false;
  $('keepKey').focus();
};
$('keepKey').onclick = $('cancelKey').onclick = resetKeyForm;
$('confirmKeyRemoval').onclick = () => sendKey('remove');
