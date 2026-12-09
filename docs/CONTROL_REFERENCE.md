# DUST control reference

An effect that makes clean sounds feel sampled. The encoders are **dark blue** (almost black), **tan**, **white** and **orange**.

![DUST's page](pictures/page.png)

## Put it on

- On a synth or drum sound: hold `shift` and press `T3`, then choose `dust`.
- On the master: open the mixer's master effect list and choose `dust`.
- `T3` opens the page. On the page, `T3` switches DUST on and off.

## The four encoders

| Encoder | Value | Range | Start |
| --- | --- | --- | --- |
| Dark blue | **Character** | SP-12, S950, MPC60, ASR, BASEMENT | SP-12 |
| Tan | **Drive**: input saturation, level evened out | 0 to 100 % | 35 |
| White | **Filter**: dark to bright, within the character's own range | shown in kHz | 60 |
| Orange | **Mix**: 0 is the sound as it came, bit for bit | 0 to 100 % | 100 |

- **Character** changes the sample rate, the word length, the filters and how the drive bites, all at once and without a click.
- **Drive** goes from a touch of colour to heavy saturation. The level is evened out, so it does not get much louder.
- **Filter** is a low-pass after the sampling. Each character has its own range, so it never stops sounding like itself.
- **Mix** blends with the untouched sound.

The unit's LFOs can move all four, and the page shows the values as they sound.

## The characters

| Character | Inspired by | Sound |
| --- | --- | --- |
| SP-12 | E-mu SP-1200 | Gritty, with bright, broken edges |
| S950 | Akai S950 | Dark, smooth, warm |
| MPC60 | Akai MPC60 | Clean and punchy |
| ASR | Ensoniq ASR-10 | Subtle and smooth, 16-bit |
| BASEMENT | (DUST's own) | The darkest and dirtiest |

![BASEMENT on the page](pictures/basement.png)

## Suggested settings

Starting points taken from what each character does; the filter at 60 unless said.

| Material | Character | Drive | Filter | Mix |
| --- | --- | --- | --- | --- |
| Soul, guitar or piano loop | S950 | 25 | 55 to 70 | 100 |
| Melodic sample, barely touched | ASR | 15 to 40 | 60 to 80 | 70 to 100 |
| Drum break | SP-12 | 35 to 70 | 60 to 80 | 100 |
| Single drum sounds | MPC60 | 40 to 70 | 60 to 100 | 100 |
| Whole beat on the master | MPC60 or ASR | 10 to 30 | 70 to 100 | 60 to 100 |
| Dirt under a clean sound | BASEMENT | 50 to 80 | 40 to 70 | 30 to 60 |

## The display

The character, its sample rate and word length, and two level bars: what comes in and what goes out, 6 dB a segment, the last at -6 dB. It dims while DUST is off.

## Help

Hold `help` on DUST's page. Turn the **dark blue** encoder for the next page; let `help` go to return. Nothing changes under the sheet, and notes still play.

![The first page of Help](pictures/help.png)

1. **Controls**
2. **Characters**
3. **Try it on**: where each character fits
4. **About**: inspired by, not exact emulations
5. **Diagnostics**: cycles a block (average, peak, declared), blocks over the declared cost, and output samples clipped at full scale

## What is saved

The unit saves DUST's settings with each synth and drum sound, presets included, and with the master. Every place has its own.
