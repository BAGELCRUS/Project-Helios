// Cached SessionStart roadmap briefing for Project HELIOS.
// Collects open GitHub issues (including native parent/child sub-issue links),
// unmerged remote branches, and local ADR/scope index entries into a compact summary.
// Usage:
//   node scripts/roadmap-context.mjs [--claude-hook] [--refresh] [--root <repo>] [--fixture <json>] [--cache-file <path>]
import crypto from 'node:crypto';
import fs from 'node:fs';
import path from 'node:path';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

export const DEFAULT_TTL_MS = 15 * 60 * 1000;
export const DEFAULT_TIMEOUT_MS = 5000;
export const CACHE_FILENAME = 'helios-roadmap-cache.json';
export const MAX_BRIEFING_LINES = 30;

const GRAPHQL_ISSUES_QUERY = `query($owner:String!, $name:String!) {
  repository(owner:$owner, name:$name) {
    issues(states:OPEN, first:50, orderBy:{field:CREATED_AT, direction:ASC}) {
      nodes {
        number
        title
        labels(first:10) { nodes { name } }
        parent { number title state }
        subIssues(first:25) { nodes { number title state } }
      }
    }
  }
}`;

function defaultExec(cmd, args, { cwd, timeout = DEFAULT_TIMEOUT_MS } = {}) {
  return execFileSync(cmd, args, {
    cwd,
    encoding: 'utf8',
    timeout,
    stdio: ['ignore', 'pipe', 'pipe'],
  });
}

export function parseGitHubRepo(remoteUrl) {
  if (!remoteUrl || typeof remoteUrl !== 'string') return null;
  const trimmed = remoteUrl.trim();
  const match = trimmed.match(/github\.com[:/]([^/\s]+)\/([^/\s]+?)(?:\.git)?\/?$/i);
  if (!match) return null;
  const owner = match[1];
  const name = match[2];
  return { owner, name, slug: `${owner}/${name}` };
}

export function resolveCachePath(repo, { execCmd = defaultExec } = {}) {
  for (const flag of ['--git-common-dir', '--git-dir']) {
    try {
      const raw = execCmd('git', ['rev-parse', flag], { cwd: repo, timeout: 2000 }).trim();
      if (!raw) continue;
      const resolvedDir = path.resolve(repo, raw);
      if (fs.existsSync(resolvedDir)) {
        return path.join(resolvedDir, CACHE_FILENAME);
      }
    } catch {
      // Try next fallback or degrade gracefully outside a git repo.
    }
  }
  return null;
}

export function readRoadmapCache(cachePath) {
  if (!cachePath) return null;
  try {
    if (!fs.existsSync(cachePath)) return null;
    const parsed = JSON.parse(fs.readFileSync(cachePath, 'utf8'));
    if (!parsed || typeof parsed !== 'object' || parsed.version !== 1) return null;
    return parsed;
  } catch {
    return null;
  }
}

export function writeRoadmapCache(cachePath, payload) {
  if (!cachePath) return false;
  const dir = path.dirname(cachePath);
  const tmpPath = path.join(
    dir,
    `.${path.basename(cachePath)}.${process.pid}.${crypto.randomBytes(6).toString('hex')}.tmp`,
  );
  try {
    fs.mkdirSync(dir, { recursive: true });
    fs.writeFileSync(tmpPath, `${JSON.stringify(payload, null, 2)}\n`, 'utf8');
    fs.renameSync(tmpPath, cachePath);
    return true;
  } catch {
    try { fs.rmSync(tmpPath, { force: true }); } catch {}
    return false;
  }
}

export function isCacheFresh(cache, now = Date.now(), ttlMs = DEFAULT_TTL_MS) {
  if (!cache || typeof cache.fetchedAt !== 'number') return false;
  const effectiveTtl = typeof cache.ttlMs === 'number' ? cache.ttlMs : ttlMs;
  const age = now - cache.fetchedAt;
  return age >= 0 && age < effectiveTtl;
}

