// Incident narrative: turns Eddy's black-box journal into a plain-English report in Eddy's voice.
//   node tools/narrative/narrate.mjs <journal file> [--out incident.md] [--provider openrouter|groq|claude]
// Runs on the laptop, never on the pump: the report is written from the fact table only,
// every number is checked against it, and the table is appended verbatim.
// Providers and credentials: see providers.mjs (OPENROUTER_API_KEY, GROQ_API_KEY or Claude).
import { readFileSync, writeFileSync } from 'node:fs';
import { buildFacts, decodeJournal, factsTable, unsupportedNumbers } from './facts.mjs';
import { completeClaude, completeOpenAICompatible, pickProvider } from './providers.mjs';

const args = process.argv.slice(2);
const flagValues = new Set(['--out', '--provider'].filter((f) => args.includes(f)).map((f) => args[args.indexOf(f) + 1]));
const journalPath = args.find((a) => !a.startsWith('--') && !flagValues.has(a));
const outIdx = args.indexOf('--out');
const outPath = outIdx >= 0 ? args[outIdx + 1] : 'incident.md';
const provIdx = args.indexOf('--provider');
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

const user = `Fact table from the pump journal (times are since the pump started):\n\n${table}`;
let provider, result;
try {
  provider = pickProvider(provIdx >= 0 ? args[provIdx + 1] : undefined);
  result = provider === 'claude'
    ? await completeClaude({ system: SYSTEM, user })
    : await completeOpenAICompatible({ provider, system: SYSTEM, user });
} catch (error) {
  console.error(error.message);
  process.exit(1);
}
const report = result.text;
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
  `Journal: ${recs.length} records, ${invalid} failed their checksum and were ignored. Written by ${result.model} (${provider}) from the table only; not part of the pump's control system.`,
  '',
].join('\n');
writeFileSync(outPath, doc);
console.log(`Wrote ${outPath}${extra.length ? ` (warning: ${extra.length} unsupported number(s))` : ''}`);
