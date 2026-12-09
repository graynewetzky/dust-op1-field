# DUST v1.0.0: known limitations

## What has been tested, and what has not

**On one OP-1 Field:** a development version (pack version 1) was run and its sound approved: all five characters. Version 1.0.0 (pack version 2) has the same audio code, instruction for instruction. The unit's logs show version 1 loading under bases 64 and 67.

**Not confirmed on hardware**, for this version:

- **The processing cost.** No cycle count of DUST has been measured. From the compiled code, and from what comparable packs turned out to cost, the worst case (MPC60 at a partial mix) is estimated at about 54,000 cycles a block. The pack declares 70,000; open-field allows 84,000. Two places at once (a sound and the master) cost twice that. If you hear dropouts, or the page says `switched off`, please open an issue with the numbers of Help's DIAGNOSTICS page.
- **The page and the Help sheet.** They were drawn and checked on a computer with open-field's own painting code.
- **What is kept.** That the settings come back after a restart, apart for each sound and the master, was found in open-field's source and tested on a computer.

Other units, hosting by other packs (such as a wagon in `fx train`) and long-term use are not tested. The tests in this repository run on a computer and prove logic, not behaviour on a unit.

## Behaviour to know

- **Inspired, not emulated.** Sample rates and word lengths are published figures or choices within them. The MPC60's non-linear word follows no published format, and no analog stage of any instrument is modelled.
- **An LFO on CHARACTER** steps audibly from one character to the next.
- **Mix below 100 %.** The wet sound is a little later than the dry, so very high frequencies may comb slightly.
- **Extreme input.** A full-scale square wave at low drive can pass full scale by the filter's overshoot and is clipped there.
- **No dither**, on purpose: it would hiss on silence.
- **The master has one setting** for the unit, not one for each tape.
- **The unit writes its files in its own time.** Pulling the power right after a turn can lose that turn.
- **A fresh pick stands at filter 59**, not 60: the unit keeps whole knob steps.
- **Extra sounds** (base 59 and later): a sound another pack plays beside the one you are on plays without pack effects, DUST included.
