# Installing DUST v1.0.0

> **Important: Use at Your Own Risk.** DUST is an unofficial community project, not affiliated with Teenage Engineering. It is for the open-field firmware extension, provided "as is" without warranty. Back up your tapes, sounds and packs first. See [NOTICE.md](NOTICE.md).

Check the file before you copy it (from the unzipped folder, or `dist/` in the repository):

```bash
shasum -a 256 -c SHA256SUMS.txt
```

## What you need

An OP-1 Field on OS 1.7.3 running open-field, with `base.pack` of base 49 (release 0.31) or later. A development version of DUST with the same audio code ran under bases 64 and 67.

## Install

1. Back up your tapes, sounds and packs.
2. Install `dust.pack`: with open-field's install page (connect over USB, click **add** or **+**, pick the file, confirm with **T1**), or copy it into the unit's `packs` folder in disk mode. On macOS, use an MTP client such as OpenMTP: Finder does not show the unit's disk mode.
3. Restart the unit.
4. On a synth or drum sound, hold **shift** and press **T3**, then choose `dust`. For the master, choose it in the mixer's master effect list. **T3** opens its page.
5. Hold **help** on the page for the controls.

## Update

Replace `dust.pack` the same way and restart. Your sounds keep their settings.

## Remove

Delete `dust.pack` and restart. Sounds saved with DUST, and the master, then play dry, and show the unit's own `delay`, switched off. Install DUST again and they play as before.
