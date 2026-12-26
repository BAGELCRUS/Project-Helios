// Advisory staleness checks for Project HELIOS git hooks and agent hooks.
// Maps changed code/manifest files back to the ADRs, scope records, and guides that cite them,
// so documentation stays in sync with addon changes without adding noisy CI runs.
// Usage:
//   node scripts/check-stale.mjs --staged [--root <repo>]
//   node scripts/check-stale.mjs --push [baseRef] [--root <repo>]
//   node scripts/check-stale.mjs --files <path...> [--root <repo>]
//   node scripts/check-stale.mjs --claude-hook [--root <repo>]
import fs from 'node:fs';
import path from 'node:path';
import { execFileSync } from 'node:child_process';
import { extractLocalTargets, runDecisionIndex } from './decision-index.mjs';

const toPosix = (p) => p.split(path.sep).join('/');
const isDoc = (rel) => /^(docs\/(adr|scope)\/|README\.md$|AGENTS\.md$|CLAUDE\.md$|\.agents\/skills\/helios-addon\/SKILL\.md$|tests\/gm-voice\/README\.md$)/.test(rel);

function listDocSources(repo) {
  const docs = ['.agents/skills/helios-addon/SKILL.md', 'AGENTS.md', 'tests/gm-voice/README.md'];
  for (const folder of ['adr', 'scope']) {
    const dir = path.join(repo, 'docs', folder);
    if (!fs.existsSync(dir)) continue;
    for (const file of fs.readdirSync(dir).sort()) {
      if (file === 'README.md' || !/\.md$/i.test(file)) continue;
      docs.push(`docs/${folder}/${file}`);
    }
  }
  return docs.filter((d) => fs.existsSync(path.join(repo, d)));
}

function buildReferenceMap(repo) {
  const refs = new Map();
  const addRef = (targetRel, docRel) => {
    if (!refs.has(targetRel)) refs.set(targetRel, new Set());
    refs.get(targetRel).add(docRel);
  };
  for (const docRel of listDocSources(repo)) {
    const text = fs.readFileSync(path.join(repo, docRel), 'utf8');
    for (const { resolved } of extractLocalTargets(repo, docRel, text)) {
      const targetRel = toPosix(path.relative(repo, resolved));
      if (!targetRel || targetRel.startsWith('..') || isDoc(targetRel)) continue;
      addRef(targetRel, docRel);
    }
  }
  return refs;
}

function findAffectedDocs(repo, changedFiles) {
  const refs = buildReferenceMap(repo);
  const changedSet = new Set(changedFiles.map((f) => toPosix(f).replace(/^\.\//, '')));
  const notes = [];

  for (const file of [...changedSet].sort()) {
    const docs = new Set();
    if (refs.has(file)) {
      for (const d of refs.get(file)) docs.add(d);
    }
    if (/^Addons\/[^/]+\/addon\.gproj$/i.test(file)) {
      for (const d of ['docs/adr/0001-addon-boundaries.md', 'AGENTS.md', '.agents/skills/helios-addon/SKILL.md']) {
        if (fs.existsSync(path.join(repo, d))) docs.add(d);
      }
    }
    const unedited = [...docs].filter((d) => !changedSet.has(d)).sort();
    if (unedited.length) notes.push({ file, docs: unedited });
  }
  return notes;
}

function gitChanged(repo, gitArgs) {
  try {
    const out = execFileSync('git', gitArgs, { cwd: repo, encoding: 'utf8', stdio: ['ignore', 'pipe', 'ignore'] });
    return out.split(/\r?\n/).map((s) => s.trim()).filter(Boolean);
  } catch {
    return [];
  }
}

function runClaudeHook(repo) {
  let input = '';
  process.stdin.on('data', (chunk) => { input += chunk; });
  process.stdin.on('end', () => {
    let filePath = '';
    try { filePath = JSON.parse(input).tool_input?.file_path ?? ''; } catch { return; }
    if (!filePath) return;

    const messages = [];
    const memoryFolder = /[\\/]\.claude[\\/]projects[\\/][^\\/]*helios[^\\/]*[\\/]memory[\\/]/i;
    if (memoryFolder.test(filePath) && !/[\\/]MEMORY\.md$/i.test(filePath)) {
      messages.push(
        'Project decisions belong in the repo (docs/adr/, docs/scope/, or AGENTS.md), not in agent memory. ' +
        'Keep only machine-local or session facts in memory.'
      );
    }

    const rel = toPosix(path.relative(repo, path.resolve(filePath)));
    if (rel && !rel.startsWith('..') && !path.isAbsolute(rel)) {
      if (/^docs\/(adr|scope)\//.test(rel) && !rel.endsWith('/README.md')) {
        const { problems } = runDecisionIndex({ repo, check: true });
        if (problems.length) {
          messages.push(`Decision record check flagged issues: ${problems.join('; ')}.`);
        }
      } else {
        const notes = findAffectedDocs(repo, [rel]);
        for (const n of notes) {
          messages.push(`${n.file} is referenced by ${n.docs.join(', ')}. Check if those docs need an update before pushing.`);
        }
      }
    }

    if (!messages.length) return;
    process.stdout.write(JSON.stringify({
      hookSpecificOutput: {
        hookEventName: 'PostToolUse',
        additionalContext: messages.join(' '),
      },
    }));
  });
}

const args = process.argv.slice(2);
const rootAt = args.indexOf('--root');
const repo = path.resolve(rootAt >= 0 ? args[rootAt + 1] : (process.env.CLAUDE_PROJECT_DIR || process.cwd()));

if (args.includes('--claude-hook')) {
  runClaudeHook(repo);
} else {
  let files = [];
  if (args.includes('--staged')) {
    files = gitChanged(repo, ['diff', '--cached', '--name-only', '--diff-filter=ACMRD']);
  } else if (args.includes('--range')) {
    const at = args.indexOf('--range');
    const spec = args[at + 1];
    if (spec) files = gitChanged(repo, ['diff', '--name-only', spec]);
  } else if (args.includes('--push')) {
    const pushAt = args.indexOf('--push');
    const nextArg = args[pushAt + 1];
    const baseRef = nextArg && !nextArg.startsWith('--') ? nextArg : null;
    files = baseRef
      ? gitChanged(repo, ['diff', '--name-only', `${baseRef}...HEAD`])
      : gitChanged(repo, ['diff', '--name-only', 'HEAD~1..HEAD']);
  } else if (args.includes('--files')) {
    const filesAt = args.indexOf('--files');
    for (let i = filesAt + 1; i < args.length; i++) {
      if (args[i] === '--root') { i++; continue; }
      files.push(args[i]);
    }
  }

  const notes = findAffectedDocs(repo, files);
  if (notes.length) {
    console.log('Staleness check (advisory): these changed files are cited by repo docs:');
    for (const n of notes) console.log(`  - ${n.file} -> check ${n.docs.join(', ')}`);
  }
}
