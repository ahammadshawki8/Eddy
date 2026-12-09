import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { decodeJournal, buildFacts, factsTable, unsupportedNumbers } from '../facts.mjs';

const HERE = dirname(fileURLToPath(import.meta.url));
const buf = readFileSync(join(HERE, 'fixture.journal'));

test('decodes 64-byte records and checks CRCs', () => {
  const recs = decodeJournal(buf);
  assert.equal(recs.length, buf.length / 64);
  assert.ok(recs.every((r) => r.valid));
  assert.ok(recs.some((r) => r.type === 'STATE'));
  assert.ok(recs.some((r) => r.type === 'EVENT'));
});

test('a corrupted record is marked invalid', () => {
  const copy = Buffer.from(buf);
  copy[64 * 3 + 20] ^= 0xff;
  const recs = decodeJournal(copy);
  assert.equal(recs[3].valid, false);
});

test('facts include the alarm and the start, in time order', () => {
  const facts = buildFacts(decodeJournal(buf));
  const kinds = facts.map((f) => f.what);
  assert.ok(kinds.some((k) => /start/i.test(k)));
  assert.ok(kinds.some((k) => /alarm/i.test(k)));
  for (let i = 1; i < facts.length; i++) assert.ok(facts[i].t_ms >= facts[i - 1].t_ms);
});

test('numbers check flags numbers that are not in the facts', () => {
  const facts = buildFacts(decodeJournal(buf));
  const table = factsTable(facts);
  const firstTime = table.match(/\d\d:\d\d:\d\d/)[0];
  assert.deepEqual(unsupportedNumbers(`At ${firstTime} channel A started.`, table), []);
  assert.deepEqual(unsupportedNumbers('The pressure reached 987.6 mmHg.', table), ['987.6']);
});
