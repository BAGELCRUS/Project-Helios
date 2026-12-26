// Windows. Pass the Steam common directory. Only the temp copy gets the probe.
import { spawn } from 'node:child_process';
import { once } from 'node:events';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { setTimeout as delay } from 'node:timers/promises';

const here = path.dirname(fileURLToPath(import.meta.url));
const common = process.argv[2];
if (!common) throw Error('Pass the path to Steam steamapps/common');
const root = fs.mkdtempSync(path.join(os.tmpdir(), 'helios-voice-'));
const addons = path.join(root, 'addons');
const endpoint = '127.0.0.1:23761';
const processes = [];
console.log('Logs:', root);

function start(role, exe, options) {
  const logs = path.join(root, role);
  const profile = path.join(logs, 'profile');
  fs.mkdirSync(profile, { recursive: true });
  const child = spawn(path.join(common, exe), [
    '-gproj', path.join(addons, 'ATHENA/addon.gproj'), '-addonsDir', addons,
    '-addons', '69EE5AD67E120C28,69FB32E48756F0A4', '-profile', profile, '-logsDir', logs,
    '-athVoiceTest', '-noBackend', '-noSound', '-noFocus', '-noThrow', '-disableCrashReporter',
    '-VMErrorMode', 'log_only', ...options,
  ], { cwd: path.join(common, path.dirname(exe)), windowsHide: true, stdio: 'ignore' });
  child.on('error', error => { child.failure = error; });
  processes.push(child);
  return path.join(logs, 'console.log');
}

async function waitFor(file, marker) {
  const deadline = Date.now() + 90000;
  do {
    for (const child of processes) {
      if (child.failure) throw child.failure;
      if (child.exitCode !== null) throw Error(`Process exited before ${marker}. Check ${root}`);
    }
    if (fs.existsSync(file)) {
      const log = fs.readFileSync(file, 'utf8');
      if (typeof marker === 'string' ? log.includes(marker) : marker.test(log)) return;
    }
    await delay(250);
  } while (Date.now() < deadline);
  throw Error(`Timed out waiting for ${marker} in ${file}`);
}

try {
  for (const name of ['ATHENA - Game Master overhaul', 'ODIN Core']) {
    fs.cpSync(path.join(here, '../../Addons', name), path.join(addons, name.split(' ')[0]), { recursive: true });
  }
  const game = path.join(addons, 'ATHENA/Scripts/Game');
  fs.copyFileSync(path.join(here, 'CameraProbe.c'), path.join(game, 'CameraProbe.c'));
  const hasVoice = fs.existsSync(path.join(game, 'Editor/ATH_GMVoiceCamera.c'));
  if (hasVoice) fs.copyFileSync(path.join(here, 'RemovalProbe.c'), path.join(game, 'RemovalProbe.c'));
  const server = start('server', 'Arma Reforger Server/ArmaReforgerServer.exe', [
    '-server', 'worlds/GameMaster/GM_Arland.ent', '-addr', endpoint, '-maxFPS', '40',
    '-worldSystemsConfig', '{8DDC2A311929D52F}Configs/Systems/GameMasterSystems.conf',
  ]);
  await waitFor(server, 'Starting RPL server, listening on address ' + endpoint);
  const client = start('client', 'Arma Reforger/ArmaReforgerSteam.exe', [
    '-client', endpoint, '-window', '-screenWidth', '800', '-screenHeight', '450', '-forceUpdate', '-maxFPS', '25',
  ]);
  await waitFor(client, '[GM voice] camera=<2200,160,1850>');
  if (hasVoice) await waitFor(server, /\[GM voice\] revoking edit[\s\S]*\[GM voice\] closed/);
  const samples = fs.readFileSync(server, 'utf8');
  const output = samples + fs.readFileSync(client, 'utf8');
  const failure = output.match(/.*(?:SCRIPT +\(E\)|Virtual Machine Exception|unexpected character).*/);
  if (failure) throw Error(failure[0]);
  let offset = 0;
  for (const step of [1200, 1400, 'closed', 1800, 'closed', 2200, 'revoking edit', 'released on removal', 'closed']) {
    const expected = typeof step === 'string' ? step : `listener=<${step},160,1850>`;
    offset = samples.indexOf('[GM voice] ' + expected, offset);
    if (offset < 0) throw Error(`Missing server sample: ${expected}`);
    offset++;
  }
  console.log('PASS: unspawned GM position, two closes, reopening and removal cleanup. Audio was disabled.');
} finally {
  for (const child of processes.reverse()) {
    if (child.pid && child.exitCode === null) {
      const exited = once(child, 'exit');
      child.kill();
      await exited;
    }
  }
  fs.rmSync(addons, { recursive: true, force: true });
}
