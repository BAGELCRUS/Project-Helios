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
import { fileURLToPath } from 'node:url';
import { extractLocalTargets, runDecisionIndex } from './decision-index.mjs';
import {
  DEFAULT_TTL_MS,
  cacheMatchesRepo,
  detectRepoSlug,
  isCacheFresh,
  readRoadmapCache,
  resolveCachePath,
} from './roadmap-context.mjs';

const toPosix = (p) => p.split(path.sep).join('/');
const isDoc = (rel) => /^(docs\/(adr|scope)\/|README\.md$|AGENTS\.md$|CLAUDE\.md$|\.agents\/skills\/helios-addon\/SKILL\.md$|tests\/gm-voice\/README\.md$)/.test(rel);

const ADDON_PATTERNS = {
  ODIN: /\bodin\b/i,
  ATHENA: /\bathena\b/i,
  IRIS: /\biris\b/i,
  ATLAS: /\batlas\b/i,
  APOLLO: /\bapollo\b/i,
  ARES: /\b(?:ares|aries)\b/i,
  HEPHAESTUS: /\bhephaestus\b/i,
};

const STATIC_BOUNDARY_PATTERNS = [
  /^Addons\/[^/]+\/addon\.gproj$/i,
  /^Addons\/[^/]+\/Configs\/Editor\/AttributeLists\/Edit\.conf$/i,
  /^Addons\/[^/]+\/Configs\/Editor\/ActionLists\/Toolbar\/SharedToolbar\.conf$/i,
  /^Addons\/[^/]+\/Configs\/Editor\/PlaceableEntities\/Systems\/Systems\.conf$/i,
  /^Addons\/[^/]+\/Configs\/System\/ActionContext\/[^/]+\.conf$/i,
  /^Addons\/[^/]+\/Configs\/System\/keyBindingMenu\.conf$/i,
  /^Addons\/[^/]+\/(?:.*\/)?ODIN_SettingsManager\.c$/i,
  /^Addons\/[^/]+\/Scripts\/Game\/(?:ATH_Init|ATLAS_Init)\.c$/i,
];

const TOP_BOUNDARY_NEW_FILE_PATTERN = /^Addons\/[^/]+\/(?:Scripts\/Game\/[^/]+\.c|Configs\/(?:[^/]+\/)?[^/]+\.conf)$/i;

