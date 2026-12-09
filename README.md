<p align="center"><img src="thumbs/dust.png" alt="DUST: a rack-mounted sampler with a green display that says DUST, four knobs and a row of keys" width="300"></p>

# DUST

**DUST: vintage sampler character for the Teenage Engineering OP-1 Field, made for gritty boom bap, dusty samples and drums with weight.**

DUST adds an effect to the OP-1 Field that makes clean sounds feel sampled: drive into the input, a lower sample rate, a shorter word length, and the filters around them. Put it on a synth sound, a drum sound or the master, where it colours whatever is on your tape. Five characters, four encoders, no menus.

**The characters are inspired by classic samplers. They are not exact emulations.**

> **Important: Use at Your Own Risk**
>
> DUST is an unofficial, independently developed community project for the Teenage Engineering OP-1 Field. It is not affiliated with, endorsed by, or supported by Teenage Engineering, or by the makers of the instruments that inspired its characters.
>
> It is a pack for the open-field firmware extension, which modifies the firmware of your own unit. Modifying firmware is inherently risky and can void your warranty. DUST has been run on one unit, and parts of this version have not been confirmed on hardware ([Known limitations](KNOWN_LIMITATIONS.md)). Unexpected behaviour, instability or data loss are possible.
>
> **Back up your tapes, sounds and packs before installing or using DUST.** It is provided free of charge, "as is", without warranty of any kind; see [LICENSE](LICENSE) and [NOTICE.md](NOTICE.md).

<!-- download -->
## Download

**[Download DUST v1.0.0 (dust-v1.0.0.zip) from the latest release](https://github.com/graynewetzky/dust-op1-field/releases/latest)**, or the pack alone (`dust.pack`), with checksums. Follow [INSTALLATION.md](INSTALLATION.md). The "Source code" links GitHub adds to every release are for programmers.
<!-- /download -->

## Characters

| Character | Inspired by | Sound |
| --- | --- | --- |
| SP-12 | E-mu SP-1200 | Gritty, with bright, broken edges |
| S950 | Akai S950 | Dark, smooth, warm |
| MPC60 | Akai MPC60 | Clean and punchy |
| ASR | Ensoniq ASR-10 | Subtle and smooth, 16-bit |
| BASEMENT | (DUST's own) | The darkest and dirtiest |

SP-12 and BASEMENT keep the aliasing and the stepped edges; S950 and ASR smooth them away; MPC60 sits between, with finer steps for quiet sound. The page shows each one's sample rate and word length.

![DUST's page, drawn on a computer](docs/pictures/page.png)

## Controls

The four encoders are called **dark blue** (almost black), **tan**, **white** and **orange**.

| Encoder | Value | Range | Start |
| --- | --- | --- | --- |
| Dark blue | **Character** | SP-12, S950, MPC60, ASR, BASEMENT | SP-12 |
| Tan | **Drive**: input saturation, level evened out | 0 to 100 % | 35 |
| White | **Filter**: dark to bright, within the character's own range | shown in kHz | 60 |
| Orange | **Mix**: 0 is the sound as it came, bit for bit | 0 to 100 % | 100 |

**T3** switches DUST on and off on its page. Hold **help** for the on-device Help. Full details: [docs/CONTROL_REFERENCE.md](docs/CONTROL_REFERENCE.md).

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

## Good to know

- **Stereo in, stereo out.** Nothing leaks between the sides. No tempo or transport is involved.
- **Saved by the unit itself**, with each sound and with the master: every place has its own settings.
- **Light.** 512 bytes of working memory for each place, no audio buffers, no files, no firmware places.

## Install in brief

Install `dust.pack` with open-field's install page, or copy it into the unit's `packs` folder in disk mode, and restart. Then choose `dust` as a sound's effect (**shift + T3**) or as the master effect (on the mixer). Full steps: [INSTALLATION.md](INSTALLATION.md).

## More documentation

[Installation](INSTALLATION.md) · [Control reference](docs/CONTROL_REFERENCE.md) · [Known limitations](KNOWN_LIMITATIONS.md) · [Release notes](RELEASE_NOTES.md) · [Building and how it works](BUILDING.md) · [Third-party components](THIRD-PARTY.md) · [Notice](NOTICE.md)

## License and credits

DUST is MIT ([LICENSE](LICENSE)). It runs on [open-field](https://github.com/LaP0573/open-field); thanks to its contributors and to the open-xy toolchain.