export function cacheMatchesRepo(cache, expectedSlug) {
  if (!cache || typeof cache !== 'object') return false;
  if (!expectedSlug) return true;
  if (!cache.repoSlug || typeof cache.repoSlug !== 'string') return false;
  return cache.repoSlug.toLowerCase() === expectedSlug.toLowerCase();
}

function unescapeCell(s) {
  return String(s || '').replace(/\\\|/g, '|').trim();
}

export function extractAdrIndex(markdown) {
  if (!markdown) return [];
  const text = markdown.replace(/\r\n/g, '\n');
  const indexStart = text.search(/^## Index$/m);
  const body = indexStart >= 0 ? text.slice(indexStart) : text;
  const rows = [];
  let area = '';
  for (const line of body.split('\n')) {
    const heading = line.match(/^###\s+(.+)$/);
    if (heading) {
      area = heading[1].trim();
      continue;
    }
    const row = line.match(/^\|\s*\[(ADR-\d+)\]\([^)]+\)\s*\|\s*(.+?)\s*\|\s*(.+?)\s*\|\s*(.+?)\s*\|$/);
    if (row) {
      rows.push({
        id: row[1],
        title: unescapeCell(row[2]),
        status: unescapeCell(row[3]),
        date: unescapeCell(row[4]),
        area,
      });
    }
  }
  return rows;
}

export function extractScopeIndex(markdown) {
  if (!markdown) return [];
  const text = markdown.replace(/\r\n/g, '\n');
  const rows = [];
  let decision = '';
  for (const line of text.split('\n')) {
    const heading = line.match(/^##\s+(In|Deferred|Out)\s*$/);
    if (heading) {
      decision = heading[1];
      continue;
    }
    if (!decision) continue;
    const row = line.match(/^\|\s*\[(SCOPE-\d+)\]\([^)]+\)\s*\|\s*(.+?)\s*\|\s*(.+?)\s*\|\s*(.+?)\s*\|$/);
    if (row) {
      rows.push({
        id: row[1],
        title: unescapeCell(row[2]),
        area: unescapeCell(row[3]),
        date: unescapeCell(row[4]),
        decision,
      });
    }
  }
  return rows;
}

export function readLocalDecisionIndexes(repo) {
  const readText = (rel) => {
    const full = path.join(repo, rel);
    try {
      return fs.existsSync(full) ? fs.readFileSync(full, 'utf8') : '';
    } catch {
      return '';
    }
  };
  return {
    adrs: extractAdrIndex(readText('docs/adr/README.md')),
    scopes: extractScopeIndex(readText('docs/scope/README.md')),
  };
}

export function readUnmergedRemoteBranches(repo, { execCmd = defaultExec } = {}) {
  try {
    const out = execCmd('git', ['branch', '-r', '--no-merged', 'origin/main'], { cwd: repo, timeout: 2000 });
    const seen = new Set();
    for (const rawLine of out.split(/\r?\n/)) {
      const line = rawLine.trim();
      if (!line || line.includes('->')) continue;
      if (line === 'HEAD' || line === 'origin/HEAD' || line === 'origin/main') continue;
      const clean = line.replace(/^origin\//, '');
      if (!clean || clean === 'HEAD' || clean === 'main') continue;
      seen.add(clean);
    }
    return [...seen].sort();
  } catch {
    return [];
  }
}

export function detectRepoSlug(repo, { execCmd = defaultExec } = {}) {
  try {
    const url = execCmd('git', ['remote', 'get-url', 'origin'], { cwd: repo, timeout: 2000 });
    return parseGitHubRepo(url);
  } catch {
    return null;
  }
}

function normalizeIssue(raw) {
  if (!raw || typeof raw !== 'object' || raw.number == null) return null;
  const labels = Array.isArray(raw.labels)
    ? raw.labels.map((l) => (typeof l === 'string' ? l : l?.name)).filter(Boolean)
    : Array.isArray(raw.labels?.nodes)
      ? raw.labels.nodes.map((l) => l?.name).filter(Boolean)
      : [];
  const parent = raw.parent && raw.parent.number != null
    ? {
        number: Number(raw.parent.number),
        title: String(raw.parent.title || '').trim(),
        state: String(raw.parent.state || '').toUpperCase(),
      }
    : null;
  const rawSubs = Array.isArray(raw.subIssues)
    ? raw.subIssues
    : Array.isArray(raw.subIssues?.nodes)
      ? raw.subIssues.nodes
      : [];
  const subIssues = rawSubs
    .filter((s) => s && s.number != null)
    .map((s) => ({
      number: Number(s.number),
      title: String(s.title || '').trim(),
      state: String(s.state || 'OPEN').toUpperCase(),
    }));
  return {
    number: Number(raw.number),
    title: String(raw.title || '').trim(),
    labels,
    parent,
    subIssues,
  };
}

export function fetchGitHubIssues(repo, repoInfo, { execCmd = defaultExec, timeoutMs = DEFAULT_TIMEOUT_MS } = {}) {
  if (!repoInfo) {
    return { ok: false, source: 'no-remote', issues: null };
  }
  const startedAt = Date.now();
  try {
    const raw = execCmd(
      'gh',
      [
        'api',
        'graphql',
        '-H',
        'GraphQL-Features: sub_issues',
        '-f',
        `owner=${repoInfo.owner}`,
        '-f',
        `name=${repoInfo.name}`,
        '-f',
        `query=${GRAPHQL_ISSUES_QUERY}`,
      ],
      { cwd: repo, timeout: timeoutMs },
    );
    const parsed = JSON.parse(raw);
    const nodes = parsed?.data?.repository?.issues?.nodes;
    if (Array.isArray(nodes)) {
      return {
        ok: true,
        source: 'graphql',
        issues: nodes.map(normalizeIssue).filter(Boolean),
      };
    }
  } catch (err) {
    if (err?.code === 'ENOENT' || err?.code === 'ETIMEDOUT' || err?.killed) {
      return { ok: false, source: 'offline', issues: null };
    }
  }

  const remaining = timeoutMs - (Date.now() - startedAt);
  if (remaining < 750) {
    return { ok: false, source: 'offline', issues: null };
  }

  try {
    const raw = execCmd(
      'gh',
      ['issue', 'list', '--repo', repoInfo.slug, '--state', 'open', '--limit', '50', '--json', 'number,title,labels'],
      { cwd: repo, timeout: remaining },
    );
    const parsed = JSON.parse(raw);
    if (Array.isArray(parsed)) {
      return {
        ok: true,
        source: 'gh-list',
        issues: parsed.map(normalizeIssue).filter(Boolean),
      };
    }
  } catch {
    // Degrade gracefully when offline or unauthenticated.
  }

  return { ok: false, source: 'offline', issues: null };
}

export function buildIssueTree(rawIssues) {
  if (!Array.isArray(rawIssues) || !rawIssues.length) return [];

  const byNum = new Map();
  for (const raw of rawIssues) {
    const issue = normalizeIssue(raw);
    if (!issue) continue;
    byNum.set(issue.number, { ...issue, parentNumber: issue.parent?.number ?? null, children: [] });
  }

  // Ensure open sub-issues referenced from parent.subIssues are linked even if parent field was absent.
  for (const node of [...byNum.values()]) {
    for (const sub of node.subIssues) {
      if (sub.state && sub.state !== 'OPEN') continue;
      if (sub.number === node.number) continue;
      if (!byNum.has(sub.number)) {
        byNum.set(sub.number, {
          number: sub.number,
          title: sub.title,
          labels: [],
          parent: { number: node.number, title: node.title, state: 'OPEN' },
          subIssues: [],
          parentNumber: node.number,
          children: [],
        });
      } else {
        const existing = byNum.get(sub.number);
        if (existing.parentNumber == null) existing.parentNumber = node.number;
      }
    }
  }

  const roots = [];
  for (const node of byNum.values()) {
    if (node.parentNumber != null && node.parentNumber !== node.number && byNum.has(node.parentNumber)) {
      byNum.get(node.parentNumber).children.push(node);
    } else {
      roots.push(node);
    }
  }

  const sortByNum = (a, b) => a.number - b.number;
  roots.sort(sortByNum);
  for (const node of byNum.values()) node.children.sort(sortByNum);

  // Guard against parent/child cycles so every node appears once.
  const visited = new Set();
  const markVisited = (node) => {
    if (visited.has(node.number)) return;
    visited.add(node.number);
    for (const child of node.children) markVisited(child);
  };
  for (const root of roots) markVisited(root);
  for (const node of [...byNum.values()].sort(sortByNum)) {
    if (!visited.has(node.number)) {
      roots.push(node);
      markVisited(node);
    }
  }

  return roots;
}

function truncateText(text, maxLen = 78) {
  const clean = String(text || '').replace(/\s+/g, ' ').trim();
  if (clean.length <= maxLen) return clean;
  const cut = clean.slice(0, maxLen - 3);
  const lastSpace = cut.lastIndexOf(' ');
  const trimmed = lastSpace > Math.floor((maxLen - 3) * 0.6) ? cut.slice(0, lastSpace) : cut;
  return `${trimmed.trimEnd()}...`;
}

function formatIssueLine(node, depth, { collapsedDescendants = null } = {}) {
  const indent = '  '.repeat(depth);
  const signalLabels = node.labels.filter((l) => l.toLowerCase() !== 'enhancement').slice(0, 2);
  const labelStr = signalLabels.length ? ` [${signalLabels.join(', ')}]` : '';
  const extParent = depth === 0 && node.parentNumber != null ? ` (parent #${node.parentNumber})` : '';
  let subStr = '';
  if (Array.isArray(collapsedDescendants) && collapsedDescendants.length) {
    const shown = collapsedDescendants.slice(0, 5).map((d) => `#${d.number}`).join(', ');
    const more = collapsedDescendants.length > 5 ? `, +${collapsedDescendants.length - 5}` : '';
    subStr = ` (sub: ${shown}${more})`;
  }
  const titleBudget = subStr ? 48 : 68;
  return `${indent}- #${node.number} ${truncateText(node.title, titleBudget)}${labelStr}${extParent}${subStr}`;
}

function collectDescendants(node, visited) {
  const list = [];
  const walk = (curr) => {
    for (const child of curr.children) {
      if (visited.has(child.number)) continue;
      visited.add(child.number);
      list.push(child);
      walk(child);
    }
  };
  walk(node);
  return list;
}

function formatIssueTreeWithinBudget(roots, maxIssueLines) {
  // Collect Tier-1 (depth 0) and Tier-2 (depth 1) structure plus Tier-3+ descendants per Tier-2 node.
  const seen = new Set();
  const topNodes = [];
  const tier2WithDescendants = [];
  let totalCount = 0;

  for (const root of roots) {
    if (seen.has(root.number)) continue;
    seen.add(root.number);
    totalCount++;
    const rootEntry = { node: root, depth: 0, tier2Children: [] };
    topNodes.push(rootEntry);

    for (const child of root.children) {
      if (seen.has(child.number)) continue;
      seen.add(child.number);
      totalCount++;
      const descSeen = new Set(seen);
      const descendants = collectDescendants(child, descSeen);
      for (const d of descendants) seen.add(d.number);
      totalCount += descendants.length;
      const tier2Entry = { node: child, depth: 1, descendants };
      rootEntry.tier2Children.push(tier2Entry);
      if (descendants.length) tier2WithDescendants.push(tier2Entry);
    }
  }

  // Reserve lines for every Tier-1 and Tier-2 issue first; collapse largest Tier-3+ clusters inline when over budget.
  const collapsedTier2 = new Set();
  let projectedLines = totalCount;
  if (projectedLines > maxIssueLines && tier2WithDescendants.length) {
    const candidates = [...tier2WithDescendants].sort(
      (a, b) => b.descendants.length - a.descendants.length || a.node.number - b.node.number,
    );
    for (const entry of candidates) {
      if (projectedLines <= maxIssueLines) break;
      collapsedTier2.add(entry.node.number);
      projectedLines -= entry.descendants.length;
    }
  }

  const lines = [];
  const emitSubtree = (node, depth, emitted) => {
    for (const child of node.children) {
      if (emitted.has(child.number)) continue;
      emitted.add(child.number);
      lines.push(formatIssueLine(child, depth));
      emitSubtree(child, depth + 1, emitted);
    }
  };

  const emitted = new Set();
  for (const rootEntry of topNodes) {
    if (emitted.has(rootEntry.node.number)) continue;
    emitted.add(rootEntry.node.number);
    lines.push(formatIssueLine(rootEntry.node, 0));

    for (const tier2Entry of rootEntry.tier2Children) {
      if (emitted.has(tier2Entry.node.number)) continue;
      emitted.add(tier2Entry.node.number);
      if (collapsedTier2.has(tier2Entry.node.number)) {
        lines.push(formatIssueLine(tier2Entry.node, 1, { collapsedDescendants: tier2Entry.descendants }));
        for (const d of tier2Entry.descendants) emitted.add(d.number);
      } else {
        lines.push(formatIssueLine(tier2Entry.node, 1));
        emitSubtree(tier2Entry.node, 2, emitted);
      }
    }
  }

  if (lines.length <= maxIssueLines) {
    return { totalCount, lines };
  }

  // Extreme fallback when even Tier-1 + Tier-2 alone exceed maxIssueLines: keep all Tier-1 roots before truncating Tier-2.
  const tier1Only = lines.filter((line) => !line.startsWith('  '));
  if (tier1Only.length < maxIssueLines) {
    const kept = lines.slice(0, maxIssueLines - 1);
    kept.push(`  ... (+${lines.length - (maxIssueLines - 1)} more open issues)`);
    return { totalCount, lines: kept };
  }
  const kept = tier1Only.slice(0, maxIssueLines - 1);
  kept.push(`  ... (+${totalCount - (maxIssueLines - 1)} more open issues)`);
  return { totalCount, lines: kept };
}

function formatAgeMinutes(ageMs) {
  if (ageMs < 60_000) return '<1m ago';
  return `${Math.round(ageMs / 60_000)}m ago`;
}

export function renderBriefing(data, { sourceLabel = 'live', maxLines = MAX_BRIEFING_LINES } = {}) {
  const lines = [];
  const titlePrefix = data.repoSlug ? `${data.repoSlug} roadmap` : 'Roadmap briefing';
  lines.push(`${titlePrefix} (${sourceLabel})`);

  const branches = Array.isArray(data.branches) ? data.branches : [];
  const adrs = Array.isArray(data.adrs)
    ? [...data.adrs].sort((a, b) => String(a.id).localeCompare(String(b.id)))
    : [];
  const scopes = Array.isArray(data.scopes)
    ? [...data.scopes].sort((a, b) => String(a.id).localeCompare(String(b.id)))
    : [];

  // Reserve lines for header, optional branches/ADRs/scopes summary lines, and footer.
  const reservedTailLines = (branches.length ? 1 : 0) + (adrs.length ? 1 : 0) + (scopes.length ? 1 : 0) + 1;
  const maxIssueLines = Math.max(4, maxLines - 2 - reservedTailLines);

  // Open issues (multi-tier parent/child tree, preserving Tier-1 & Tier-2 before Tier-3+)
  if (data.issues === null) {
    lines.push('Open issues: unavailable (gh offline or unauthenticated)');
  } else if (!data.issues.length) {
    lines.push('Open issues: none');
  } else {
    const { totalCount, lines: issueLines } = formatIssueTreeWithinBudget(buildIssueTree(data.issues), maxIssueLines);
    lines.push(`Open issues (${totalCount}):`);
    lines.push(...issueLines);
  }

  // Active unmerged remote branches
  if (branches.length) {
    const shown = branches.slice(0, 6);
    const suffix = branches.length > shown.length ? ` (+${branches.length - shown.length} more)` : '';
    lines.push(`Active branches (${branches.length} unmerged): ${shown.join(', ')}${suffix}`);
  }

  // ADRs (compact single line)
  if (adrs.length) {
    const shown = adrs.slice(0, 6).map((r) => `${r.id} (${truncateText(r.title, 42)})`);
    const suffix = adrs.length > shown.length ? ` (+${adrs.length - shown.length} more)` : '';
    lines.push(`ADRs (${adrs.length}): ${shown.join('; ')}${suffix}`);
  }

  // Scope records (compact single line)
  if (scopes.length) {
    const shown = scopes.slice(0, 6).map((s) => `${s.id} [${s.decision}/${s.area}] ${truncateText(s.title, 36)}`);
    const suffix = scopes.length > shown.length ? ` (+${scopes.length - shown.length} more)` : '';
    lines.push(`Scopes (${scopes.length}): ${shown.join('; ')}${suffix}`);
  }

  if (!branches.length && !adrs.length && !scopes.length && (!data.issues || !data.issues.length)) {
    lines.push('Local records: no ADRs, scopes, or unmerged remote branches found.');
  } else {
    lines.push('Check matching roadmap issues and neighbor modules (such as ODIN Core) before changing shared seams.');
  }

  if (lines.length > maxLines) {
    const trimmed = lines.slice(0, maxLines - 1);
    trimmed.push(`... (+${lines.length - (maxLines - 1)} more lines)`);
    return trimmed.join('\n');
  }
  return lines.join('\n');
}

export function getRoadmapContext({
  repo = process.cwd(),
  refresh = false,
  fixture = null,
  cachePath = undefined,
  ttlMs = DEFAULT_TTL_MS,
  timeoutMs = DEFAULT_TIMEOUT_MS,
  now = Date.now(),
  execCmd = defaultExec,
} = {}) {
  const root = path.resolve(repo);
  const usingFixture = Boolean(fixture && typeof fixture === 'object');
  const resolvedCachePath = cachePath !== undefined
    ? cachePath
    : usingFixture
      ? null
      : resolveCachePath(root, { execCmd });

  // Always load local worktree state fresh so sibling worktrees never leak ADRs, scopes, or branches.
  const localIndexes = readLocalDecisionIndexes(root);
  const localBranches = usingFixture
    ? (Array.isArray(fixture.branches) ? fixture.branches : [])
    : readUnmergedRemoteBranches(root, { execCmd });
  const localAdrs = usingFixture && Array.isArray(fixture.adrs) ? fixture.adrs : localIndexes.adrs;
  const localScopes = usingFixture && Array.isArray(fixture.scopes) ? fixture.scopes : localIndexes.scopes;
  const repoInfo = usingFixture
    ? (fixture.repoSlug ? { slug: fixture.repoSlug } : null)
    : detectRepoSlug(root, { execCmd });
  const expectedSlug = repoInfo?.slug ?? null;

  const existingCache = readRoadmapCache(resolvedCachePath);
  const matchingCache = cacheMatchesRepo(existingCache, expectedSlug) ? existingCache : null;

  if (!refresh && isCacheFresh(matchingCache, now, ttlMs)) {
    const data = {
      version: 1,
      fetchedAt: matchingCache.fetchedAt,
      ttlMs: matchingCache.ttlMs ?? ttlMs,
      repoSlug: matchingCache.repoSlug ?? expectedSlug,
      issuesSource: matchingCache.issuesSource ?? 'cache',
      issues: Array.isArray(matchingCache.issues) ? matchingCache.issues : [],
      branches: localBranches,
      adrs: localAdrs,
      scopes: localScopes,
    };
    const ageLabel = `cached ${formatAgeMinutes(now - matchingCache.fetchedAt)}`;
    const summary = renderBriefing(data, { sourceLabel: ageLabel });
    return {
      cacheHit: true,
      cachePath: resolvedCachePath,
      data,
      summary,
    };
  }

  let issuesPayload;
  let sourceLabel;
  let shouldWriteCache = false;

  if (usingFixture) {
    issuesPayload = {
      version: 1,
      fetchedAt: now,
      ttlMs,
      repoSlug: expectedSlug,
      issuesSource: fixture.issuesSource ?? (fixture.issues === null ? 'offline' : 'fixture'),
      issues: fixture.issues === null ? null : (fixture.issues ?? []).map(normalizeIssue).filter(Boolean),
    };
    sourceLabel = issuesPayload.issues === null ? 'offline - local only' : 'fixture';
    shouldWriteCache = Boolean(resolvedCachePath && issuesPayload.issues !== null);
  } else {
    const issueResult = fetchGitHubIssues(root, repoInfo, { execCmd, timeoutMs });
    const fallbackIssues = !issueResult.ok && Array.isArray(matchingCache?.issues)
      ? matchingCache.issues
      : issueResult.issues;

    issuesPayload = {
      version: 1,
      fetchedAt: issueResult.ok ? now : (matchingCache?.fetchedAt ?? now),
      ttlMs,
      repoSlug: expectedSlug ?? matchingCache?.repoSlug ?? null,
      issuesSource: issueResult.ok ? issueResult.source : (fallbackIssues ? 'stale-cache' : issueResult.source),
      issues: fallbackIssues,
    };

    if (issueResult.ok) {
      sourceLabel = 'live';
      shouldWriteCache = Boolean(resolvedCachePath);
    } else if (fallbackIssues) {
      sourceLabel = 'stale cache - gh offline';
      shouldWriteCache = false;
    } else {
      sourceLabel = 'offline - local only';
      shouldWriteCache = false;
    }
  }

  // Persist only the remote GitHub issues payload (keyed by repoSlug) in the shared git-common-dir cache.
  if (shouldWriteCache) {
    writeRoadmapCache(resolvedCachePath, issuesPayload);
  }

  const data = {
    ...issuesPayload,
    branches: localBranches,
    adrs: localAdrs,
    scopes: localScopes,
  };
  const summary = renderBriefing(data, { sourceLabel });

  return {
    cacheHit: false,
    cachePath: resolvedCachePath,
    data,
    summary,
  };
}

function parseArgs(argv) {
  const out = {
    claudeHook: false,
    refresh: false,
    root: process.env.CLAUDE_PROJECT_DIR || process.cwd(),
    fixturePath: null,
    cacheFile: undefined,
  };
  for (let i = 0; i < argv.length; i++) {
    const arg = argv[i];
    if (arg === '--claude-hook') out.claudeHook = true;
    else if (arg === '--refresh') out.refresh = true;
    else if (arg === '--root' && argv[i + 1]) out.root = argv[++i];
    else if (arg === '--fixture' && argv[i + 1]) out.fixturePath = argv[++i];
    else if (arg === '--cache-file' && argv[i + 1]) out.cacheFile = argv[++i];
  }
  return out;
}

function main() {
  const opts = parseArgs(process.argv.slice(2));
  try {
    let fixture = null;
    if (opts.fixturePath) {
      const fullFixture = path.resolve(opts.fixturePath);
      fixture = JSON.parse(fs.readFileSync(fullFixture, 'utf8'));
    }
    const result = getRoadmapContext({
      repo: opts.root,
      refresh: opts.refresh,
      fixture,
      cachePath: opts.cacheFile !== undefined ? path.resolve(opts.cacheFile) : undefined,
      now: typeof fixture?.now === 'number' ? fixture.now : Date.now(),
    });

    if (opts.claudeHook) {
      process.stdout.write(JSON.stringify({
        hookSpecificOutput: {
          hookEventName: 'SessionStart',
          additionalContext: result.summary,
        },
      }));
    } else {
      console.log(result.summary);
    }
  } catch (err) {
    if (opts.claudeHook) {
      process.exit(0);
    }
    console.error(err?.message || String(err));
    process.exit(1);
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  main();
}