export function extractAddonKey(rel) {
  const match = toPosix(rel).match(/^Addons\/([^/]+)\//i);
  if (!match) return null;
  const folder = match[1];
  for (const [key, pattern] of Object.entries(ADDON_PATTERNS)) {
    if (pattern.test(folder)) return key;
  }
  return null;
}

function isUntrackedInHead(repo, rel) {
  try {
    const out = execFileSync('git', ['ls-tree', '-r', '--name-only', 'HEAD', '--', 'Addons'], {
      cwd: repo,
      encoding: 'utf8',
      timeout: 2000,
      stdio: ['ignore', 'pipe', 'ignore'],
    });
    const caseInsensitive = process.platform === 'win32' || process.platform === 'darwin';
    const target = caseInsensitive ? rel.toLowerCase() : rel;
    for (const line of out.split(/\r?\n/)) {
      const entry = line.trim();
      if (!entry) continue;
      if ((caseInsensitive ? entry.toLowerCase() : entry) === target) return false;
    }
    return true;
  } catch {
    return false;
  }
}

export function resolveHookRepoRoot(payload, fallbackRepo) {
  const hookCwd = typeof payload?.cwd === 'string' && payload.cwd.trim()
    ? path.resolve(payload.cwd.trim())
    : null;
  if (!hookCwd) return path.resolve(fallbackRepo);
  try {
    const top = execFileSync('git', ['rev-parse', '--show-toplevel'], {
      cwd: hookCwd,
      encoding: 'utf8',
      timeout: 2000,
      stdio: ['ignore', 'pipe', 'ignore'],
    }).trim();
    if (top) return path.resolve(top);
  } catch {
    // Fall back to payload.cwd directly when outside a git checkout.
  }
  return hookCwd;
}

export function isBoundaryFile(repo, rel, { toolName = '', isNewFile = null } = {}) {
  const normalized = toPosix(rel).replace(/^\.\//, '');
  if (STATIC_BOUNDARY_PATTERNS.some((pattern) => pattern.test(normalized))) {
    return true;
  }
  if (TOP_BOUNDARY_NEW_FILE_PATTERN.test(normalized)) {
    if (typeof isNewFile === 'boolean') return isNewFile;
    if (toolName === 'Edit') return false;
    return isUntrackedInHead(repo, normalized);
  }
  return false;
}

export function matchCachedRoadmapIssues(addonKey, issues) {
  if (!addonKey || !Array.isArray(issues) || !issues.length) return [];
  const byNum = new Map();
  for (const issue of issues) {
    if (issue && issue.number != null) byNum.set(Number(issue.number), issue);
  }

  const matchesPattern = (issue, pattern, seen = new Set()) => {
    if (!issue || seen.has(issue.number)) return false;
    seen.add(issue.number);
    const labelText = Array.isArray(issue.labels)
      ? issue.labels.map((l) => (typeof l === 'string' ? l : l?.name)).filter(Boolean).join(' ')
      : '';
    if (pattern.test(`${issue.title || ''} ${labelText}`)) return true;
    const parentNum = issue.parent?.number;
    if (parentNum != null && byNum.has(Number(parentNum))) {
      return matchesPattern(byNum.get(Number(parentNum)), pattern, seen);
    }
    return false;
  };

  if (addonKey === 'ODIN') {
    const direct = issues.filter((issue) => matchesPattern(issue, ADDON_PATTERNS.ODIN));
    if (direct.length) return direct;
    const anyModule = /\b(?:athena|iris|atlas|apollo|ares|aries|hephaestus)\b/i;
    return issues.filter((issue) => matchesPattern(issue, anyModule));
  }

  const pattern = ADDON_PATTERNS[addonKey];
  if (!pattern) return [];
  return issues.filter((issue) => matchesPattern(issue, pattern));
}

export function buildRoadmapNudge(
  repo,
  rel,
  { toolName = '', cachePath = undefined, isNewFile = null, now = Date.now(), ttlMs = DEFAULT_TTL_MS } = {},
) {
  if (!isBoundaryFile(repo, rel, { toolName, isNewFile })) return null;
  const addonKey = extractAddonKey(rel);
  if (!addonKey) return null;

  const resolvedCache = cachePath !== undefined ? cachePath : resolveCachePath(repo);
  const cache = readRoadmapCache(resolvedCache);
  if (!cache || typeof cache.fetchedAt !== 'number' || !Array.isArray(cache.issues) || !cache.issues.length) {
    return null;
  }

  const repoInfo = detectRepoSlug(repo);
  if (repoInfo?.slug && !cacheMatchesRepo(cache, repoInfo.slug)) {
    return null;
  }

  const matches = matchCachedRoadmapIssues(addonKey, cache.issues);
  if (!matches.length) return null;

  const shown = matches.slice(0, 5).map((issue) => `#${issue.number} (${issue.title})`).join(', ');
  const extra = matches.length > 5 ? `, +${matches.length - 5} more` : '';
  if (!isCacheFresh(cache, now, ttlMs)) {
    return `Roadmap boundary (${addonKey}, stale cache): cached issues ${shown}${extra}. Refresh with \`node scripts/roadmap-context.mjs --refresh\` before changing this seam.`;
  }
  return `Roadmap boundary (${addonKey}): open issues ${shown}${extra}. Check forward compatibility before changing this seam.`;
}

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

function runClaudeHook(fallbackRepo, { cachePath = undefined } = {}) {
  let input = '';
  process.stdin.on('data', (chunk) => { input += chunk; });
  process.stdin.on('end', () => {
    let payload = null;
    try { payload = JSON.parse(input); } catch { return; }
    const filePath = payload?.tool_input?.file_path ?? '';
    const toolName = payload?.tool_name ?? '';
    if (!filePath) return;

    const repo = resolveHookRepoRoot(payload, fallbackRepo);
    const resolveBase = typeof payload?.cwd === 'string' && payload.cwd.trim() ? payload.cwd.trim() : repo;
    const absFilePath = path.resolve(resolveBase, filePath);

    let isNewFile = null;
    if (toolName === 'Write' && typeof payload?.tool_response?.type === 'string') {
      isNewFile = payload.tool_response.type === 'create';
    } else if (toolName === 'Edit') {
      isNewFile = false;
    }

    const messages = [];
    const memoryFolder = /[\\/]\.claude[\\/]projects[\\/][^\\/]*helios[^\\/]*[\\/]memory[\\/]/i;
    if (memoryFolder.test(filePath) && !/[\\/]MEMORY\.md$/i.test(filePath)) {
      messages.push(
        'Project decisions belong in the repo (docs/adr/, docs/scope/, or AGENTS.md), not in agent memory. ' +
        'Keep only machine-local or session facts in memory.'
      );
    }

    const rel = toPosix(path.relative(repo, absFilePath));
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
        const roadmapNudge = buildRoadmapNudge(repo, rel, { toolName, cachePath, isNewFile });
        if (roadmapNudge) messages.push(roadmapNudge);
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

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  const rootAt = args.indexOf('--root');
  const cacheAt = args.indexOf('--cache-file');
  const repo = path.resolve(rootAt >= 0 ? args[rootAt + 1] : (process.env.CLAUDE_PROJECT_DIR || process.cwd()));
  const cachePath = cacheAt >= 0 && args[cacheAt + 1] ? path.resolve(args[cacheAt + 1]) : undefined;

  if (args.includes('--claude-hook')) {
    runClaudeHook(repo, { cachePath });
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
        if (args[i] === '--root' || args[i] === '--cache-file') { i++; continue; }
        files.push(args[i]);
      }
    }

    const notes = findAffectedDocs(repo, files);
    if (notes.length) {
      console.log('Staleness check (advisory): these changed files are cited by repo docs:');
      for (const n of notes) console.log(`  - ${n.file} -> check ${n.docs.join(', ')}`);
    }
  }
}
