# Test local voice at the GM camera

## Automated position check

On Windows, install Arma Reforger and Arma Reforger Server in the same
Steam library. With Steam running and port 23761 free, run this command
from the repository root. Adjust the Steam path for your machine.

```powershell
node tests/gm-voice/run.mjs 'G:/Steam/steamapps/common'
```

The runner starts a muted client and a loopback server on Game Master
Arland. It copies ATHENA and ODIN Core into a temporary directory and adds
the test scripts only to that copy. Never ship the probes. They grant and
revoke edit mode for the test player.

The GM never spawns a character. The test checks the position of the active
editor on the server at four camera stops and checks that it clears on both
normal closes. At the last stop, the server revokes edit access with GM open.
The test checks that ATHENA releases its reference to the voice component
when the mode disappears. It cannot verify native voice registration or
playback. The runner prints the log folder.

## Two-player audio check

Use a dedicated server with only ATHENA, ODIN Core and the base game.

1. Confirm that a nearby player can hear the speaker on local voice with
   the radio off. Use a fresh GM connection for the next step.
2. Before spawning, move the GM camera beside the speaker. Ask the speaker
   to say a new phrase. Confirm that the GM hears it.
3. Fly 500 m away. Confirm that the voice fades out and returns on approach.
   Mute the speaker and confirm that the GM hears nothing.
4. Unmute, close and reopen GM, then repeat. Leave a character 500 m from
   the speaker and repeat again. Check that the camera governs hearing.
5. Close GM. Confirm that hearing follows the character. Check that radio
   and local transmission still behave normally and that photo mode gives
   ordinary players no new listening ability.

Record what the listener heard. A voice icon or a passing position check
alone cannot confirm audio playback.
