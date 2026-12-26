import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import {
  DEFAULT_TTL_MS,
  MAX_BRIEFING_LINES,
  buildIssueTree,
  getRoadmapContext,
  parseGitHubRepo,
  renderBriefing,
  writeRoadmapCache,
} from './roadmap-context.mjs';
import {
  buildRoadmapNudge,
  extractAddonKey,
  isBoundaryFile,
  matchCachedRoadmapIssues,
} from './check-stale.mjs';

const REPO_ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');

function makeTempDir(prefix) {
  return fs.mkdtempSync(path.join(os.tmpdir(), prefix));
}

test('parseGitHubRepo handles HTTPS and SSH remotes', () => {
  assert.deepEqual(parseGitHubRepo('https://github.com/BAGELCRUS/Project-Helios.git'), {
    owner: 'BAGELCRUS',
    name: 'Project-Helios',
    slug: 'BAGELCRUS/Project-Helios',
  });
  assert.deepEqual(parseGitHubRepo('git@github.com:BAGELCRUS/Project-Helios.git'), {
    owner: 'BAGELCRUS',
    name: 'Project-Helios',
    slug: 'BAGELCRUS/Project-Helios',
  });
  assert.equal(parseGitHubRepo('https://gitlab.com/group/project.git'), null);
});

test('multi-tier parent/child issue tree renders indented hierarchy within 30 lines', () => {
  const fixture = {
    repoSlug: 'BAGELCRUS/Project-Helios',
    issues: [
      { number: 1, title: 'ATHENA: GameMaster overhaul', labels: ['epic'], parent: null, subIssues: [{ number: 10, title: 'GM camera tools', state: 'OPEN' }] },
      { number: 10, title: 'GM camera tools', labels: ['camera'], parent: { number: 1, title: 'ATHENA: GameMaster overhaul', state: 'OPEN' }, subIssues: [{ number: 12, title: 'Night vision toggle', state: 'OPEN' }, { number: 13, title: 'Thermal overlay', state: 'OPEN' }] },
      { number: 12, title: 'Night vision toggle', labels: [], parent: { number: 10, title: 'GM camera tools', state: 'OPEN' }, subIssues: [] },
      { number: 13, title: 'Thermal overlay', labels: ['planned'], parent: { number: 10, title: 'GM camera tools', state: 'OPEN' }, subIssues: [] },
      { number: 11, title: 'GM local voice', labels: ['voice'], parent: { number: 1, title: 'ATHENA: GameMaster overhaul', state: 'OPEN' }, subIssues: [] },
      { number: 2, title: 'ARIES: AI Behavior and control mod', labels: ['epic'], parent: null, subIssues: [] },
      { number: 20, title: 'Sub-task under closed parent', labels: [], parent: { number: 99, title: 'Closed parent', state: 'CLOSED' }, subIssues: [] },
    ],
    branches: ['feat/ai-controls', 'fix/athena-night-vision'],
    adrs: [{ id: 'ADR-0001', area: 'Addons', status: 'Accepted', title: 'Keep shared settings in ODIN and gameplay in the owning addon' }],
    scopes: [{ id: 'SCOPE-0001', decision: 'In', area: 'ATHENA', title: 'Hear local speech at the Game Master camera' }],
  };

  const roots = buildIssueTree(fixture.issues);
  assert.deepEqual(roots.map((r) => r.number), [1, 2, 20]);
  assert.deepEqual(roots[0].children.map((c) => c.number), [10, 11]);
  assert.deepEqual(roots[0].children[0].children.map((c) => c.number), [12, 13]);

  const rendered = renderBriefing(fixture, { sourceLabel: 'fixture' });
  const lines = rendered.split('\n');
  assert.ok(lines.length <= MAX_BRIEFING_LINES, `expected <= ${MAX_BRIEFING_LINES} lines, got ${lines.length}`);
  assert.match(rendered, /^- #1 ATHENA: GameMaster overhaul \[epic\]$/m);
  assert.match(rendered, /^  - #10 GM camera tools \[camera\]$/m);
  assert.match(rendered, /^    - #12 Night vision toggle$/m);
  assert.match(rendered, /^    - #13 Thermal overlay \[planned\]$/m);
  assert.match(rendered, /^  - #11 GM local voice \[voice\]$/m);
  assert.match(rendered, /^- #20 Sub-task under closed parent \(parent #99\)$/m);
});

test('cache TTL hit, expiry, and --refresh behavior are deterministic', () => {
  const tmp = makeTempDir('helios-roadmap-cache-');
  const cachePath = path.join(tmp, 'helios-roadmap-cache.json');
  const t0 = 1_800_000_000_000;
  const fixture = {
    repoSlug: 'BAGELCRUS/Project-Helios',
    issues: [{ number: 1, title: 'ATHENA: GameMaster overhaul', labels: [], parent: null, subIssues: [] }],
    branches: ['feat/ai-controls'],
    adrs: [],
    scopes: [],
  };

  try {
    const first = getRoadmapContext({ repo: tmp, fixture, cachePath, now: t0, ttlMs: DEFAULT_TTL_MS });
    assert.equal(first.cacheHit, false);
    assert.equal(fs.existsSync(cachePath), true);

    const second = getRoadmapContext({ repo: tmp, fixture, cachePath, now: t0 + 5 * 60_000, ttlMs: DEFAULT_TTL_MS });
    assert.equal(second.cacheHit, true);
    assert.match(second.summary, /cached 5m ago/);

    const expired = getRoadmapContext({ repo: tmp, fixture, cachePath, now: t0 + DEFAULT_TTL_MS + 1000, ttlMs: DEFAULT_TTL_MS });
    assert.equal(expired.cacheHit, false);

    const refreshed = getRoadmapContext({ repo: tmp, fixture, cachePath, now: t0 + DEFAULT_TTL_MS + 2000, refresh: true, ttlMs: DEFAULT_TTL_MS });
    assert.equal(refreshed.cacheHit, false);
  } finally {
    fs.rmSync(tmp, { recursive: true, force: true });
  }
});

test('offline / missing gh and empty non-git directory degrade gracefully with exit 0 in --claude-hook mode', () => {
  const tmp = makeTempDir('helios-roadmap-empty-');
  try {
    const missingGhExec = (cmd) => {
      if (cmd === 'gh') {
        const err = new Error('spawnSync gh ENOENT');
        err.code = 'ENOENT';
        throw err;
      }
      throw new Error('not a git repo');
    };
    const res = getRoadmapContext({ repo: tmp, execCmd: missingGhExec, cachePath: null });
    assert.equal(res.cacheHit, false);
    assert.match(res.summary, /Open issues: unavailable/);
    assert.match(res.summary, /no ADRs, scopes, or unmerged remote branches found/);

    const env = { ...process.env, PATH: path.dirname(process.execPath) };
    const stdout = execFileSync(
      process.execPath,
      [path.join(REPO_ROOT, 'scripts', 'roadmap-context.mjs'), '--claude-hook', '--refresh', '--root', tmp],
      { encoding: 'utf8', env },
    );
    const parsed = JSON.parse(stdout);
    assert.equal(parsed.hookSpecificOutput.hookEventName, 'SessionStart');
    assert.match(parsed.hookSpecificOutput.additionalContext, /Open issues: unavailable/);
  } finally {
    fs.rmSync(tmp, { recursive: true, force: true });
  }
});

test('boundary file detection and cached roadmap nudge fire only on boundary files with matching issues', () => {
  const tmp = makeTempDir('helios-nudge-');
  const cachePath = path.join(tmp, 'helios-roadmap-cache.json');
  writeRoadmapCache(cachePath, {
    version: 1,
    fetchedAt: Date.now(),
    ttlMs: DEFAULT_TTL_MS,
    repoSlug: 'BAGELCRUS/Project-Helios',
    issues: [
      { number: 1, title: 'ATHENA: GameMaster overhaul', labels: [], parent: null, subIssues: [] },
      { number: 10, title: 'GM camera tools', labels: [], parent: { number: 1, title: 'ATHENA: GameMaster overhaul', state: 'OPEN' }, subIssues: [] },
      { number: 2, title: 'ARIES: AI Behavior and control mod', labels: [], parent: null, subIssues: [] },
    ],
  });

  try {
    assert.equal(extractAddonKey('Addons/ODIN Core/addon.gproj'), 'ODIN');
    assert.equal(extractAddonKey('Addons/ATHENA - Game Master overhaul/Configs/Editor/AttributeLists/Edit.conf'), 'ATHENA');
    assert.equal(isBoundaryFile(REPO_ROOT, 'Addons/ODIN Core/addon.gproj'), true);
    assert.equal(isBoundaryFile(REPO_ROOT, 'Addons/ODIN Core/Scripts/Game/ODIN_SettingsManager.c'), true);
    assert.equal(isBoundaryFile(REPO_ROOT, 'Addons/ODIN Core/Configs/System/ActionContext/EditorContext.conf'), true);
    assert.equal(isBoundaryFile(REPO_ROOT, 'Addons/ATHENA - Game Master overhaul/Configs/Editor/AttributeLists/Edit.conf'), true);
    assert.equal(isBoundaryFile(REPO_ROOT, 'Addons/ATHENA - Game Master overhaul/Scripts/Game/NewSeam.c', { toolName: 'Write', isNewFile: true }), true);
    assert.equal(isBoundaryFile(REPO_ROOT, 'Addons/ATHENA - Game Master overhaul/Scripts/Game/ATH_Init.c', { toolName: 'Edit', isNewFile: false }), false);
    assert.equal(isBoundaryFile(REPO_ROOT, 'Addons/ATHENA - Game Master overhaul/Scripts/Game/Editor/Attributes/ATH_LockVehicleEditorAttribute.c'), false);

    // Child sub-issue inherits parent addon match.
    const athenaMatches = matchCachedRoadmapIssues('ATHENA', [
      { number: 1, title: 'ATHENA: GameMaster overhaul', labels: [], parent: null },
      { number: 10, title: 'GM camera tools', labels: [], parent: { number: 1 } },
      { number: 2, title: 'ARIES: AI Behavior and control mod', labels: [], parent: null },
    ]);
    assert.deepEqual(athenaMatches.map((i) => i.number), [1, 10]);

    // ODIN boundary file prefers direct ODIN issue when present, and falls back to downstream modules otherwise.
    const odinNudge = buildRoadmapNudge(REPO_ROOT, 'Addons/ODIN Core/addon.gproj', { cachePath });
    assert.ok(odinNudge);
    assert.match(odinNudge, /Roadmap boundary \(ODIN\):/);
    assert.match(odinNudge, /#1 \(ATHENA: GameMaster overhaul\)/);
    assert.match(odinNudge, /#2 \(ARIES: AI Behavior and control mod\)/);

    const directOdinMatches = matchCachedRoadmapIssues('ODIN', [
      { number: 21, title: 'ODIN Core: Shared framework and settings foundation', labels: [], parent: null },
      { number: 1, title: 'ATHENA: GameMaster overhaul', labels: [], parent: null },
    ]);
    assert.deepEqual(directOdinMatches.map((i) => i.number), [21]);

    // Boundary file with zero matching issues in cache stays silent.
    const irisNudge = buildRoadmapNudge(REPO_ROOT, 'Addons/IRIS - Interface changes/addon.gproj', { cachePath });
    assert.equal(irisNudge, null);

    // Routine non-boundary file stays completely silent.
    const routineNudge = buildRoadmapNudge(
      REPO_ROOT,
      'Addons/ATHENA - Game Master overhaul/Scripts/Game/Editor/Attributes/ATH_LockVehicleEditorAttribute.c',
      { cachePath },
    );
    assert.equal(routineNudge, null);
  } finally {
    fs.rmSync(tmp, { recursive: true, force: true });
  }
});
