// Run with a dedicated server or client console.log from a Game Master session.
import { readFileSync } from 'node:fs';
import assert from 'node:assert/strict';

const files = process.argv.slice(2);
assert(files.length, 'Usage: node tests/atlas/check-markers.mjs <console.log> ...');

for (const file of files) {
  const log = readFileSync(file, 'utf8');
  assert(/to filesystem under name ATLAS\b/.test(log), file + ' did not mount ATLAS');
  const errors = log.match(/Unknown class 'SCR_MapMarkerEntry(?:Placed|Military)'/g);
  assert(!errors, file + ' failed to load marker types: ' + errors?.join(', '));
  assert(log.includes('Entered online game state.'), file + ' never reached online play');
  console.log('PASS', file);
}
