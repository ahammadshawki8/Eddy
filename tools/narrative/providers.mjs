// Language-model providers for the incident narrative. The narrative's safety
// does not depend on the provider: every number in the text is checked against
// the fact table afterwards (facts.mjs unsupportedNumbers), and the table is
// appended verbatim.
//
//   OpenRouter  OPENROUTER_API_KEY   model: NARRATIVE_MODEL or "anthropic/claude-sonnet-5.5"
//   Groq        GROQ_API_KEY         model: NARRATIVE_MODEL or "llama-3.3-70b-versatile"
//   Claude      `ant auth login` or ANTHROPIC_API_KEY (model claude-opus-5-5)
// Pick one with --provider or NARRATIVE_PROVIDER; otherwise the first with a key wins.

export const OPENAI_COMPATIBLE = {
  openrouter: { url: 'https://openrouter.ai/api/v1/chat/completions', keyVar: 'OPENROUTER_API_KEY', model: 'anthropic/claude-sonnet-5.5' },
  groq: { url: 'https://api.groq.com/openai/v1/chat/completions', keyVar: 'GROQ_API_KEY', model: 'llama-3.3-70b-versatile' },
};

export function pickProvider(requested, env = process.env) {
  const p = (requested || env.NARRATIVE_PROVIDER || '').toLowerCase();
  if (p) {
    if (p !== 'claude' && !OPENAI_COMPATIBLE[p]) throw new Error(`unknown provider "${p}" (use openrouter, groq or claude)`);
    return p;
  }
  if (env.OPENROUTER_API_KEY) return 'openrouter';
  if (env.GROQ_API_KEY) return 'groq';
  return 'claude';
}

// One chat completion against an OpenAI-compatible endpoint. Returns { text, model }.
export async function completeOpenAICompatible({ provider, system, user, env = process.env, fetchImpl = fetch }) {
  const cfg = OPENAI_COMPATIBLE[provider];
  const key = env[cfg.keyVar];
  if (!key) throw new Error(`${cfg.keyVar} is not set`);
  const model = env.NARRATIVE_MODEL || cfg.model;
  const res = await fetchImpl(cfg.url, {
    method: 'POST',
    headers: { 'content-type': 'application/json', authorization: `Bearer ${key}` },
    body: JSON.stringify({
      model,
      temperature: 0.2,
      max_tokens: 2000,
      messages: [
        { role: 'system', content: system },
        { role: 'user', content: user },
      ],
    }),
  });
  const body = await res.json().catch(() => ({}));
  if (!res.ok) {
    const msg = body?.error?.message || `HTTP ${res.status}`;
    throw new Error(`${provider} error: ${msg}${res.status === 404 || /model/i.test(msg) ? ' (set NARRATIVE_MODEL to a model your account can use)' : ''}`);
  }
  const text = body?.choices?.[0]?.message?.content?.trim();
  if (!text) throw new Error(`${provider} returned no text`);
  return { text, model: body.model || model };
}

export async function completeClaude({ system, user }) {
  const { default: Anthropic, CredentialsError } = await import('@anthropic-ai/sdk');
  const client = new Anthropic();
  let response;
  try {
    response = await client.beta.messages.create({
      model: 'claude-opus-5-5',
      max_tokens: 16000,
      output_config: { effort: 'low' },
      betas: ['server-side-fallback-2026-07-01'],
      fallbacks: 'default',
      system,
      messages: [{ role: 'user', content: user }],
    });
  } catch (error) {
    if (error instanceof CredentialsError || error instanceof Anthropic.AuthenticationError) throw new Error('Not signed in: run `ant auth login` or set ANTHROPIC_API_KEY.');
    if (error instanceof Anthropic.RateLimitError) throw new Error('Rate limited: try again shortly.');
    if (error instanceof Anthropic.APIError) throw new Error(`API error ${error.status}: ${error.message}`);
    throw error;
  }
  if (response.stop_reason === 'refusal') throw new Error(`The model declined to write the report (${response.stop_details?.category ?? 'no category'}).`);
  const text = response.content.filter((b) => b.type === 'text').map((b) => b.text).join('\n').trim();
  return { text, model: response.model };
}
