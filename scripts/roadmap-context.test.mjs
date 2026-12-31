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
  readRoadmapCache,
  renderBriefing,
  writeRoadmapCache,
} from './roadmap-context.mjs';
import {
  buildRoadmapNudge,
  extractAddonKey,
  isBoundaryFile,
  matchCachedRoadmapIssues,
  resolveHookRepoRoot,
} from './check-stale.mjs';

const REPO_ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');

function makeTempDir(prefix) {
  return fs.mkdtempSync(path.join(os.tmpdir(), prefix));
}

function cleanGitEnv(overrides = {}) {
  const env = {};
  for (const [key, value] of Object.entries(process.env)) {
    if (!/^GIT_/i.test(key)) env[key] = value;
  }
  return { ...env, ...overrides };
}

function findExecutableDir(cmd) {
  const pathEntries = (process.env.PATH || '').split(path.delimiter).filter(Boolean);
  const exts = process.platform === 'win32' ? ['.exe', '.cmd', '.bat', ''] : [''];
  for (const dir of pathEntries) {
    for (const ext of exts) {
      if (fs.existsSync(path.join(dir, `${cmd}${ext}`))) return dir;
    }
  }
  return null;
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

test('overflow reserves every Tier-1 and Tier-2 issue before Tier-3 descendants (#25 APOLLO never truncated)', () => {
  const issues = [
    { number: 19, title: 'Project HELIOS roadmap', labels: ['enhancement'], parent: null, subIssues: [] },
    { number: 1, title: 'ATHENA: GameMaster overhaul', labels: [], parent: { number: 19 }, subIssues: [] },
    { number: 26, title: 'ATHENA: AI group controls', labels: [], parent: { number: 1 }, subIssues: [] },
    { number: 27, title: 'ATHENA: Dedicated GM VON', labels: [], parent: { number: 1 }, subIssues: [] },
    { number: 28, title: 'ATHENA: Sound module', labels: [], parent: { number: 1 }, subIssues: [] },
    { number: 29, title: 'ATHENA: Grass Cutter module', labels: [], parent: { number: 1 }, subIssues: [] },
    { number: 30, title: 'ATHENA: Prefab Deleter module', labels: [], parent: { number: 1 }, subIssues: [] },
    { number: 2, title: 'ARIES: AI Behavior and control mod', labels: [], parent: { number: 19 }, subIssues: [] },
    { number: 39, title: 'ARES: Addon scaffold', labels: [], parent: { number: 2 }, subIssues: [] },
    { number: 40, title: 'ARES: Core AI behavior', labels: [], parent: { number: 2 }, subIssues: [] },
    { number: 20, title: 'Compatibility and stabilization', labels: ['bug'], parent: { number: 19 }, subIssues: [] },
    { number: 21, title: 'ODIN Core: Shared framework', labels: [], parent: { number: 19 }, subIssues: [] },
    { number: 32, title: 'ODIN Core: Module loader', labels: [], parent: { number: 21 }, subIssues: [] },
    { number: 33, title: 'ODIN Core: Shared settings', labels: [], parent: { number: 21 }, subIssues: [] },
    { number: 34, title: 'ODIN Core: Permission system', labels: [], parent: { number: 21 }, subIssues: [] },
    { number: 35, title: 'ODIN Core: Public framework APIs', labels: [], parent: { number: 21 }, subIssues: [] },
    { number: 22, title: 'IRIS: Interface changes', labels: [], parent: { number: 19 }, subIssues: [] },
    { number: 23, title: 'ATLAS: Map improvements', labels: [], parent: { number: 19 }, subIssues: [] },
    { number: 31, title: 'ATLAS: Map tooltip toggle', labels: [], parent: { number: 23 }, subIssues: [] },
    { number: 24, title: 'HEPHAESTUS: Loadout and inventory editor', labels: [], parent: { number: 19 }, subIssues: [] },
    { number: 36, title: 'HEPHAESTUS: Player loadout editor', labels: [], parent: { number: 24 }, subIssues: [] },
    { number: 37, title: 'HEPHAESTUS: Live GM inventory editor', labels: [], parent: { number: 24 }, subIssues: [] },
    { number: 38, title: 'HEPHAESTUS: Admin loadout tools', labels: [], parent: { number: 24 }, subIssues: [] },
    { number: 25, title: 'APOLLO: Medical system', labels: [], parent: { number: 19 }, subIssues: [] },
    { number: 41, title: 'APOLLO: Trauma state model', labels: [], parent: { number: 25 }, subIssues: [] },
    { number: 42, title: 'APOLLO: Field treatment actions', labels: [], parent: { number: 25 }, subIssues: [] },
  ];

  const rendered = renderBriefing(
    {
      repoSlug: 'BAGELCRUS/Project-Helios',
      issues,
      branches: ['feat/ai-controls', 'fix/odin-module-menu'],
      adrs: [{ id: 'ADR-0001', title: 'Keep shared settings in ODIN' }],
      scopes: [{ id: 'SCOPE-0001', decision: 'In', area: 'ATHENA', title: 'Hear local speech' }],
    },
    { sourceLabel: 'live' },
  );
  const lines = rendered.split('\n');
  assert.ok(lines.length <= MAX_BRIEFING_LINES, `expected <= ${MAX_BRIEFING_LINES} lines, got ${lines.length}`);

  // Every Tier-1 (#19) and Tier-2 (#1, #2, #20..#25) issue must be preserved.
  for (const num of [19, 1, 2, 20, 21, 22, 23, 24, 25]) {
    assert.match(rendered, new RegExp(`#${num}\\b`), `expected Tier-1/2 issue #${num} in briefing`);
  }
  // Largest Tier-3 cluster (#1 ATHENA) collapses inline rather than truncating #25 APOLLO.
  assert.match(rendered, /#1 ATHENA: GameMaster overhaul \(sub: #26, #27, #28, #29, #30\)/);
  assert.match(rendered, /#25 APOLLO: Medical system/);
});

test('cache TTL hit, expiry, atomic write, and worktree isolation (local ADRs/scopes/branches never leak)', () => {
  const worktreeA = makeTempDir('helios-wt-a-');
  const worktreeB = makeTempDir('helios-wt-b-');
  const sharedGitDir = makeTempDir('helios-common-git-');
  const cachePath = path.join(sharedGitDir, 'helios-roadmap-cache.json');
  const t0 = 1_800_000_000_000;

  try {
    fs.mkdirSync(path.join(worktreeA, 'docs', 'adr'), { recursive: true });
    fs.writeFileSync(
      path.join(worktreeA, 'docs', 'adr', 'README.md'),
      '## Index\n\n### Addons\n\n| ADR | Decision | Status | Date |\n| --- | --- | --- | --- |\n| [ADR-0001](0001.md) | Worktree A local ADR | Accepted | 2026-12-26 |\n',
    );
    fs.mkdirSync(path.join(worktreeB, 'docs', 'adr'), { recursive: true });
    fs.writeFileSync(
      path.join(worktreeB, 'docs', 'adr', 'README.md'),
      '## Index\n\n### Addons\n\n| ADR | Decision | Status | Date |\n| --- | --- | --- | --- |\n| [ADR-0099](0099.md) | Worktree B local ADR | Proposed | 2026-12-27 |\n',
    );

    const fixtureA = {
      repoSlug: 'BAGELCRUS/Project-Helios',
      issues: [{ number: 1, title: 'ATHENA: GameMaster overhaul', labels: [], parent: null, subIssues: [] }],
      branches: ['branch-only-in-a'],
    };
    const first = getRoadmapContext({ repo: worktreeA, fixture: fixtureA, cachePath, now: t0, ttlMs: DEFAULT_TTL_MS });
    assert.equal(first.cacheHit, false);
    assert.match(first.summary, /ADR-0001/);

    // Atomic write leaves no stray temporary files and stores ONLY remote issue payload.
    const cacheDirFiles = fs.readdirSync(sharedGitDir);
    assert.deepEqual(cacheDirFiles, ['helios-roadmap-cache.json']);
    const persisted = readRoadmapCache(cachePath);
    assert.equal(persisted.repoSlug, 'BAGELCRUS/Project-Helios');
    assert.equal('adrs' in persisted, false);
    assert.equal('scopes' in persisted, false);
    assert.equal('branches' in persisted, false);
    assert.equal('summary' in persisted, false);

    // Cache hit from sibling worktree B loads B's local ADRs instead of leaking A's.
    const second = getRoadmapContext({
      repo: worktreeB,
      fixture: { repoSlug: 'BAGELCRUS/Project-Helios', issues: [], branches: ['branch-only-in-b'] },
      cachePath,
      now: t0 + 5 * 60_000,
      ttlMs: DEFAULT_TTL_MS,
    });
    assert.equal(second.cacheHit, true);
    assert.match(second.summary, /cached 5m ago/);
    assert.match(second.summary, /ADR-0099/);
    assert.doesNotMatch(second.summary, /ADR-0001/);
    assert.match(second.summary, /branch-only-in-b/);
    assert.doesNotMatch(second.summary, /branch-only-in-a/);

    // Repo slug mismatch misses cache.
    const wrongSlug = getRoadmapContext({
      repo: worktreeB,
      fixture: { repoSlug: 'OTHER/Repo', issues: [{ number: 5, title: 'Other issue' }], branches: [] },
      cachePath,
      now: t0 + 6 * 60_000,
      ttlMs: DEFAULT_TTL_MS,
    });
    assert.equal(wrongSlug.cacheHit, false);
    assert.match(wrongSlug.summary, /#5 Other issue/);

    // Expiry and --refresh bypass cache.
    const expired = getRoadmapContext({ repo: worktreeA, fixture: fixtureA, cachePath, now: t0 + DEFAULT_TTL_MS + 1000, ttlMs: DEFAULT_TTL_MS });
    assert.equal(expired.cacheHit, false);
    const refreshed = getRoadmapContext({ repo: worktreeA, fixture: fixtureA, cachePath, now: t0 + DEFAULT_TTL_MS + 2000, refresh: true, ttlMs: DEFAULT_TTL_MS });
    assert.equal(refreshed.cacheHit, false);
  } finally {
    fs.rmSync(worktreeA, { recursive: true, force: true });
    fs.rmSync(worktreeB, { recursive: true, force: true });
    fs.rmSync(sharedGitDir, { recursive: true, force: true });
  }
});

test('missing gh with a real GitHub remote reaches gh execution path and degrades gracefully with exit 0', () => {
  const tmpRepo = makeTempDir('helios-roadmap-nogh-');
  try {
    // 1. Unit stub test: git returns a valid GitHub origin remote, so gh is actually invoked and fails with ENOENT.
    let ghCalled = false;
    const missingGhExec = (cmd, args) => {
      if (cmd === 'git' && args[0] === 'remote' && args[1] === 'get-url') {
        return 'https://github.com/BAGELCRUS/Project-Helios.git\n';
      }
      if (cmd === 'gh') {
        ghCalled = true;
        const err = new Error('spawnSync gh ENOENT');
        err.code = 'ENOENT';
        throw err;
      }
      throw new Error(`unexpected command: ${cmd} ${args.join(' ')}`);
    };
    const res = getRoadmapContext({ repo: tmpRepo, execCmd: missingGhExec, cachePath: null });
    assert.equal(ghCalled, true, 'expected missing-gh test to invoke gh after resolving origin remote');
    assert.equal(res.cacheHit, false);
    assert.equal(res.data.repoSlug, 'BAGELCRUS/Project-Helios');
    assert.equal(res.data.issuesSource, 'offline');
    assert.match(res.summary, /BAGELCRUS\/Project-Helios roadmap \(offline - local only\)/);
    assert.match(res.summary, /Open issues: unavailable/);

    // 2. Subprocess test: real git repo with GitHub origin remote, PATH has node + git (no gh).
    execFileSync('git', ['init'], { cwd: tmpRepo, env: cleanGitEnv(), stdio: 'ignore' });
    execFileSync('git', ['remote', 'add', 'origin', 'https://github.com/BAGELCRUS/Project-Helios.git'], { cwd: tmpRepo, env: cleanGitEnv(), stdio: 'ignore' });

    const nodeDir = path.dirname(process.execPath);
    const gitDir = findExecutableDir('git');
    const restrictedPath = [nodeDir, ...(gitDir && gitDir !== nodeDir ? [gitDir] : [])].join(path.delimiter);
    const stdout = execFileSync(
      process.execPath,
      [path.join(REPO_ROOT, 'scripts', 'roadmap-context.mjs'), '--claude-hook', '--refresh', '--root', tmpRepo],
      { encoding: 'utf8', env: cleanGitEnv({ PATH: restrictedPath }) },
    );
    const parsed = JSON.parse(stdout);
    assert.equal(parsed.hookSpecificOutput.hookEventName, 'SessionStart');
    assert.match(parsed.hookSpecificOutput.additionalContext, /BAGELCRUS\/Project-Helios roadmap \(offline - local only\)/);
    assert.match(parsed.hookSpecificOutput.additionalContext, /Open issues: unavailable/);
  } finally {
    fs.rmSync(tmpRepo, { recursive: true, force: true });
  }
});

test('boundary file detection, stale cache check, payload cwd, and Write create/update detection', () => {
  const tmp = makeTempDir('helios-nudge-');
  const cachePath = path.join(tmp, 'helios-roadmap-cache.json');
  const t0 = 1_800_000_000_000;
  writeRoadmapCache(cachePath, {
    version: 1,
    fetchedAt: t0,
    ttlMs: DEFAULT_TTL_MS,
    repoSlug: 'BAGELCRUS/Project-Helios',
    issues: [
      { number: 1, title: 'ATHENA: GameMaster overhaul', labels: [], parent: null, subIssues: [] },
      { number: 10, title: 'GM camera tools', labels: [], parent: { number: 1, title: 'ATHENA: GameMaster overhaul', state: 'OPEN' }, subIssues: [] },
      { number: 2, title: 'ARIES: AI Behavior and control mod', labels: [], parent: null, subIssues: [] },
      { number: 23, title: 'ATLAS: Map improvements', labels: [], parent: null, subIssues: [] },
    ],
  });

  try {
    assert.equal(extractAddonKey('Addons/ODIN Core/addon.gproj'), 'ODIN');
    assert.equal(extractAddonKey('Addons/ATHENA - Game Master overhaul/Configs/Editor/AttributeLists/Edit.conf'), 'ATHENA');

    // All explicit architectural boundary files match.
    for (const boundaryRel of [
      'Addons/ODIN Core/addon.gproj',
      'Addons/ODIN Core/Scripts/Game/ODIN_SettingsManager.c',
      'Addons/ODIN Core/Configs/System/ActionContext/EditorContext.conf',
      'Addons/ODIN Core/Configs/System/keyBindingMenu.conf',
      'Addons/ATHENA - Game Master overhaul/Configs/Editor/AttributeLists/Edit.conf',
      'Addons/ATHENA - Game Master overhaul/Configs/Editor/ActionLists/Toolbar/SharedToolbar.conf',
      'Addons/ATHENA - Game Master overhaul/Configs/Editor/PlaceableEntities/Systems/Systems.conf',
      'Addons/ATHENA - Game Master overhaul/Scripts/Game/ATH_Init.c',
      'Addons/ATLAS - Map Improvements/Scripts/Game/ATLAS_Init.c',
    ]) {
      assert.equal(isBoundaryFile(REPO_ROOT, boundaryRel), true, `expected boundary file: ${boundaryRel}`);
    }

    // Dynamic top-boundary new file vs existing file edit vs deep routine file.
    assert.equal(isBoundaryFile(REPO_ROOT, 'Addons/ATHENA - Game Master overhaul/Scripts/Game/NewSeam.c', { toolName: 'Write', isNewFile: true }), true);
    assert.equal(isBoundaryFile(REPO_ROOT, 'Addons/ATLAS - Map Improvements/Configs/Map/MapPropsDefault.conf', { toolName: 'Edit', isNewFile: false }), false);
    assert.equal(isBoundaryFile(REPO_ROOT, 'Addons/ATHENA - Game Master overhaul/Scripts/Game/Editor/Attributes/ATH_LockVehicleEditorAttribute.c'), false);

    // Child sub-issue inherits parent addon match.
    const athenaMatches = matchCachedRoadmapIssues('ATHENA', [
      { number: 1, title: 'ATHENA: GameMaster overhaul', labels: [], parent: null },
      { number: 10, title: 'GM camera tools', labels: [], parent: { number: 1 } },
      { number: 2, title: 'ARIES: AI Behavior and control mod', labels: [], parent: null },
    ]);
    assert.deepEqual(athenaMatches.map((i) => i.number), [1, 10]);

    // Fresh cache emits live open issues advisory.
    const freshNudge = buildRoadmapNudge(REPO_ROOT, 'Addons/ODIN Core/addon.gproj', { cachePath, now: t0 + 60_000 });
    assert.ok(freshNudge);
    assert.match(freshNudge, /Roadmap boundary \(ODIN\): open issues #1/);
    assert.doesNotMatch(freshNudge, /stale cache/);

    // Expired cache is explicitly labeled stale and never presented as live open issues.
    const staleNudge = buildRoadmapNudge(REPO_ROOT, 'Addons/ODIN Core/addon.gproj', { cachePath, now: t0 + DEFAULT_TTL_MS + 60_000 });
    assert.ok(staleNudge);
    assert.match(staleNudge, /Roadmap boundary \(ODIN, stale cache\): cached issues #1/);
    assert.doesNotMatch(staleNudge, /open issues/);

    const directOdinMatches = matchCachedRoadmapIssues('ODIN', [
      { number: 21, title: 'ODIN Core: Shared framework and settings foundation', labels: [], parent: null },
      { number: 1, title: 'ATHENA: GameMaster overhaul', labels: [], parent: null },
    ]);
    assert.deepEqual(directOdinMatches.map((i) => i.number), [21]);

    // Boundary file with zero matching issues in cache stays silent.
    const irisNudge = buildRoadmapNudge(REPO_ROOT, 'Addons/IRIS - Interface changes/addon.gproj', { cachePath, now: t0 + 60_000 });
    assert.equal(irisNudge, null);

    // Routine non-boundary file stays completely silent.
    const routineNudge = buildRoadmapNudge(
      REPO_ROOT,
      'Addons/ATHENA - Game Master overhaul/Scripts/Game/Editor/Attributes/ATH_LockVehicleEditorAttribute.c',
      { cachePath, now: t0 + 60_000 },
    );
    assert.equal(routineNudge, null);

    // Hook payload cwd overrides CLAUDE_PROJECT_DIR and tool_response.type controls Write new-file detection.
    const fakeWorktree = makeTempDir('helios-hook-wt-');
    try {
      execFileSync('git', ['init'], { cwd: fakeWorktree, env: cleanGitEnv(), stdio: 'ignore' });
      execFileSync('git', ['remote', 'add', 'origin', 'https://github.com/BAGELCRUS/Project-Helios.git'], { cwd: fakeWorktree, env: cleanGitEnv(), stdio: 'ignore' });
      assert.equal(resolveHookRepoRoot({ cwd: fakeWorktree }, tmp).toLowerCase(), path.resolve(fakeWorktree).toLowerCase());

      // Write create on top-boundary config fires nudge using payload.cwd even when CLAUDE_PROJECT_DIR points elsewhere.
      const createOut = execFileSync(
        process.execPath,
        [path.join(REPO_ROOT, 'scripts', 'check-stale.mjs'), '--claude-hook', '--cache-file', cachePath],
        {
          encoding: 'utf8',
          env: cleanGitEnv({ CLAUDE_PROJECT_DIR: tmp }),
          input: JSON.stringify({
            cwd: fakeWorktree,
            tool_name: 'Write',
            tool_input: { file_path: 'Addons/ATLAS - Map Improvements/Configs/Map/NewOverlay.conf' },
            tool_response: { type: 'create' },
          }),
        },
      );
      const createParsed = JSON.parse(createOut);
      assert.equal(createParsed.hookSpecificOutput.hookEventName, 'PostToolUse');
      assert.match(createParsed.hookSpecificOutput.additionalContext, /Roadmap boundary \(ATLAS/);
      assert.match(createParsed.hookSpecificOutput.additionalContext, /#23 \(ATLAS: Map improvements\)/);

      // Write update on the same non-static top-boundary config stays silent.
      const updateOut = execFileSync(
        process.execPath,
        [path.join(REPO_ROOT, 'scripts', 'check-stale.mjs'), '--claude-hook', '--cache-file', cachePath],
        {
          encoding: 'utf8',
          env: cleanGitEnv({ CLAUDE_PROJECT_DIR: tmp }),
          input: JSON.stringify({
            cwd: fakeWorktree,
            tool_name: 'Write',
            tool_input: { file_path: 'Addons/ATLAS - Map Improvements/Configs/Map/NewOverlay.conf' },
            tool_response: { type: 'update' },
          }),
        },
      );
      assert.equal(updateOut, '');
    } finally {
      fs.rmSync(fakeWorktree, { recursive: true, force: true });
    }
  } finally {
    fs.rmSync(tmp, { recursive: true, force: true });
  }
});
