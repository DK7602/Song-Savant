// The parts of the server that don't need a network: the daily clean-up and forget's file removal.
import crypto from 'node:crypto';
import worker, { cleanUp } from '../src/index.js';
import { makeEnv } from './fake-env.mjs';

let failed = 0, passed = 0;
const check = (ok, what) => { if (ok) { passed++; console.log('  ok   ' + what); } else { failed++; console.log('  FAIL ' + what); } };
const { env, objects } = makeEnv({ vars: { BLOB_GRACE_DAYS: '30' } });
const code = 'ABCDEFGHJKLMNPQRSTUV';
const call = async (path, body = {}) => (await worker.fetch(new Request('http://x' + path, { method: 'POST',
    headers: { Authorization: 'Bearer ' + code }, body: JSON.stringify(body) }), env)).json();
const upload = async (bytes) => (await worker.fetch(new Request('http://x/v1/blob/put', { method: 'POST', body: bytes,
    headers: { Authorization: 'Bearer ' + code, 'X-Blob-Hash': crypto.createHash('sha256').update(bytes).digest('hex'),
               'Content-Length': String(bytes.length) } }), env)).json();
const sha = (b) => crypto.createHash('sha256').update(b).digest('hex');

await call('/v1/create');
const used = Buffer.from('a snag that is still used'), orphan = Buffer.from('an upload that never got its item');
await upload(used);
await upload(orphan);
await call('/v1/put', { kind: 'snag.sample', id: 'snag-1', baseRev: 0, data: '{}', blobs: [sha(used)] });
check(objects.size === 2, 'two files in R2');
check(await cleanUp(env, Date.now()) === 0 && objects.size === 2, 'the clean-up leaves new files alone (30 days)');
check(await cleanUp(env, Date.now() + 31 * 86_400_000) === 1 && objects.size === 1, 'after 30 days: the unused one goes, the used one stays');
const usage = await call('/v1/usage');
check(usage.bytes === used.length, 'the account counts only what is left');
await call('/v1/forget');
check(objects.size === 0, 'forget removes every file');

console.log(`\n${passed} checks, ${failed} failed`);
process.exit(failed ? 1 : 0);
