import { test } from 'node:test';
import assert from 'node:assert/strict';
import { completeOpenAICompatible, pickProvider } from '../providers.mjs';

test('provider: explicit choice wins, then the first key found, else claude', () => {
  assert.equal(pickProvider('groq', { OPENROUTER_API_KEY: 'x' }), 'groq');
  assert.equal(pickProvider(undefined, { OPENROUTER_API_KEY: 'x', GROQ_API_KEY: 'y' }), 'openrouter');
  assert.equal(pickProvider(undefined, { GROQ_API_KEY: 'y' }), 'groq');
  assert.equal(pickProvider(undefined, {}), 'claude');
  assert.throws(() => pickProvider('nope', {}), /unknown provider/);
});

test('openai-compatible request carries the key, model and both messages', async () => {
  let seen;
  const fetchImpl = async (url, init) => {
    seen = { url, init, body: JSON.parse(init.body) };
    return { ok: true, status: 200, json: async () => ({ model: 'm1', choices: [{ message: { content: ' Report. ' } }] }) };
  };
  const r = await completeOpenAICompatible({ provider: 'groq', system: 'S', user: 'U', env: { GROQ_API_KEY: 'k', NARRATIVE_MODEL: 'm1' }, fetchImpl });
  assert.equal(seen.url, 'https://api.groq.com/openai/v1/chat/completions');
  assert.equal(seen.init.headers.authorization, 'Bearer k');
  assert.equal(seen.body.model, 'm1');
  assert.deepEqual(seen.body.messages.map((m) => m.role), ['system', 'user']);
  assert.deepEqual(r, { text: 'Report.', model: 'm1' });
});

test('a missing key or an API error becomes a clear message', async () => {
  await assert.rejects(completeOpenAICompatible({ provider: 'openrouter', system: 'S', user: 'U', env: {} }), /OPENROUTER_API_KEY is not set/);
  const fetchImpl = async () => ({ ok: false, status: 404, json: async () => ({ error: { message: 'model not found' } }) });
  await assert.rejects(completeOpenAICompatible({ provider: 'groq', system: 'S', user: 'U', env: { GROQ_API_KEY: 'k' }, fetchImpl }), /NARRATIVE_MODEL/);
});
