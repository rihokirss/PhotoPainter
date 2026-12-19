async function sealSecret(path, message) {
  const response = await fetch(path, { cache: 'no-store', signal: globalThis.AbortSignal?.timeout?.(8000) });
  if (!response.ok) throw Error();
  const server = new Uint8Array(await response.arrayBuffer());
  const client = nacl.box.keyPair(),
    nonce = nacl.randomBytes(nacl.box.nonceLength);
  try {
    const box = nacl.box(message, nonce, server, client.secretKey);
    return new Uint8Array([...client.publicKey, ...nonce, ...box]);
  } finally {
    client.secretKey.fill(0);
  }
}
