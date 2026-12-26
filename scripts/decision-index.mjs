// Checks the architecture decision records (docs/adr) and scope records (docs/scope),
// and regenerates the index in each folder's README from the records' header fields.
// Usage: node decision-index.mjs [--check] [--root <repo>]
// Run it from the repository root, or pass --root. With --check it changes nothing and fails
// when a record is malformed or an index is stale.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

export const GUIDES = ['README.md', 'AGENTS.md', '.agents/skills/helios-addon/SKILL.md', 'tests/gm-voice/README.md'];

export function stripCode(text) {
  return text
    .replace(/^[ \t]{0,3}([`~]{3,}).*\r?\n[\s\S]*?^[ \t]{0,3}\1[ \t]*$/gm, '')
    .replace(/(`+)[\s\S]*?\1/g, '');
}

export function extractLocalTargets(repo, where, text) {
  const dir = path.dirname(path.join(repo, where));
  const clean = stripCode(text);
  const out = [];
  const collect = (rawTarget) => {
    if (/^(?:[a-z][a-z0-9+.-]*:|#|\/\/)/i.test(rawTarget)) return;
    const withoutFrag = rawTarget.split('#')[0].split('?')[0];
    if (!withoutFrag) return;
    let target = withoutFrag;
    try { target = decodeURIComponent(target); } catch {}
    const resolved = target.startsWith('/') ? path.resolve(repo, target.slice(1)) : path.resolve(dir, target);
    out.push({ rawTarget, resolved });
  };
  for (const m of clean.matchAll(/\]\(\s*(?:<([^>\r\n]+)>|((?:[^\s()]|\([^\s()]*\))+))(?:\s+(?:"[^"]*"|'[^']*'|\([^)]*\)))?\s*\)/g)) {
    collect(m[1] ?? m[2]);
  }
  for (const m of clean.matchAll(/^[ \t]{0,3}\[[^\]]+\]:[ \t]*(?:\r?\n[ \t]*)?(?:<([^>\r\n]+)>|([^\s]+))/gm)) {
    collect(m[1] ?? m[2]);
  }
  return out;
}

function existsExact(repo, targetPath) {
  if (!fs.existsSync(targetPath)) return false;
  const rel = path.relative(repo, targetPath);
  if (rel.startsWith('..') || path.isAbsolute(rel)) return true;
  if (!rel) return true;
  let cur = repo;
  for (const seg of rel.split(path.sep)) {
    if (!fs.readdirSync(cur).includes(seg)) return false;
    cur = path.join(cur, seg);
  }
  return true;
}

export function runDecisionIndex({ repo = process.cwd(), check = false, self = 'node scripts/decision-index.mjs' } = {}) {
  const root = path.resolve(repo);
  const problems = [];

  // ADR index sections follow docs/adr/areas.txt (one area per line) when it exists. Then a
  // record with an unlisted area fails the check, so that each new area is placed on purpose.
  // Without the file, areas sort alphabetically.
  const areasFile = path.join(root, 'docs', 'adr', 'areas.txt');
  const listedAreas = fs.existsSync(areasFile)
    ? fs.readFileSync(areasFile, 'utf8').split(/\r?\n/).map((s) => s.trim()).filter(Boolean)
    : null;
  const scopeDecisions = ['In', 'Deferred', 'Out'];

  function checkLinks(where, text) {
    for (const { rawTarget, resolved } of extractLocalTargets(root, where, text)) {
      if (!existsExact(root, resolved)) problems.push(`${where}: broken link ${rawTarget}`);
    }
  }

  for (const guide of GUIDES) {
    const file = path.join(root, guide);
    if (fs.existsSync(file)) checkLinks(guide, fs.readFileSync(file, 'utf8'));
    else problems.push(`${guide} is missing`);
  }

  function readRecords(folder, prefix, required) {
    const dir = path.join(root, 'docs', folder);
    if (!fs.existsSync(dir)) { problems.push(`docs/${folder} is missing`); return []; }
    const records = [];
    for (const file of fs.readdirSync(dir).sort()) {
      if (file === 'README.md' || !/\.md$/i.test(file)) continue;
      const where = `docs/${folder}/${file}`;
      if (!/^\d{4}-[a-z0-9]+(?:-[a-z0-9]+)*\.md$/.test(file)) {
        problems.push(`${where}: name the record NNNN-short-title.md`);
        continue;
      }
      const text = fs.readFileSync(path.join(dir, file), 'utf8');
      const title = text.match(new RegExp(`^# ${prefix}-(\\d{4}): (.+)$`, 'm'));
      if (!title) { problems.push(`${where}: first heading must be "# ${prefix}-NNNN: <decision>"`); continue; }
      if (title[1] !== file.slice(0, 4)) problems.push(`${where}: heading number ${title[1]} does not match the file name`);
      const fields = {};
      for (const m of text.matchAll(/^- \*\*([^*]+):\*\* (.+)$/gm)) fields[m[1]] ??= m[2].trim();
      for (const name of required) if (!fields[name]) problems.push(`${where}: missing "- **${name}:**" field`);
      checkLinks(where, text);
      records.push({ id: `${prefix}-${title[1]}`, number: title[1], file, title: title[2].trim(), fields, where });
    }
    const seen = new Map();
    for (const r of records) {
      if (seen.has(r.number)) problems.push(`docs/${folder}: ${r.id} is used by both ${seen.get(r.number)} and ${r.file}`);
      seen.set(r.number, r.file);
    }
    return records;
  }

  const cell = (s) => s.replace(/\|/g, '\\|');
  const table = (head, rows) => [`| ${head.join(' | ')} |`, `| ${head.map(() => '---').join(' | ')} |`, ...rows].join('\n');

  const adrs = readRecords('adr', 'ADR', ['Status', 'Date', 'Area', 'Related']);
  const adrIds = new Set(adrs.map((r) => r.id));
  for (const r of adrs) {
    const status = r.fields.Status ?? '';
    if (!/^(Accepted( \(not confirmed in code\))?|Proposed|Superseded by ADR-\d{4})$/.test(status)) problems.push(`${r.where}: invalid status, see docs/adr/README.md`);
    for (const m of status.matchAll(/Superseded by (ADR-\d{4})/g)) if (!adrIds.has(m[1])) problems.push(`${r.where}: superseded by ${m[1]}, which does not exist`);
    if (listedAreas && r.fields.Area && !listedAreas.includes(r.fields.Area)) problems.push(`${r.where}: area "${r.fields.Area}" is not listed in docs/adr/areas.txt`);
  }
  const adrAreas = listedAreas ?? [...new Set(adrs.map((r) => r.fields.Area).filter(Boolean))].sort();
  const adrIndex = ['## Index', ...adrAreas.flatMap((area) => {
    const rows = adrs.filter((r) => r.fields.Area === area)
      .map((r) => `| [${r.id}](${r.file}) | ${cell(r.title)} | ${cell(r.fields.Status ?? '')} | ${cell(r.fields.Date ?? '')} |`);
    return rows.length ? [`### ${area}`, table(['ADR', 'Decision', 'Status', 'Date'], rows)] : [];
  })].join('\n\n');

  const scopes = readRecords('scope', 'SCOPE', ['Decision', 'Date', 'Area', 'Revisit when', 'Related']);
  for (const r of scopes) {
    if (r.fields.Decision && !scopeDecisions.includes(r.fields.Decision)) problems.push(`${r.where}: decision must be In, Out, or Deferred`);
  }
  // Every decision heading stays, even when empty: the update below starts at the first of them.
  const scopeIndex = scopeDecisions.flatMap((decision) => {
    const rows = scopes.filter((r) => r.fields.Decision === decision)
      .map((r) => `| [${r.id}](${r.file}) | ${cell(r.title)} | ${cell(r.fields.Area ?? '')} | ${cell(r.fields.Date ?? '')} |`);
    return [`## ${decision}`, rows.length ? table(['Record', 'Scope call', 'Area', 'Date'], rows) : '_None yet._'];
  }).join('\n\n');

  const updated = [];
  function update(folder, marker, generated) {
    const file = path.join(root, 'docs', folder, 'README.md');
    if (!fs.existsSync(file)) { problems.push(`docs/${folder}/README.md is missing`); return; }
    const raw = fs.readFileSync(file, 'utf8');
    // Compare without line endings, and write back in the file's own style (Windows checkouts use CRLF).
    const eol = raw.includes('\r\n') ? '\r\n' : '\n';
    const text = raw.replace(/\r\n/g, '\n');
    const at = text.search(new RegExp(`^(?:${marker})$`, 'm'));
    if (at < 0) { problems.push(`docs/${folder}/README.md: missing the "${marker}" heading`); return; }
    const next = text.slice(0, at) + generated + '\n';
    checkLinks(`docs/${folder}/README.md`, next);
    if (next === text) return;
    if (check) problems.push(`docs/${folder}/README.md: index is stale; run ${self}`);
    else { fs.writeFileSync(file, next.replace(/\n/g, eol)); updated.push(`docs/${folder}/README.md`); }
  }
  update('adr', '## Index', adrIndex);
  // The scope index starts at whichever decision heading comes first.
  update('scope', scopeDecisions.map((d) => `## ${d}`).join('|'), scopeIndex);

  return { problems, adrs, scopes, updated };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  const check = args.includes('--check');
  const rootAt = args.indexOf('--root');
  const repo = path.resolve(rootAt >= 0 ? args[rootAt + 1] : process.cwd());
  const self = `node ${path.relative(repo, process.argv[1]).split(path.sep).join('/')}`;
  const { problems, adrs, scopes, updated } = runDecisionIndex({ repo, check, self });
  for (const u of updated) console.log(`Updated ${u}`);
  if (problems.length) {
    for (const p of problems) console.error(p);
    process.exit(1);
  }
  console.log(`PASS ${adrs.length} ADRs and ${scopes.length} scope records, indexes current.`);
}
