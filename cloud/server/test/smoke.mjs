// Checks every part of a running cloud server: node test/smoke.mjs http://127.0.0.1:8787  (or the live address).
// It makes a throwaway account and deletes it (with its files) at the end.
import crypto from 'node:crypto';

const base = (process.argv[2] || 'http://127.0.0.1:8787').replace(/\/$/, '');
const ALPHABET = '23456789ABCDEFGHJKLMNPQRSTUVWXYZ';
const code = Array.from(crypto.randomBytes(20), (b) => ALPHABET[b % ALPHABET.length]).join('');
let failed = 0, passed = 0;

function check(ok, what) {
    if (ok) { passed++; console.log('  ok   ' + what); }
    else { failed++; console.log('  FAIL ' + what); }
}
async function call(path, body = {}, auth = code) {
    const r = await fetch(base + path, { method: 'POST', headers: { 'Content-Type': 'application/json', Authorization: 'Bearer ' + auth },
                                         body: JSON.stringify(body) });
    return r.json();
}
async function upload(bytes, hash = sha(bytes)) {
    const r = await fetch(base + '/v1/blob/put', { method: 'POST', body: bytes,
                                                   headers: { Authorization: 'Bearer ' + code, 'X-Blob-Hash': hash } });
    return r.json();
}
const sha = (b) => crypto.createHash('sha256').update(b).digest('hex');

const health = await (await fetch(base + '/v1/health')).json();
check(health.ok && health.service === 'grabber-audio-cloud', 'health');
check((await call('/v1/join', {}, 'not a code')).error === 'bad-code', 'a made-up code is refused');
check((await call('/v1/join')).error === 'unknown-code', 'an unknown code: unknown-code');
check((await call('/v1/create')).created === true && (await call('/v1/create')).created === false, 'create (and again: fine)');
check((await call('/v1/join', {}, code.toLowerCase().replace(/(.{4})/g, '$1-'))).ok, 'join, typed in lower case with dashes');

// items
const song = { kind: 'ss.song', id: 'song-1', baseRev: 0, name: 'Back Roads', device: 'home', data: '{"bars":8}' };
const a = await call('/v1/put', song);
check(a.ok && a.rev === 1, 'put a new song');
const twice = await call('/v1/put', song);
check(!twice.ok && twice.error === 'conflict' && twice.item.rev === 1, 'put it new again: conflict, with what the cloud has');
const b = await call('/v1/put', { ...song, baseRev: 1, data: '{"bars":16}' });
check(b.ok && b.rev === 2, 'change it (from rev 1)');
const stale = await call('/v1/put', { ...song, baseRev: 1, data: '{"bars":4}' });
check(stale.error === 'conflict' && JSON.parse(stale.item.data).bars === 16, 'a change from an old rev: conflict, nothing lost');
check((await call('/v1/put', { ...song, kind: 'xx.song' })).error === 'bad-item', 'an unknown kind is refused');
check((await call('/v1/put', { ...song, id: 'bad id!' })).error === 'bad-item', 'a bad id is refused');
const kit = await call('/v1/put', { kind: 'gg.kit', id: 'song-1', baseRev: 0, name: 'Dusty', data: '{}' });
check(kit.ok, 'the same id in another kind is its own item');
await call('/v1/put', { kind: 'device', id: 'laptop', baseRev: 0, name: 'Laptop', data: '{"role":"away"}' });

const all = await call('/v1/changes', { since: 0 });
check(all.ok && all.items.length === 3 && !all.more, 'changes: everything (3 items)');
const gg = await call('/v1/changes', { since: 0, apps: ['gg'] });
check(gg.items.length === 2 && gg.items.every((i) => i.app === 'gg' || i.kind === 'device'), "changes for Groove Grabber: its kit and the computers");
const after = await call('/v1/changes', { since: all.seq });
check(after.items.length === 0 && after.seq === all.seq, 'nothing new since');

// files
const pads = Buffer.from('RIFF fake kick pad '.repeat(1000));
const up = await upload(pads);
check(up.ok && up.size === pads.length && !up.existed, 'upload a file');
check((await upload(pads)).existed === true, 'the same file again: kept once');
check((await upload(Buffer.from('other bytes'), sha(Buffer.from('different bytes')))).error === 'hash-mismatch',
      'bytes that do not match their hash are refused');
const has = await call('/v1/blob/has', { hashes: [sha(pads), sha(Buffer.from('nope'))] });
check(has.have.length === 1 && has.have[0] === sha(pads), 'which files the cloud has');
const got = await fetch(base + '/v1/blob/get', { method: 'POST', headers: { Authorization: 'Bearer ' + code }, body: JSON.stringify({ hash: sha(pads) }) });
check(got.ok && Buffer.from(await got.arrayBuffer()).equals(pads), 'download it: the same bytes');
const missing = await call('/v1/put', { kind: 'gg.packed', id: 'dusty', baseRev: 0, data: '{}', blobs: [sha(pads), sha(Buffer.from('later'))] });
check(missing.error === 'missing-blob' && missing.missing.length === 1, 'an item using a file not uploaded yet: missing-blob');
const packed = await call('/v1/put', { kind: 'gg.packed', id: 'dusty', baseRev: 0, data: '{}', blobs: [sha(pads)] });
check(packed.ok, 'an item using an uploaded file');
check((await call('/v1/blob/delete', { hash: sha(pads) })).error === 'in-use', 'a file in use cannot be deleted');
await call('/v1/put', { kind: 'gg.packed', id: 'dusty', baseRev: 1, deleted: true });
check((await call('/v1/blob/delete', { hash: sha(pads) })).ok, 'once nothing uses it, it can');
const usage = await call('/v1/usage');
check(usage.ok && usage.bytes === 0 && usage.items >= 3, 'usage: no files left');

// a small cloud (the local server with QUOTA_BYTES set) says when it's full
if (usage.quota < 1_000_000) {
    const big = crypto.randomBytes(usage.quota + 1);
    check((await upload(big)).error === 'cloud-full', 'more than the cloud holds: cloud-full');
}

// forget
check((await call('/v1/forget')).ok, 'forget the account');
check((await call('/v1/join')).error === 'unknown-code', 'it is gone');

console.log(`\n${passed} checks, ${failed} failed`);
process.exit(failed ? 1 : 0);
