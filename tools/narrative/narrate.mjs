// Incident narrative: turns Eddy's black-box journal into a plain-English report in Eddy's voice.
//   node tools/narrative/narrate.mjs <journal file> [--out incident.md]
// Runs on the laptop, never on the pump: the report is written from the fact table only,
// every number is checked against it, and the table is appended verbatim.
// Credentials: `ant auth login` (or set ANTHROPIC_API_KEY).
import Anthropic, { CredentialsError } from '@anthropic-ai/sdk';
import { readFileSync, writeFileSync } from 'node:fs';
import { buildFacts, decodeJournal, factsTable, unsupportedNumbers } from './facts.mjs';

const args = process.argv.slice(2);
const journalPath = args.find((a) => !a.startsWith('--'));
const outIdx = args.indexOf('--out');
const outPath = outIdx >= 0 ? args[outIdx + 1] : 'incident.md';
if (!journalPath) {
  console.error('usage: node tools/narrative/narrate.mjs <journal file> [--out incident.md]');
  process.exit(2);
}

const recs = decodeJournal(readFileSync(journalPath));
const facts = buildFacts(recs);
const table = factsTable(facts);
const invalid = recs.filter((r) => !r.valid).length;

const SYSTEM = `You are Eddy, the calm, friendly voice of an infusion-pump safety system in a neonatal unit.
Write a short incident report for the nurse in charge and the biomedical engineer.
Use only the facts in the table you are given. Do not add causes, numbers, times or events that are not in the table.
Copy every number exactly as it appears in the table. If something is unknown, say it is not recorded.
Structure: one-sentence summary, then "What happened" as a few short sentences in time order, then "What to check" with practical, non-clinical checks of the line and equipment.
Plain sentences, no emojis, no medical advice, under 220 words.`;

const client = new Anthropic();
let response;
try {
  response = await client.beta.messages.create({
    model: 'claude-opus-5-5',
    max_tokens: 16000,
    output_config: { effort: 'low' },
    betas: ['server-side-fallback-2026-07-01'],
    fallbacks: 'default',
    system: SYSTEM,
    messages: [{ role: 'user', content: `Fact table from the pump journal (times are since the pump started):\n\n${table}` }],
  });
} catch (error) {
  if (error instanceof CredentialsError || error instanceof Anthropic.AuthenticationError) console.error('Not signed in: run `ant auth login` or set ANTHROPIC_API_KEY.');
  else if (error instanceof Anthropic.RateLimitError) console.error('Rate limited: try again shortly.');
  else if (error instanceof Anthropic.APIError) console.error(`API error ${error.status}: ${error.message}`);
  else throw error;
  process.exit(1);
}

if (response.stop_reason === 'refusal') {
  console.error(`The model declined to write the report (${response.stop_details?.category ?? 'no category'}).`);
  process.exit(1);
}
const report = response.content.filter((b) => b.type === 'text').map((b) => b.text).join('\n').trim();
const extra = unsupportedNumbers(report, table);

const doc = [
  '# Eddy incident report',
  '',
  report,
  '',
  extra.length ? `> Check: these numbers in the text above are not in the fact table: ${extra.join(', ')}. Trust the table.` : '> Check: every number above appears in the fact table below.',
  '',
  '## Fact table (from the journal, verbatim)',
  '',
  table,
  '',
  `Journal: ${recs.length} records, ${invalid} failed their checksum and were ignored. Written by the Claude API (${response.model}) from the table only; not part of the pump's control system.`,
  '',
].join('\n');
writeFileSync(outPath, doc);
console.log(`Wrote ${outPath}${extra.length ? ` (warning: ${extra.length} unsupported number(s))` : ''}`);
